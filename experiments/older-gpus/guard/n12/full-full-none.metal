#include <metal_stdlib>
using namespace metal;
constant int N = 12;
kernel void k(device const float4* in [[buffer(0)]], device float4* out [[buffer(1)]], constant uint& steps [[buffer(2)]], uint id [[thread_position_in_grid]]) {
  float w[N]; float4 c[N];
  #pragma clang loop unroll(full)
for (int i = 0; i < N; i++) { w[i] = 0; c[i] = float4(0); }
  for (uint s = 0; s < steps; s++) {
    float4 v = in[(id + s) & 0xffff];
    #pragma clang loop unroll(full)
for (int i = 0; i < N; i++) { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; }
  }
  float4 r = float4(0);
  #pragma clang loop unroll(full)
for (int i = 0; i < N; i++) { r += c[i] / max(w[i], 1e-5f); }
  out[id] = r;
}