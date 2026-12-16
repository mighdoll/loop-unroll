// Prints the native code size and hash of MSL kernels, compiled with and
// without MTLCompileOptions.preserveInvariance, which wgpu sets on every
// shader and the harness can't set. It reads the native code with the
// harness's NativeCode.swift.
//
// Build: swiftc -O -parse-as-library -o gen/code-hash CodeHash.swift \
//   ../../harness/Sources/NativeCode.swift
// Usage: gen/code-hash [--lang 4.0] <entry> file.metal...
import CryptoKit
import Foundation
import Metal

struct HarnessError: Error, CustomStringConvertible {
  let description: String
  init(_ d: String) { description = d }
}

@main
struct CodeHash {
  static func main() throws {
    var args = Array(CommandLine.arguments.dropFirst())
    var lang: MTLLanguageVersion?
    if args.first == "--lang", args.count > 1 {
      let p = args[1].split(separator: ".").compactMap { UInt($0) }
      lang = MTLLanguageVersion(rawValue: p[0] << 16 | p[1])
      args.removeFirst(2)
    }
    let entry = args.removeFirst()
    for file in args {
      let source = try String(contentsOfFile: file, encoding: .utf8)
      let hashes = try [false, true].map { invariance in
        let code = try compile(source, entry, lang, invariance: invariance)
        let hash = Insecure.SHA1.hash(data: code).map { String(format: "%02x", $0) }.joined()
        return "\(code.count) \(hash.prefix(8))"
      }
      print("\(file): invariance off \(hashes[0]), on \(hashes[1])")
    }
  }
}

let device = MTLCreateSystemDefaultDevice()!

/// @return the native code of `entry`, compiled as the harness compiles it
func compile(
  _ source: String, _ entry: String, _ lang: MTLLanguageVersion?, invariance: Bool
) throws -> [UInt8] {
  let options = MTLCompileOptions()
  options.preserveInvariance = invariance
  if let lang { options.languageVersion = lang }
  let lib = try device.makeLibrary(source: source, options: options)
  let pd = MTLComputePipelineDescriptor()
  pd.computeFunction = lib.makeFunction(name: entry)
  let archive = try device.makeBinaryArchive(descriptor: MTLBinaryArchiveDescriptor())
  try archive.addComputePipelineFunctions(descriptor: pd)
  let url = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
  defer { try? FileManager.default.removeItem(at: url) }
  try archive.serialize(to: url)
  return try nativeCode([UInt8](Data(contentsOf: url)))
}
