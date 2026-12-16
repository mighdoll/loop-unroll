// The reference kernel with one wrong pixel in dst, to check that the
// harness reports a mismatch.
#include <metal_stdlib>
using namespace metal;
kernel void main0(texture2d<half, access::read> src [[texture(0)]],
                  texture2d<float, access::write> dst [[texture(1)]],
                  texture2d<half, access::read_write> acc [[texture(2)]],
                  constant float& gain [[buffer(0)]],
                  uint2 id [[thread_position_in_grid]]) {
  if (id.x >= dst.get_width() || id.y >= dst.get_height()) { return; }
  float4 s = float4(src.read(id));
  dst.write(s * gain + (all(id == uint2(7, 3)) ? 0.01f : 0.0f), id);
  acc.write(half4(float4(acc.read(id)) * 0.5f + s), id);
}
