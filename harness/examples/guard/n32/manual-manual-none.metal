#include <metal_stdlib>
using namespace metal;
constant int N = 32;
kernel void k(device const float4* in [[buffer(0)]], device float4* out [[buffer(1)]], constant uint& steps [[buffer(2)]], uint id [[thread_position_in_grid]]) {
  float w[N]; float4 c[N];
  { const int i = 0; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 1; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 2; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 3; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 4; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 5; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 6; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 7; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 8; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 9; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 10; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 11; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 12; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 13; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 14; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 15; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 16; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 17; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 18; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 19; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 20; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 21; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 22; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 23; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 24; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 25; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 26; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 27; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 28; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 29; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 30; { w[i] = 0; c[i] = float4(0); } }
{ const int i = 31; { w[i] = 0; c[i] = float4(0); } }
  for (uint s = 0; s < steps; s++) {
    float4 v = in[(id + s) & 0xffff];
    { const int i = 0; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 1; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 2; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 3; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 4; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 5; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 6; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 7; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 8; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 9; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 10; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 11; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 12; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 13; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 14; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 15; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 16; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 17; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 18; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 19; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 20; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 21; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 22; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 23; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 24; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 25; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 26; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 27; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 28; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 29; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 30; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
{ const int i = 31; { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } }
  }
  float4 r = float4(0);
  { const int i = 0; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 1; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 2; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 3; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 4; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 5; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 6; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 7; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 8; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 9; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 10; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 11; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 12; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 13; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 14; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 15; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 16; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 17; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 18; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 19; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 20; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 21; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 22; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 23; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 24; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 25; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 26; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 27; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 28; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 29; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 30; { r += c[i] / max(w[i], 1e-5f); } }
{ const int i = 31; { r += c[i] / max(w[i], 1e-5f); } }
  out[id] = r;
}