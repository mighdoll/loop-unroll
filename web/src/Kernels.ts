import { kuwaharaParams, kuwaharaWgsl } from "./Kuwahara.ts";
import { counted, type LoopForm, type Style } from "./Loops.ts";
import { type Pixels, structureTensor, testImage } from "./TestImage.ts";

/** A compute shader that can be written in each style. It writes to a storage
 *  buffer at binding 1, and reads its parameters from a uniform at binding 2. */
export interface Kernel {
  id: string;
  label: string;
  params: Uint32Array<ArrayBuffer> | Float32Array<ArrayBuffer>;
  /** makes the textures at bindings 0 and 3. Without it, binding 0 is a
   *  storage buffer of random values. */
  images?: () => [Pixels, Pixels];
  wgsl: (style: Style) => string;
}

/** Threads whose index differs by a multiple of this do the same work and
 *  write the same value to the same element, so any dispatch size is valid. */
export const threadPeriod = 65536;

export const workgroupSize = 64;

export const kernels: Kernel[] = [
  ...[4, 8, 16, 32].map(n => arrayKernel(n)),
  arrayKernel(8, "while"),
  { id: "filter-8", label: "Image filter, 8 sectors", params: new Uint32Array([6]), wgsl: filterWgsl },
  {
    id: "kuwahara",
    label: "Blender's Kuwahara filter",
    params: kuwaharaParams,
    images: kuwaharaImages,
    wgsl: kuwaharaWgsl,
  },
  { id: "noise-8", label: "Noise, 8 octaves, no arrays", params: new Uint32Array([16]), wgsl: noiseWgsl },
];

export const header = `
@group(0) @binding(0) var<storage, read> src: array<vec4f>;
@group(0) @binding(1) var<storage, read_write> dst: array<vec4f>;
@group(0) @binding(2) var<uniform> size: u32;
`;

export const entry = `
@compute @workgroup_size(${workgroupSize})
fn main(@builtin(global_invocation_id) gid: vec3u) {
  let id = gid.x & ${threadPeriod - 1}u;`;

/** Value noise in [0, 1], as WGSL functions. */
export const noiseFunctions = `
fn hash(p: vec2f) -> f32 {
  let q = fract(p * vec2f(0.1031, 0.1030));
  let r = q + dot(q, q.yx + 33.33);
  return fract((r.x + r.y) * r.x);
}

fn noise(p: vec2f) -> f32 {
  let cell = floor(p);
  let f = fract(p);
  let u = f * f * (3.0 - 2.0 * f);
  let top = mix(hash(cell), hash(cell + vec2f(1.0, 0.0)), u.x);
  let bottom = mix(hash(cell + vec2f(0.0, 1.0)), hash(cell + vec2f(1.0, 1.0)), u.x);
  return mix(top, bottom, u.y);
}
`;

function kuwaharaImages(): [Pixels, Pixels] {
  const image = testImage();
  return [image, structureTensor(image)];
}

/** Accumulates into two arrays indexed by the loop variable, which is the
 *  pattern that some compilers handle badly when they don't unroll.
 *
 *  With `form` "while", Tint can't prove the loops finite, so it adds a loop
 *  counter to each, as naga and WebKit do to every loop. Chrome's times for
 *  that kernel and for the `for` kernel then show what a counter costs. */
function arrayKernel(n: number, form: LoopForm = "for"): Kernel {
  const accumulate = `
    let q = v.x * f32(i) + v.y;
    w[i] += q * q;
    c[i] += v * q;
    c[(i + ${n / 2}) % ${n}] += v.yxwz * w[i];`;
  const wgsl = (style: Style) => `${header}${entry}
  var w: array<f32, ${n}>;
  var c: array<vec4f, ${n}>;
  for (var s = 0u; s < size; s++) {
    let v = src[(id + s) & ${threadPeriod - 1}u];
    ${counted(style, n, accumulate, form)}
  }
  var r = vec4f(0.0);
  ${counted(style, n, "r += c[i] / max(w[i], 1e-5);", form)}
  dst[id] = r;
}`;
  const id = form === "for" ? `array-${n}` : `while-${n}`;
  const label = form === "for" ? `Small arrays, ${n} iterations` : `Small arrays, ${n} iterations, while loops`;
  return { id, label, params: new Uint32Array([64]), wgsl };
}

/** An edge preserving filter in the style of Kuwahara. It averages the pixels
 *  around each pixel in 8 overlapping sectors, and favors the sectors whose
 *  colors vary least. `size` is the radius. The image is 256 pixels square.
 *
 *  Opposite pixels share their weights, so each step handles a pair. That makes
 *  the sector loop large enough that Metal doesn't unroll it by itself, unlike
 *  the 8 iteration loop in `arrayKernel`. */
function filterWgsl(style: Style): string {
  const gather = `
        let weight = sector[i] * falloff;
        let j = (i + 4) % 8;
        total[i] += weight;
        mean[i] += near * weight;
        square[i] += near * near * weight;
        total[j] += weight;
        mean[j] += far * weight;
        square[j] += far * far * weight;`;
  const combine = `
    let m = mean[i] / total[i];
    let spread = abs(square[i] / total[i] - m * m);
    let score = 1.0 / (1.0 + pow(255.0 * (spread.x + spread.y + spread.z), 4.0));
    sum += vec4f(m.xyz, 1.0) * score;`;
  return `${header}
fn pixel(x: i32, y: i32) -> vec4f {
  return src[u32((y & 255) * 256 + (x & 255))];
}

/** @return the squared overlap of an offset with four perpendicular sectors */
fn overlap(p: vec2f) -> vec4f {
  let reach = max(vec4f(0.0), vec4f(p, -p) + 0.35 - 0.8 * (p * p).yxyx);
  return reach * reach;
}
${entry}
  let x = i32(id & 255u);
  let y = i32(id >> 8u);
  var total: array<f32, 8>;
  var mean: array<vec4f, 8>;
  var square: array<vec4f, 8>;
  let radius = i32(size);
  for (var dy = 0; dy <= radius; dy++) {
    for (var dx = select(-radius, 1, dy == 0); dx <= radius; dx++) {
      let p = vec2f(f32(dx), f32(dy)) / f32(radius);
      let falloff = exp(-3.0 * dot(p, p));
      let straight = overlap(p);
      let diagonal = overlap(vec2f(p.x - p.y, p.x + p.y) * 0.70710678);
      var sector = array<f32, 8>(
        straight.x, diagonal.x, straight.y, diagonal.y,
        straight.z, diagonal.z, straight.w, diagonal.w);
      let near = pixel(x + dx, y + dy);
      let far = pixel(x - dx, y - dy);
      ${counted(style, 8, gather)}
    }
  }
  var sum = vec4f(0.0);
  ${counted(style, 8, combine)}
  dst[id] = sum / sum.w;
}`;
}

/** Sums 8 octaves of value noise. It has no arrays, so it shows whether
 *  unrolling matters for a loop without them. */
function noiseWgsl(style: Style): string {
  const octave = `
      let scale = f32(1u << u32(i));
      sum += noise(p * scale + f32(i) * 17.0) / scale;`;
  return `${header}${noiseFunctions}${entry}
  var sum = 0.0;
  for (var s = 0u; s < size; s++) {
    let p = src[(id + s) & ${threadPeriod - 1}u].xy * 4.0;
    ${counted(style, 8, octave)}
  }
  dst[id] = vec4f(sum);
}`;
}
