import Foundation
import Metal

/// One comparison, as written in a manifest file: variants of a kernel, the
/// resources they share, and the dispatch. The first variant is the reference
/// that the others' outputs are compared with. Paths are relative to the
/// manifest file. README.md documents each field.
struct Manifest: Decodable {
  var threads: [Int]?
  var groups: [Int]?
  var threadgroup: [Int]
  var entry: String?
  var warmup: Int?
  var runs: Int?
  var tolerance: Tolerance?
  var resources: [Resource]
  var variants: [Variant]
}

struct Tolerance: Codable {
  var abs: Double?
  var rel: Double?
}

/// A buffer (`buffer` gives its element type) or a 2D texture (`texture`
/// gives its pixel format). Its content comes from one of `random`, `file`,
/// and `values`, and is zero if none is given.
struct Resource: Decodable {
  var name: String?
  var buffer: Scalar?
  var count: Int?
  var texture: String?
  var width: Int?
  var height: Int?
  var access: String?
  var binding: Int?
  var random: Random?
  var file: String?
  var values: [Double]?
  var output: Bool?
}

/// Uniform values in [min, max) from drand48 after srand48(seed), as the
/// probe made its input. Integer types take the floor.
struct Random: Decodable {
  var seed: Int?
  var min: Double?
  var max: Double?

  /// @return min and max, defaulting to [0, 1) for floats and [0, 256) for
  /// integers.
  func range(_ s: Scalar) -> (lo: Double, hi: Double) { (min ?? 0, max ?? (s.isFloat ? 1 : 256)) }
}

struct Variant: Decodable {
  var name: String
  var source: String
  var entry: String?
  /// binding index by resource name, overriding the resource's own binding.
  /// null leaves the resource unbound for this variant.
  var bindings: [String: Int?]?
  /// small buffers bound only for this variant, such as the buffer sizes
  /// struct that naga and Tint add.
  var constants: [Resource]?
  var threadgroup: [Int]?
  var mathMode: String?
  var languageVersion: String?
  var argumentBuffer: ArgumentBuffer?
}

/// A buffer that points to resources. A kernel takes it as one struct, with a
/// member for each `[[id(n)]]`, as in the MSL that WebKit generates.
struct ArgumentBuffer: Decodable {
  /// buffer index of the argument buffer
  var binding: Int
  /// member id by resource name. The variant doesn't bind these resources
  /// directly.
  var resources: [String: Int]
  /// id of the member that holds a buffer's length in bytes, by resource name
  var lengths: [String: Int]?
}

/// Element type of a buffer, and of a texture's channels.
enum Scalar: String, Decodable {
  case f32, f16, u32, i32

  var size: Int { self == .f16 ? 2 : 4 }
  var isFloat: Bool { self == .f32 || self == .f16 }

  /// Appends `v` in this type's little-endian layout. Integer values must
  /// already be in range, which `validate` checks for manifest values.
  func append(_ v: Double, to b: inout [UInt8]) {
    switch self {
    case .f32: withUnsafeBytes(of: Float(v).bitPattern.littleEndian) { b += $0 }
    case .f16: withUnsafeBytes(of: Float16(v).bitPattern.littleEndian) { b += $0 }
    case .u32: withUnsafeBytes(of: UInt32(v).littleEndian) { b += $0 }
    case .i32: withUnsafeBytes(of: Int32(v).littleEndian) { b += $0 }
    }
  }

  /// @return element `i` of `b`, as a Double.
  func read(_ b: UnsafeRawBufferPointer, _ i: Int) -> Double {
    switch self {
    case .f32: Double(b.loadUnaligned(fromByteOffset: i * 4, as: Float.self))
    case .f16: Double(b.loadUnaligned(fromByteOffset: i * 2, as: Float16.self))
    case .u32: Double(b.loadUnaligned(fromByteOffset: i * 4, as: UInt32.self))
    case .i32: Double(b.loadUnaligned(fromByteOffset: i * 4, as: Int32.self))
    }
  }
}

struct TextureFormat {
  var pixel: MTLPixelFormat
  var scalar: Scalar
  var channels: Int
}

let textureFormats: [String: TextureFormat] = [
  "rgba32Float": TextureFormat(pixel: .rgba32Float, scalar: .f32, channels: 4),
  "rgba16Float": TextureFormat(pixel: .rgba16Float, scalar: .f16, channels: 4),
  "r32Float": TextureFormat(pixel: .r32Float, scalar: .f32, channels: 1),
]

struct HarnessError: Error, CustomStringConvertible {
  var description: String
  init(_ message: String) { description = message }
}

extension Manifest {
  /// @return the manifest at `path`, checked, with its file paths made
  /// absolute.
  static func load(_ path: String) throws -> Manifest {
    let url = URL(fileURLWithPath: path)
    let data = try Data(contentsOf: url)
    var m: Manifest
    do { m = try JSONDecoder().decode(Manifest.self, from: data) } catch {
      throw HarnessError("\(path): \(error)")
    }
    let dir = url.deletingLastPathComponent()
    func resolve(_ p: String) -> String { URL(fileURLWithPath: p, relativeTo: dir).path }
    for i in m.resources.indices { m.resources[i].file = m.resources[i].file.map(resolve) }
    for i in m.variants.indices {
      m.variants[i].source = resolve(m.variants[i].source)
      m.variants[i].entry = m.variants[i].entry ?? m.entry
      for j in (m.variants[i].constants ?? []).indices {
        m.variants[i].constants![j].file = m.variants[i].constants![j].file.map(resolve)
      }
    }
    try m.validate()
    return m
  }

  var grid: MTLSize { size(threads ?? groups!) }
  var tol: (abs: Double, rel: Double) { (tolerance?.abs ?? 0, tolerance?.rel ?? 0) }

  /// Checks what the decoder can't, so that mistakes are reported by name
  /// before anything is compiled.
  func validate() throws {
    guard (threads == nil) != (groups == nil) else {
      throw HarnessError("give exactly one of threads and groups")
    }
    guard !variants.isEmpty else { throw HarnessError("no variants") }
    let names = resources.map { $0.name ?? "" }
    guard Set(names).count == names.count, !names.contains("") else {
      throw HarnessError("each resource needs a unique name")
    }
    for r in resources { try r.validate(r.name!) }
    // unique as file names too, so that saved code and outputs don't collide
    guard Set(variants.map { fileName($0.name) }).count == variants.count else {
      throw HarnessError("variant names must be unique, also with ':' and the like replaced by '-'")
    }
    for v in variants {
      guard FileManager.default.isReadableFile(atPath: v.source) else {
        throw HarnessError("variant \(v.name): can't read \(v.source)")
      }
      for key in (v.bindings ?? [:]).keys where !names.contains(key) {
        throw HarnessError("variant \(v.name): no resource named \(key)")
      }
      if let ab = v.argumentBuffer { try validate(ab, v.name) }
      for (i, c) in (v.constants ?? []).enumerated() {
        let label = "variant \(v.name) constants[\(i)]"
        try c.validate(label)
        guard c.buffer != nil, c.binding != nil, c.output != true else {
          throw HarnessError("\(label): needs buffer and binding, and can't be an output")
        }
      }
    }
  }
}

extension Manifest {
  private func validate(_ ab: ArgumentBuffer, _ variant: String) throws {
    let buffers = Set(resources.filter { $0.buffer != nil }.map { $0.name! })
    for key in ab.resources.keys where !resources.contains(where: { $0.name == key }) {
      throw HarnessError("variant \(variant) argumentBuffer: no resource named \(key)")
    }
    for key in (ab.lengths ?? [:]).keys where !buffers.contains(key) || ab.resources[key] == nil {
      throw HarnessError("variant \(variant) argumentBuffer: lengths.\(key) isn't a buffer in resources")
    }
  }
}

extension Resource {
  /// Element type of the data: the buffer's, or the texture's channels.
  var scalar: Scalar { buffer ?? textureFormats[texture!]!.scalar }

  /// Number of elements: buffer elements, or texture channels in all pixels.
  var elements: Int {
    if let t = texture { return width! * height! * textureFormats[t]!.channels }
    return count ?? values?.count ?? fileSize.map { $0 / buffer!.size } ?? 0
  }

  private var fileSize: Int? {
    file.flatMap { try? FileManager.default.attributesOfItem(atPath: $0)[.size] as? Int }
  }

  func validate(_ label: String) throws {
    guard (buffer == nil) != (texture == nil) else {
      throw HarnessError("\(label): give exactly one of buffer and texture")
    }
    if let t = texture {
      guard textureFormats[t] != nil else {
        let known = textureFormats.keys.sorted().joined(separator: ", ")
        throw HarnessError("\(label): texture format \(t) is not one of \(known)")
      }
      guard (width ?? 0) > 0, (height ?? 0) > 0 else {
        throw HarnessError("\(label): a texture needs width and height")
      }
      guard ["read", "write", "readWrite", nil].contains(access) else {
        throw HarnessError("\(label): access is read, write, or readWrite")
      }
    }
    let sources = [random != nil, file != nil, values != nil].filter { $0 }.count
    guard sources <= 1 else { throw HarnessError("\(label): give at most one of random, file, values") }
    if let f = file {
      guard let n = fileSize else { throw HarnessError("\(label): can't read \(f)") }
      guard n == elements * scalar.size else {
        throw HarnessError("\(label): \(f) is \(n) bytes, expected \(elements * scalar.size)")
      }
    }
    guard elements > 0 else { throw HarnessError("\(label): size unknown or zero, so give count") }
    if !scalar.isFloat {
      let range = scalar == .u32 ? 0.0...4294967295.0 : -2147483648.0...2147483647.0
      let r = random?.range(scalar)
      guard (values ?? []).allSatisfy({ $0 == $0.rounded() && range.contains($0) }),
        r.map({ range.contains($0.lo) && $0.hi <= range.upperBound + 1 }) ?? true
      else { throw HarnessError("\(label): values and random range must be integers in range for \(scalar)") }
    }
  }
}

/// @return an MTLSize from a list of one to three numbers, padding with 1.
func size(_ a: [Int]) -> MTLSize {
  MTLSize(width: a.first ?? 1, height: a.count > 1 ? a[1] : 1, depth: a.count > 2 ? a[2] : 1)
}
