// The reference kernel with another entry point, other binding indices, and
// a constant buffer of texture sizes, as a different WGSL compiler might emit.
#include <metal_stdlib>
using namespace metal;
struct Sizes { uint width; uint height; };
kernel void main_(texture2d<half, access::read> src [[texture(3)]],
                  texture2d<float, access::write> dst [[texture(5)]],
                  texture2d<half, access::read_write> acc [[texture(1)]],
                  constant float& gain [[buffer(2)]],
                  constant Sizes& sizes [[buffer(4)]],
                  uint2 id [[thread_position_in_grid]]) {
  if (id.x >= sizes.width || id.y >= sizes.height) { return; }
  float4 s = float4(src.read(id));
  dst.write(s * gain, id);
  acc.write(half4(float4(acc.read(id)) * 0.5f + s), id);
}
