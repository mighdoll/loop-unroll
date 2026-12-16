import Foundation
import Metal

/// A resource on the GPU, with the content to reset it to before each
/// variant's check dispatch. Buffers are shared, as in the probe. Textures are
/// private, as a WebGPU implementation makes them, so they are uploaded and
/// read back through `staging`.
final class GpuResource {
  let spec: Resource
  let initial: [UInt8]
  let buffer: MTLBuffer?
  let texture: MTLTexture?
  let staging: MTLBuffer?

  init(_ spec: Resource, _ device: MTLDevice) throws {
    self.spec = spec
    initial = try content(spec)
    let n = initial.count
    if let f = spec.texture.flatMap({ textureFormats[$0] }) {
      let d = MTLTextureDescriptor.texture2DDescriptor(
        pixelFormat: f.pixel, width: spec.width!, height: spec.height!, mipmapped: false)
      d.storageMode = .private
      let usage: [String: MTLTextureUsage] = ["read": .shaderRead, "write": .shaderWrite]
      d.usage = spec.access == "readWrite" ? [.shaderRead, .shaderWrite] : usage[spec.access ?? "read"]!
      texture = device.makeTexture(descriptor: d)
      staging = device.makeBuffer(length: n, options: .storageModeShared)
      buffer = nil
    } else {
      buffer = device.makeBuffer(length: n, options: .storageModeShared)
      texture = nil
      staging = nil
    }
    guard buffer != nil || (texture != nil && staging != nil) else {
      throw HarnessError("can't allocate \(n) bytes for resource \(spec.name ?? "")")
    }
  }

  var rowBytes: Int { initial.count / spec.height! }
  var region: MTLSize { MTLSize(width: spec.width!, height: spec.height!, depth: 1) }

  /// Restores the initial content. Blits for textures go into `blit`.
  func reset(_ blit: MTLBlitCommandEncoder) {
    let dst = (buffer ?? staging!).contents()
    initial.withUnsafeBytes { dst.copyMemory(from: $0.baseAddress!, byteCount: $0.count) }
    guard let t = texture else { return }
    blit.copy(
      from: staging!, sourceOffset: 0, sourceBytesPerRow: rowBytes, sourceBytesPerImage: initial.count,
      sourceSize: region, to: t, destinationSlice: 0, destinationLevel: 0, destinationOrigin: MTLOrigin())
  }

  /// @return the current content, tightly packed.
  func read(_ queue: MTLCommandQueue) throws -> [UInt8] {
    if let t = texture {
      try submit(queue) { cb in
        let blit = cb.makeBlitCommandEncoder()!
        blit.copy(
          from: t, sourceSlice: 0, sourceLevel: 0, sourceOrigin: MTLOrigin(), sourceSize: region,
          to: staging!, destinationOffset: 0, destinationBytesPerRow: rowBytes,
          destinationBytesPerImage: initial.count)
        blit.endEncoding()
      }
    }
    let src = (buffer ?? staging!).contents()
    return [UInt8](UnsafeRawBufferPointer(start: src, count: initial.count))
  }
}

/// Resets every resource to its initial content.
func resetAll(_ resources: [GpuResource], _ queue: MTLCommandQueue) throws {
  try submit(queue) { cb in
    let blit = cb.makeBlitCommandEncoder()!
    for r in resources { r.reset(blit) }
    blit.endEncoding()
  }
}

/// Commits a command buffer filled by `encode`, waits for it, and throws if
/// the GPU reports an error.
@discardableResult
func submit(_ queue: MTLCommandQueue, _ encode: (MTLCommandBuffer) -> Void) throws -> MTLCommandBuffer {
  let cb = queue.makeCommandBuffer()!
  encode(cb)
  cb.commit()
  cb.waitUntilCompleted()
  guard cb.status == .completed else {
    throw HarnessError("command buffer failed: \(cb.error?.localizedDescription ?? "status \(cb.status.rawValue)")")
  }
  return cb
}

/// @return the resource's initial bytes, from its random, file, or values
/// field, or zeros.
private func content(_ r: Resource) throws -> [UInt8] {
  let n = r.elements, s = r.scalar
  if let f = r.file { return try [UInt8](Data(contentsOf: URL(fileURLWithPath: f))) }
  var b: [UInt8] = []
  b.reserveCapacity(n * s.size)
  if let vs = r.values {
    for i in 0..<n { s.append(vs[i % vs.count], to: &b) }
  } else if let rnd = r.random {
    let (lo, hi) = rnd.range(s)
    srand48(rnd.seed ?? 1)
    for _ in 0..<n {
      let v = lo + (hi - lo) * drand48()
      s.append(s.isFloat ? v : v.rounded(.down), to: &b)
    }
  } else {
    b = [UInt8](repeating: 0, count: n * s.size)
  }
  return b
}

/// How far a variant's output is from the reference's.
struct Diff: Encodable {
  var resource: String
  var maxAbsDiff: Double
  var maxRelDiff: Double
  var mismatches: Int
  var firstMismatch: Int?
}

/// Compares element by element. An element matches when
/// |value - ref| <= abs + rel * |ref|, or when both are NaN or the same
/// infinity.
func compare(_ r: Resource, _ out: [UInt8], _ ref: [UInt8], _ tol: (abs: Double, rel: Double)) -> Diff {
  var d = Diff(resource: r.name ?? "", maxAbsDiff: 0, maxRelDiff: 0, mismatches: 0)
  let s = r.scalar
  out.withUnsafeBytes { o in
    ref.withUnsafeBytes { f in
      for i in 0..<r.elements {
        let a = s.read(o, i), b = s.read(f, i)
        if a == b || (a.isNaN && b.isNaN) { continue }
        let diff = (a - b).isNaN ? Double.infinity : Swift.abs(a - b)
        d.maxAbsDiff = max(d.maxAbsDiff, diff)
        if b != 0 { d.maxRelDiff = max(d.maxRelDiff, diff / Swift.abs(b)) }
        if !(diff <= tol.abs + tol.rel * Swift.abs(b)) {
          d.mismatches += 1
          d.firstMismatch = d.firstMismatch ?? i
        }
      }
    }
  }
  return d
}
