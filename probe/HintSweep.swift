import Metal
import Foundation
let dev = MTLCreateSystemDefaultDevice()!
let q = dev.makeCommandQueue()!
let body = "{ float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; }"
func src(_ n: Int, _ variant: String) -> String {
  var loop: String
  switch variant {
  case "manual": loop = (0..<n).map { "{ const int i = \($0); \(body) }" }.joined(separator: "\n")
  case "rolled": loop = "for (int i = 0; i < N; i++) \(body)"
  default: loop = "#pragma clang loop \(variant)\nfor (int i = 0; i < N; i++) \(body)"
  }
  return """
#include <metal_stdlib>
using namespace metal;
constant int N = \(n);
kernel void k(device const float4* in [[buffer(0)]], device float4* out [[buffer(1)]], constant uint& steps [[buffer(2)]], uint id [[thread_position_in_grid]]) {
  float w[N]; float4 c[N];
  for (int i = 0; i < N; i++) { w[i] = 0; c[i] = float4(0); }
  for (uint s = 0; s < steps; s++) {
    float4 v = in[(id + s) & 0xffff];
    \(loop)
  }
  float4 r = float4(0);
  for (int i = 0; i < N; i++) { r += c[i] / max(w[i], 1e-5f); }
  out[id] = r;
}
"""
}
let count = 1 << 18
let inB = dev.makeBuffer(length: 65536 * 16, options: .storageModeShared)!
let fp = inB.contents().bindMemory(to: Float.self, capacity: 65536 * 4)
srand48(1); for i in 0..<65536*4 { fp[i] = Float(drand48()) }
let outB = dev.makeBuffer(length: count * 16, options: .storageModeShared)!
let variants = ["rolled", "unroll(full)", "unroll(enable)", "unroll_count(4)", "unroll(disable)", "manual"]
for n in [4, 8, 12, 16, 24, 32, 64] {
  var pipes: [(String, MTLComputePipelineState)] = []
  for v in variants {
    let lib = try dev.makeLibrary(source: src(n, v), options: nil)
    let f = lib.makeFunction(name: "k")!
    pipes.append((v, try dev.makeComputePipelineState(function: f)))
    let a = try dev.makeBinaryArchive(descriptor: MTLBinaryArchiveDescriptor())
    let pd = MTLComputePipelineDescriptor(); pd.computeFunction = f
    try a.addComputePipelineFunctions(descriptor: pd)
    let u = URL(fileURLWithPath: "out/hint/\(n)_\(v).binarchive"); try? FileManager.default.removeItem(at: u)
    try a.serialize(to: u)
  }
  var times = Array(repeating: [Double](), count: pipes.count); var sums = Array(repeating: Float(0), count: pipes.count)
  for round in 0..<25 { for (i, p) in pipes.enumerated() {
    let cb = q.makeCommandBuffer()!, e = cb.makeComputeCommandEncoder()!
    e.setComputePipelineState(p.1); e.setBuffer(inB, offset: 0, index: 0); e.setBuffer(outB, offset: 0, index: 1)
    var steps: UInt32 = 256; e.setBytes(&steps, length: 4, index: 2)
    e.dispatchThreads(MTLSize(width: count, height: 1, depth: 1), threadsPerThreadgroup: MTLSize(width: 64, height: 1, depth: 1))
    e.endEncoding(); cb.commit(); cb.waitUntilCompleted()
    if round >= 5 { times[i].append((cb.gpuEndTime - cb.gpuStartTime) * 1000) }
    if round == 24 { let o = outB.contents().bindMemory(to: Float.self, capacity: count*4); sums[i] = (0..<1000).reduce(Float(0)) { $0 + o[$1] } }
  } }
  for (i, p) in pipes.enumerated() { let t = times[i].sorted(); print("T", n, p.0, String(format: "%.3f", t[t.count/2]), String(format: "%.3f", t[2]), String(format: "%.3f", t[17]), sums[i], p.1.maxTotalThreadsPerThreadgroup) }
}
