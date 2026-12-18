// The reference kernel with its resources in an argument buffer, as WebKit's
// WGSL compiler emits a bind group.
#include <metal_stdlib>
using namespace metal;
struct Group {
  texture2d<half, access::read> src [[id(0)]];
  texture2d<float, access::write> dst [[id(1)]];
  texture2d<half, access::read_write> acc [[id(2)]];
  const constant float& gain [[id(3)]];
  unsigned gainLength [[id(4)]];
};
kernel void main0(constant Group& group [[buffer(0)]], uint2 id [[thread_position_in_grid]]) {
  if (id.x >= group.dst.get_width() || id.y >= group.dst.get_height()) { return; }
  float4 s = float4(group.src.read(id));
  // gainLength is 4, the size of gain in bytes.
  group.dst.write(s * group.gain * float(group.gainLength) * 0.25f, id);
  group.acc.write(half4(float4(group.acc.read(id)) * 0.5f + s), id);
}
