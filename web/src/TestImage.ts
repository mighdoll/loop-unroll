/** Pixels as rgba floats, row by row. */
export type Pixels = Float32Array<ArrayBuffer>;

export const imageSize = 256;

/** @return an image with stripes, rings, hard edges, and a little noise, so
 *  that a filter guided by local structure sees varied directions */
export function testImage(): Pixels {
  const pixels = new Float32Array(imageSize * imageSize * 4);
  let noise = 1;
  for (let y = 0; y < imageSize; y++) {
    for (let x = 0; x < imageSize; x++) {
      const shade = shapeAt(x, y);
      for (let c = 0; c < 3; c++) {
        noise = (Math.imul(noise, 1664525) + 1013904223) >>> 0;
        const tint = 0.6 + 0.4 * Math.cos((x + y) / 90 + c * 2);
        pixels[(y * imageSize + x) * 4 + c] = shade * tint + (noise / 2 ** 32) * 0.03;
      }
      pixels[(y * imageSize + x) * 4 + 3] = 1;
    }
  }
  return pixels;
}

/** @return the image's structure tensor: products of its horizontal and
 *  vertical gradients (xx, xy, xy, yy), summed over color and then blurred */
export function structureTensor(image: Pixels): Pixels {
  const tensor = new Float32Array(image.length);
  for (let y = 0; y < imageSize; y++) {
    for (let x = 0; x < imageSize; x++) {
      let [xx, xy, yy] = [0, 0, 0];
      for (let c = 0; c < 3; c++) {
        const dx = (image[at(x + 1, y) + c] - image[at(x - 1, y) + c]) / 2;
        const dy = (image[at(x, y + 1) + c] - image[at(x, y - 1) + c]) / 2;
        xx += dx * dx;
        xy += dx * dy;
        yy += dy * dy;
      }
      tensor.set([xx, xy, xy, yy], at(x, y));
    }
  }
  return blur(blur(tensor, 1, 0), 0, 1);
}

/** @return the brightness of the pattern in each quarter of the image */
function shapeAt(x: number, y: number): number {
  const half = imageSize / 2;
  const [u, v] = [x % half, y % half];
  const fromCenter = Math.hypot(u - half / 2, v - half / 2);
  if (x < half && y < half) return Math.sin(u / 3 + Math.sin(v / 20) * 4) > 0 ? 0.9 : 0.2;
  if (y < half) return 0.5 + 0.4 * Math.sin(fromCenter / 2);
  if (x < half) return fromCenter < half / 3 ? 0.85 : 0.25;
  return 0.2 + 0.6 * (u / half);
}

/** @return `pixels` after a Gaussian blur of radius 4 along one axis */
function blur(pixels: Pixels, stepX: number, stepY: number): Pixels {
  const offsets = [-4, -3, -2, -1, 0, 1, 2, 3, 4];
  const weights = offsets.map(o => Math.exp((-o * o) / 8));
  const total = weights.reduce((a, b) => a + b);
  const result = new Float32Array(pixels.length);
  for (let y = 0; y < imageSize; y++) {
    for (let x = 0; x < imageSize; x++) {
      for (const [i, o] of offsets.entries()) {
        const from = at(x + o * stepX, y + o * stepY);
        for (let c = 0; c < 4; c++) result[at(x, y) + c] += (pixels[from + c] * weights[i]) / total;
      }
    }
  }
  return result;
}

/** @return the index of a pixel's first channel, clamped to the image */
function at(x: number, y: number): number {
  const clamp = (v: number) => Math.min(Math.max(v, 0), imageSize - 1);
  return (clamp(y) * imageSize + clamp(x)) * 4;
}
