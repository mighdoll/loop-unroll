import Foundation
import Metal

let usage = """
  usage: harness [options] <manifest.json>
    --code-only        compile and report code size and hash, without running
    --warmup N         untimed rounds before timing (default 5)
    --runs N           timed rounds (default 50)
    --json PATH        write the full results here
                       (default <manifest>.results.json, next to the manifest)
    --code-dir DIR     save each variant's native code as DIR/<variant>.bin
    --output-dir DIR   save each variant's outputs as DIR/<variant>.<resource>.bin
  """

struct Options {
  var manifest = ""
  var codeOnly = false
  var warmup: Int?
  var runs: Int?
  var json: String?
  var codeDir: String?
  var outputDir: String?
}

func parseOptions(_ args: [String]) throws -> Options {
  var o = Options(), it = args.makeIterator()
  func value(_ flag: String) throws -> String {
    guard let v = it.next() else { throw HarnessError("\(flag) needs a value\n\(usage)") }
    return v
  }
  func count(_ flag: String) throws -> Int {
    guard let n = Int(try value(flag)), n >= 0 else { throw HarnessError("\(flag) needs a number") }
    return n
  }
  while let a = it.next() {
    switch a {
    case "--code-only": o.codeOnly = true
    case "--warmup": o.warmup = try count(a)
    case "--runs": o.runs = try count(a)
    case "--json": o.json = try value(a)
    case "--code-dir": o.codeDir = try value(a)
    case "--output-dir": o.outputDir = try value(a)
    case _ where a.hasPrefix("-") || !o.manifest.isEmpty: throw HarnessError("unexpected \(a)\n\(usage)")
    default: o.manifest = a
    }
  }
  guard !o.manifest.isEmpty else { throw HarnessError(usage) }
  return o
}

func run(_ o: Options) throws {
  let m = try Manifest.load(o.manifest)
  guard let device = MTLCreateSystemDefaultDevice() else { throw HarnessError("no Metal device") }
  let compiled = try compileAll(m.variants, device)
  if let dir = o.codeDir { try save(zip(m.variants, compiled).map { ("\(fileName($0.name)).bin", $1.code) }, dir) }

  let base = URL(fileURLWithPath: o.manifest).deletingPathExtension().path
  var r = Results(manifest: o.manifest, device: device.name, codeOnly: o.codeOnly,
                  variants: zip(m.variants, compiled).map { VariantResult($0, $1) })
  if !o.codeOnly { try measure(m, compiled, device, o, &r) }
  printTable(r)
  let json = o.json ?? "\(base).results.json"
  try writeJSON(r, json)
  fflush(stdout)
  fputs("wrote \(json)\n", stderr)
}

/// Checks each variant's outputs against the reference and times the
/// variants, holding the GPU lock while anything runs on the GPU.
func measure(_ m: Manifest, _ compiled: [Compiled], _ device: MTLDevice, _ o: Options, _ r: inout Results) throws {
  let warmup = o.warmup ?? m.warmup ?? 5, runs = o.runs ?? m.runs ?? 50
  guard runs > 0 else { throw HarnessError("runs must be at least 1") }
  let queue = device.makeCommandQueue()!
  let shared = try m.resources.map { try GpuResource($0, device) }
  let rs = try zip(m.variants, compiled).map { try bind($0, $1, m, shared, device) }
  let ((outs, ms), lock) = try withGpuLock {
    let outs = try runOnce(rs, m, shared, queue)
    try resetAll(shared, queue)
    return (outs, try time(rs, m, warmup: warmup, runs: runs, queue))
  }
  (r.warmup, r.runs, r.tolerance, r.lock) = (warmup, runs, Tolerance(abs: m.tol.abs, rel: m.tol.rel), lock)

  let outputs = m.resources.filter { $0.output == true }
  for i in rs.indices {
    r.variants[i].gpuMs = Stats(ms[i])
    guard !outputs.isEmpty else { continue }
    let diffs = outputs.indices.map { compare(outputs[$0], outs[i][$0], outs[0][$0], m.tol) }
    r.variants[i].outputs = diffs
    r.variants[i].match = diffs.allSatisfy { $0.mismatches == 0 }
    r.variants[i].maxAbsDiff = diffs.map(\.maxAbsDiff).max()
  }
  if let dir = o.outputDir {
    let files = rs.indices.flatMap { i in
      outputs.indices.map { ("\(fileName(m.variants[i].name)).\(fileName(outputs[$0].name!)).bin", outs[i][$0]) }
    }
    try save(files, dir)
  }
}

func save(_ files: [(String, [UInt8])], _ dir: String) throws {
  try FileManager.default.createDirectory(atPath: dir, withIntermediateDirectories: true)
  for (name, bytes) in files { try Data(bytes).write(to: URL(fileURLWithPath: dir).appendingPathComponent(name)) }
}

disableShaderCache()
do {
  try run(try parseOptions(Array(CommandLine.arguments.dropFirst())))
} catch {
  fputs("harness: \(error)\n", stderr)
  exit(1)
}
