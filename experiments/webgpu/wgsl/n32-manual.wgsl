const N = 32;

@group(0) @binding(0) var<storage, read> src: array<vec4f>;
@group(0) @binding(1) var<storage, read_write> dst: array<vec4f>;
@group(0) @binding(2) var<uniform> steps: u32;

@compute @workgroup_size(64)
fn k(@builtin(global_invocation_id) gid: vec3u) {
  let id = gid.x;
  var w: array<f32, N>;
  var c: array<vec4f, N>;
  { const i = 0; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 1; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 2; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 3; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 4; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 5; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 6; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 7; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 8; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 9; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 10; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 11; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 12; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 13; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 14; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 15; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 16; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 17; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 18; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 19; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 20; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 21; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 22; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 23; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 24; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 25; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 26; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 27; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 28; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 29; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 30; w[i] = 0.0; c[i] = vec4f(0.0); }
  { const i = 31; w[i] = 0.0; c[i] = vec4f(0.0); }
  for (var s = 0u; s < steps; s++) {
    let v = src[(id + s) & 0xffffu];
    { const i = 0; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 1; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 2; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 3; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 4; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 5; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 6; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 7; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 8; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 9; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 10; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 11; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 12; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 13; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 14; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 15; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 16; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 17; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 18; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 19; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 20; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 21; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 22; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 23; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 24; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 25; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 26; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 27; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 28; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 29; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 30; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
    { const i = 31; let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N / 2) % N] += v.yxwz * w[i]; }
  }
  var r = vec4f(0.0);
  { const i = 0; r += c[i] / max(w[i], 1e-5); }
  { const i = 1; r += c[i] / max(w[i], 1e-5); }
  { const i = 2; r += c[i] / max(w[i], 1e-5); }
  { const i = 3; r += c[i] / max(w[i], 1e-5); }
  { const i = 4; r += c[i] / max(w[i], 1e-5); }
  { const i = 5; r += c[i] / max(w[i], 1e-5); }
  { const i = 6; r += c[i] / max(w[i], 1e-5); }
  { const i = 7; r += c[i] / max(w[i], 1e-5); }
  { const i = 8; r += c[i] / max(w[i], 1e-5); }
  { const i = 9; r += c[i] / max(w[i], 1e-5); }
  { const i = 10; r += c[i] / max(w[i], 1e-5); }
  { const i = 11; r += c[i] / max(w[i], 1e-5); }
  { const i = 12; r += c[i] / max(w[i], 1e-5); }
  { const i = 13; r += c[i] / max(w[i], 1e-5); }
  { const i = 14; r += c[i] / max(w[i], 1e-5); }
  { const i = 15; r += c[i] / max(w[i], 1e-5); }
  { const i = 16; r += c[i] / max(w[i], 1e-5); }
  { const i = 17; r += c[i] / max(w[i], 1e-5); }
  { const i = 18; r += c[i] / max(w[i], 1e-5); }
  { const i = 19; r += c[i] / max(w[i], 1e-5); }
  { const i = 20; r += c[i] / max(w[i], 1e-5); }
  { const i = 21; r += c[i] / max(w[i], 1e-5); }
  { const i = 22; r += c[i] / max(w[i], 1e-5); }
  { const i = 23; r += c[i] / max(w[i], 1e-5); }
  { const i = 24; r += c[i] / max(w[i], 1e-5); }
  { const i = 25; r += c[i] / max(w[i], 1e-5); }
  { const i = 26; r += c[i] / max(w[i], 1e-5); }
  { const i = 27; r += c[i] / max(w[i], 1e-5); }
  { const i = 28; r += c[i] / max(w[i], 1e-5); }
  { const i = 29; r += c[i] / max(w[i], 1e-5); }
  { const i = 30; r += c[i] / max(w[i], 1e-5); }
  { const i = 31; r += c[i] / max(w[i], 1e-5); }
  dst[id] = r;
}
