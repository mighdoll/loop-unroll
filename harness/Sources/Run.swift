import Foundation
import Metal

/// Every timing run on this machine takes an exclusive lock on this file, so
/// that runs started by different agents queue rather than distort each
/// other. Another tool can take the same lock from a shell with
/// `lockf -k /tmp/gpu-timing.lock <command>`.
let lockPath = "/tmp/gpu-timing.lock"

/// A compiled variant with its resources bound, ready to dispatch.
struct Runnable {
  var variant: Variant
  var compiled: Compiled
  var threadgroup: MTLSize
  var constants: [GpuResource]
  var buffers: [Int: MTLBuffer] = [:]
  var textures: [Int: MTLTexture] = [:]
  /// resources that the kernel reaches through its argument buffer
  var indirect: [GpuResource] = []
}

/// @return the variant bound to the shared resources and its own constants.
/// A shared resource is bound at the index the variant's `bindings` give it,
/// or else at the resource's own `binding`. A resource in the variant's
/// `argumentBuffer` goes there instead.
func bind(_ v: Variant, _ c: Compiled, _ m: Manifest, _ shared: [GpuResource], _ device: MTLDevice) throws -> Runnable {
  let tg = size(v.threadgroup ?? m.threadgroup)
  guard tg.width * tg.height * tg.depth <= c.pipeline.maxTotalThreadsPerThreadgroup else {
    throw HarnessError("variant \(v.name): threadgroup exceeds \(c.pipeline.maxTotalThreadsPerThreadgroup) threads")
  }
  let constants = try (v.constants ?? []).map { try GpuResource($0, device) }
  var r = Runnable(variant: v, compiled: c, threadgroup: tg, constants: constants)
  func place(_ res: GpuResource, _ index: Int) throws {
    if let t = res.texture {
      guard r.textures[index] == nil else { throw HarnessError("variant \(v.name): two textures at \(index)") }
      r.textures[index] = t
    } else {
      guard r.buffers[index] == nil else { throw HarnessError("variant \(v.name): two buffers at \(index)") }
      r.buffers[index] = res.buffer!
    }
  }
  for res in shared where v.argumentBuffer?.resources[res.spec.name!] == nil {
    let name = res.spec.name!
    let override: Int?? = v.bindings?[name] // .some(nil) when the manifest says null
    guard override != nil || res.spec.binding != nil else {
      throw HarnessError("variant \(v.name): resource \(name) has no binding")
    }
    if let index = override ?? res.spec.binding { try place(res, index) }
  }
  for res in r.constants { try place(res, res.spec.binding!) }
  if let ab = v.argumentBuffer {
    guard r.buffers[ab.binding] == nil else { throw HarnessError("variant \(v.name): two buffers at \(ab.binding)") }
    r.indirect = shared.filter { ab.resources[$0.spec.name!] != nil }
    r.buffers[ab.binding] = try argumentBuffer(ab, c.function, r.indirect, device)
  }
  return r
}

/// @return a buffer that points to `resources`, laid out for the argument of
/// `function` at the buffer index `ab.binding`
private func argumentBuffer(
  _ ab: ArgumentBuffer, _ function: MTLFunction, _ resources: [GpuResource], _ device: MTLDevice
) throws -> MTLBuffer {
  let encoder = function.makeArgumentEncoder(bufferIndex: ab.binding)
  guard let buffer = device.makeBuffer(length: encoder.encodedLength, options: .storageModeShared) else {
    throw HarnessError("can't allocate an argument buffer of \(encoder.encodedLength) bytes")
  }
  encoder.setArgumentBuffer(buffer, offset: 0)
  for res in resources {
    let name = res.spec.name!, id = ab.resources[name]!
    if let t = res.texture { encoder.setTexture(t, index: id) } else { encoder.setBuffer(res.buffer!, offset: 0, index: id) }
    guard let lengthId = ab.lengths?[name] else { continue }
    encoder.constantData(at: lengthId).storeBytes(of: UInt32(res.initial.count), as: UInt32.self)
  }
  return buffer
}

func encode(_ r: Runnable, _ m: Manifest, _ cb: MTLCommandBuffer) {
  let e = cb.makeComputeCommandEncoder()!
  e.setComputePipelineState(r.compiled.pipeline)
  for (i, b) in r.buffers { e.setBuffer(b, offset: 0, index: i) }
  for (i, t) in r.textures { e.setTexture(t, index: i) }
  // Metal can't see which resources an argument buffer points to.
  for res in r.indirect {
    let isReadOnly = res.texture != nil && (res.spec.access ?? "read") == "read"
    e.useResource(res.texture ?? res.buffer!, usage: isReadOnly ? .read : [.read, .write])
  }
  if m.groups != nil {
    e.dispatchThreadgroups(m.grid, threadsPerThreadgroup: r.threadgroup)
  } else {
    e.dispatchThreads(m.grid, threadsPerThreadgroup: r.threadgroup)
  }
  e.endEncoding()
}

/// Dispatches each variant once, starting from the initial content of every
/// resource, and reads back the outputs.
/// @return the content of each output resource, by variant.
func runOnce(_ rs: [Runnable], _ m: Manifest, _ shared: [GpuResource], _ queue: MTLCommandQueue) throws -> [[[UInt8]]] {
  let outputs = shared.filter { $0.spec.output == true }
  return try rs.map { r in
    try resetAll(shared + r.constants, queue)
    try submit(queue) { encode(r, m, $0) }
    return try outputs.map { try $0.read(queue) }
  }
}

/// @return GPU milliseconds of each timed dispatch, by variant. Each round
/// dispatches every variant once, in manifest order, so that drift during the
/// run affects all variants alike. The first `warmup` rounds aren't recorded.
func time(_ rs: [Runnable], _ m: Manifest, warmup: Int, runs: Int, _ queue: MTLCommandQueue) throws -> [[Double]] {
  var ms = [[Double]](repeating: [], count: rs.count)
  for round in 0..<(warmup + runs) {
    for (i, r) in rs.enumerated() {
      let cb = try submit(queue) { encode(r, m, $0) }
      if round >= warmup { ms[i].append((cb.gpuEndTime - cb.gpuStartTime) * 1000) }
    }
  }
  return ms
}

struct LockInfo: Encodable {
  var path = lockPath
  var waitMs: Double
  /// seconds since 1970, to check that runs didn't overlap
  var heldFrom: Double
  var heldUntil: Double
}

/// Runs `body` while holding the GPU lock, waiting first if another run
/// holds it. The kernel releases the lock if the process dies.
func withGpuLock<T>(_ body: () throws -> T) throws -> (T, LockInfo) {
  let fd = open(lockPath, O_RDWR | O_CREAT, 0o666)
  guard fd >= 0 else { throw HarnessError("can't open \(lockPath): \(String(cString: strerror(errno)))") }
  defer { close(fd) } // releases the lock
  let t0 = clock_gettime_nsec_np(CLOCK_UPTIME_RAW)
  if lockf(fd, F_TLOCK, 0) != 0 {
    fputs("waiting for the GPU lock \(lockPath)\n", stderr)
    guard lockf(fd, F_LOCK, 0) == 0 else { throw HarnessError("can't lock \(lockPath): \(String(cString: strerror(errno)))") }
  }
  var info = LockInfo(waitMs: msSince(t0), heldFrom: Date().timeIntervalSince1970, heldUntil: 0)
  let result = try body()
  info.heldUntil = Date().timeIntervalSince1970
  return (result, info)
}
