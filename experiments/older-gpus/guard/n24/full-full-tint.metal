#include <metal_stdlib>
using namespace metal;
constant int N = 24;
kernel void k(device const float4* in [[buffer(0)]], device float4* out [[buffer(1)]], constant uint& steps [[buffer(2)]], uint id [[thread_position_in_grid]]) {
  float w[N]; float4 c[N];
  { int i = 0;
#pragma clang loop unroll(full)
while (true) { if (i < N) { } else { break; } { w[i] = 0; c[i] = float4(0); } { i = as_type<int>(as_type<uint>(i) + as_type<uint>(1)); } } }
  for (uint s = 0; s < steps; s++) {
    float4 v = in[(id + s) & 0xffff];
    { int i = 0;
#pragma clang loop unroll(full)
while (true) { if (i < N) { } else { break; } { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } { i = as_type<int>(as_type<uint>(i) + as_type<uint>(1)); } } }
  }
  float4 r = float4(0);
  { int i = 0;
#pragma clang loop unroll(full)
while (true) { if (i < N) { } else { break; } { r += c[i] / max(w[i], 1e-5f); } { i = as_type<int>(as_type<uint>(i) + as_type<uint>(1)); } } }
  out[id] = r;
}