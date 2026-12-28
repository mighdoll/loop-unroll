import Foundation

/// The full data of one run, written as JSON.
struct Results: Encodable {
  var manifest: String
  var device: String
  var os = ProcessInfo.processInfo.operatingSystemVersionString
  var date = ISO8601DateFormatter().string(from: Date())
  var codeOnly: Bool
  var shaderCache = "off (MTL_SHADER_CACHE_SIZE=0)"
  var warmup: Int?
  var runs: Int?
  var tolerance: Tolerance?
  var lock: LockInfo?
  var variants: [VariantResult]
}

struct VariantResult: Encodable {
  var name: String
  var source: String
  var entry: String
  var frontMs: Double?
  var backMs: Double
  var compileNote: String?
  var codeBytes: Int
  var codeHash: String
  var codeSha1: String
  var maxThreadsPerThreadgroup: Int
  var threadExecutionWidth: Int
  var gpuMs: Stats?
  /// whether every output is within tolerance of the reference's. nil when
  /// the manifest has no outputs.
  var match: Bool?
  var maxAbsDiff: Double?
  var outputs: [Diff]?

  init(_ v: Variant, _ c: Compiled) {
    name = v.name
    source = v.source
    entry = c.entry
    frontMs = c.frontMs
    backMs = c.backMs
    compileNote = c.note
    codeBytes = c.code.count
    codeHash = c.hash
    codeSha1 = c.sha1
    maxThreadsPerThreadgroup = c.pipeline.maxTotalThreadsPerThreadgroup
    threadExecutionWidth = c.pipeline.threadExecutionWidth
  }
}

struct Stats: Encodable {
  var median: Double
  var p10: Double
  var p90: Double
  var min: Double
  var max: Double
  var samples: [Double]

  init(_ xs: [Double]) {
    let s = xs.sorted()
    // linear interpolation between ranks, as numpy's default percentile
    func pct(_ q: Double) -> Double {
      let x = q * Double(s.count - 1), i = Int(x), f = x - Double(i)
      return i + 1 < s.count ? s[i] + (s[i + 1] - s[i]) * f : s[i]
    }
    median = pct(0.5)
    p10 = pct(0.1)
    p90 = pct(0.9)
    min = s.first!
    max = s.last!
    samples = xs
  }
}

func printTable(_ r: Results) {
  print("\(r.device), macOS \(r.os)")
  let w = max(7, r.variants.map(\.name.count).max() ?? 0)
  func pad(_ s: String, _ n: Int) -> String { String(repeating: " ", count: max(0, n - s.count)) + s }
  func ms(_ x: Double?) -> String { x.map { String(format: "%.2f", $0) } ?? "-" }
  var head = "variant".padding(toLength: w, withPad: " ", startingAt: 0)
  head += "  front ms  back ms   bytes  hash    "
  if !r.codeOnly { head += "  median ms      p10      p90  match  max diff" }
  print(head)
  for v in r.variants {
    var line = v.name.padding(toLength: w, withPad: " ", startingAt: 0)
    line += "  \(pad(ms(v.frontMs), 8)) \(pad(ms(v.backMs), 8)) \(pad("\(v.codeBytes)", 7))  \(v.codeHash)"
    if let g = v.gpuMs {
      func f(_ x: Double, _ n: Int) -> String { pad(String(format: "%.3f", x), n) }
      line += "  \(f(g.median, 9)) \(f(g.p10, 8)) \(f(g.p90, 8))"
      let match = v.name == r.variants[0].name ? "ref" : v.match.map { $0 ? "yes" : "NO" } ?? "-"
      line += "  \(pad(match, 5))  \(v.maxAbsDiff.map { String(format: "%.3g", $0) } ?? "-")"
    }
    print(line)
  }
  for v in r.variants { if let n = v.compileNote { print("note: \(v.name): \(n)") } }
}

func writeJSON(_ r: Results, _ path: String) throws {
  let e = JSONEncoder()
  e.outputFormatting = [.prettyPrinted, .sortedKeys]
  e.nonConformingFloatEncodingStrategy = .convertToString(positiveInfinity: "inf", negativeInfinity: "-inf", nan: "nan")
  try e.encode(r).write(to: URL(fileURLWithPath: path))
}

/// @return `name` with each character other than letters, digits, '.', '_',
/// and '-' replaced by '-', for use in a file name.
func fileName(_ name: String) -> String {
  String(name.map { $0.isLetter || $0.isNumber || "._-".contains($0) ? $0 : "-" })
}
