const N = 16;

@group(0) @binding(0) var<storage, read> src: array<vec4f>;
@group(0) @binding(1) var<storage, read_write> dst: array<vec4f>;
@group(0) @binding(2) var<uniform> steps: u32;

@compute @workgroup_size(64)
fn k(@builtin(global_invocation_id) gid: vec3u) {
  let id = gid.x;
  var w: array<f32, N>;
  var c: array<vec4f, N>;
  for (var i = 0; i < N; i++) { w[i] = 0.0; c[i] = vec4f(0.0); }
  for (var s = 0u; s < steps; s++) {
    let v = src[(id + s) & 0xffffu];
    for (var i = 0; i < N; i++) { let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
  }
  var r = vec4f(0.0);
  for (var i = 0; i < N; i++) { r += c[i] / max(w[i], 1e-5); }
  dst[id] = r;
}
