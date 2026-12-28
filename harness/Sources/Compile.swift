import CryptoKit
import Foundation
import Metal

/// A variant compiled to a pipeline, with the native GPU code the pipeline
/// runs.
struct Compiled {
  var pipeline: MTLComputePipelineState
  var function: MTLFunction
  var entry: String
  /// empty when it can't be read out of the archive
  var code: [UInt8]
  /// milliseconds to compile MSL to AIR. nil for a .metallib, and for MSL
  /// that an earlier variant compiled with the same options, because Metal
  /// returns the earlier library if it is still loaded.
  var frontMs: Double?
  /// milliseconds to compile AIR to native code.
  var backMs: Double
  var note: String?

  var hash: String { String(sha1.prefix(8)) }
  var sha1: String {
    if code.isEmpty { return "-" }
    return Insecure.SHA1.hash(data: code).map { String(format: "%02x", $0) }.joined()
  }
}

/// Turns off Metal's shader cache for this process, so that compile times
/// measure real compiles. Call it before any other Metal call.
///
/// Metal keeps a per-user cache of MSL to AIR and of AIR to native code, so
/// an unmodified kernel usually compiles in under a millisecond.
/// MTL_SHADER_CACHE_SIZE=0 (undocumented) stops both lookups without
/// touching the cache files, and the compile times then match those of a
/// kernel renamed to a name never compiled before. README.md has the numbers.
func disableShaderCache() {
  setenv("MTL_SHADER_CACHE_SIZE", "0", 1)
}

/// Compiles each variant into a binary archive, reads the native code out of
/// the archive, and loads the pipeline from the archive. Loading with
/// failOnBinaryArchiveMiss means the timed pipeline runs exactly the code that
/// is hashed.
func compileAll(_ variants: [Variant], _ device: MTLDevice) throws -> [Compiled] {
  try warmCompiler(variants, device)
  var seen: [String: String] = [:] // first variant name, by options and MSL
  return try variants.map { v in
    let src = try v.source.hasSuffix(".metallib") ? nil : String(contentsOfFile: v.source, encoding: .utf8)
    var c = try labeled(v) { try compile(v, device, source: src) }
    if let s = src {
      let key = optionsKey(v) + "|" + s
      if let first = seen[key] {
        c.frontMs = nil
        c.note = "same MSL and options as \(first), so MSL compile time is not measured"
      } else { seen[key] = v.name }
    }
    return c
  }
}

func compile(_ v: Variant, _ device: MTLDevice, source: String?) throws -> Compiled {
  var frontMs: Double?
  let lib: MTLLibrary
  if let src = source {
    let opts = try compileOptions(v)
    let t0 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW)
    lib = try device.makeLibrary(source: src, options: opts)
    frontMs = msSince(t0)
  } else {
    lib = try device.makeLibrary(URL: URL(fileURLWithPath: v.source))
  }

  let entry = try entryPoint(v, lib)
  let function = lib.makeFunction(name: entry)!
  let pd = MTLComputePipelineDescriptor()
  pd.computeFunction = function
  let archive = try device.makeBinaryArchive(descriptor: MTLBinaryArchiveDescriptor())
  let t0 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW)
  try archive.addComputePipelineFunctions(descriptor: pd)
  let backMs = msSince(t0)

  // Another GPU or macOS version may lay out the archive differently. The
  // timings are still worth having then.
  var code: [UInt8] = [], note: String?
  do { code = try nativeCode(serialize(archive)) } catch { note = "no native code: \(error)" }
  pd.binaryArchives = [archive]
  let pipeline = try device.makeComputePipelineState(descriptor: pd, options: .failOnBinaryArchiveMiss, reflection: nil)
  return Compiled(pipeline: pipeline, function: function, entry: entry, code: code, frontMs: frontMs, backMs: backMs, note: note)
}

func msSince(_ t0: UInt64) -> Double {
  Double(clock_gettime_nsec_np(CLOCK_UPTIME_RAW) - t0) / 1e6
}

/// Compiles a throwaway kernel with default options and with each other set
/// of options the variants use. Otherwise the first variant compiled with a
/// set of options would also pay the compiler's one-time startup for it in
/// this process. With default options that is about 20 ms for MSL to AIR and
/// 10 ms for AIR to native code, and safe math adds about 400 ms to MSL.
private func warmCompiler(_ variants: [Variant], _ device: MTLDevice) throws {
  let src = "kernel void warm(device float* o [[buffer(0)]], uint i [[thread_position_in_grid]]) { o[i] = float(i); }"
  let sources = variants.filter { !$0.source.hasSuffix(".metallib") }
  var done = Set<String>()
  for v in [Variant(name: "default", source: "")] + sources where done.insert(optionsKey(v)).inserted {
    try labeled(v) {
      let lib = try device.makeLibrary(source: src, options: compileOptions(v))
      let pd = MTLComputePipelineDescriptor()
      pd.computeFunction = lib.makeFunction(name: "warm")
      try device.makeBinaryArchive(descriptor: MTLBinaryArchiveDescriptor()).addComputePipelineFunctions(descriptor: pd)
    }
  }
}

/// Runs `body`, adding the variant's name to a Metal error's message.
private func labeled<T>(_ v: Variant, _ body: () throws -> T) throws -> T {
  do { return try body() } catch let e as HarnessError { throw e } catch {
    throw HarnessError("variant \(v.name): \(error.localizedDescription)")
  }
}

private func optionsKey(_ v: Variant) -> String {
  "\(v.mathMode ?? "")|\(v.languageVersion ?? "")"
}

/// @return the default options, changed only where the variant says, so a
/// variant without options compiles as with `options: nil`.
private func compileOptions(_ v: Variant) throws -> MTLCompileOptions {
  let o = MTLCompileOptions()
  if let m = v.mathMode { try setMathMode(m, o, v) }
  if let s = v.languageVersion {
    let parts = s.split(separator: ".").compactMap { UInt($0) }
    guard parts.count == 2, let lv = MTLLanguageVersion(rawValue: parts[0] << 16 | parts[1]) else {
      throw HarnessError("variant \(v.name): languageVersion is major.minor, such as 3.2")
    }
    o.languageVersion = lv
  }
  return o
}

private func setMathMode(_ m: String, _ o: MTLCompileOptions, _ v: Variant) throws {
  // Xcode 15 and older don't know MTLMathMode, so #available isn't enough.
  #if compiler(>=6.0)
    if #available(macOS 15.0, *) {
      let modes: [String: MTLMathMode] = ["fast": .fast, "relaxed": .relaxed, "safe": .safe]
      guard let mode = modes[m] else { throw HarnessError("variant \(v.name): mathMode is fast, relaxed, or safe") }
      o.mathMode = mode
      return
    }
  #endif
  throw HarnessError("variant \(v.name): mathMode needs macOS 15 and Xcode 16, or later")
}

/// @return the variant's entry point, or the library's only kernel if the
/// variant and manifest don't name one.
private func entryPoint(_ v: Variant, _ lib: MTLLibrary) throws -> String {
  if let e = v.entry {
    guard lib.functionNames.contains(e) else {
      throw HarnessError("variant \(v.name): no function \(e) in \(lib.functionNames)")
    }
    return e
  }
  let kernels = lib.functionNames.filter { lib.makeFunction(name: $0)?.functionType == .kernel }
  guard kernels.count == 1 else {
    throw HarnessError("variant \(v.name): give entry, the library has kernels \(kernels)")
  }
  return kernels[0]
}

private func serialize(_ archive: MTLBinaryArchive) throws -> [UInt8] {
  let url = FileManager.default.temporaryDirectory
    .appendingPathComponent("harness-\(getpid())-\(UUID().uuidString).binarchive")
  defer { try? FileManager.default.removeItem(at: url) }
  try archive.serialize(to: url)
  return try [UInt8](Data(contentsOf: url))
}
