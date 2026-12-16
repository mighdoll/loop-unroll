/** GPU time statistics for one kernel, in ms. */
export interface Timing {
  name: string;
  median: number;
  p10: number;
  p90: number;
}

/** @return the harness's `in` buffer: 2^18 floats from drand48 after
 *  srand48(1), so that outputs can be compared with the harness's. */
export function inputData(): Float32Array {
  const a = 0x5deece66dn;
  const mask = (1n << 48n) - 1n;
  let x = (1n << 16n) | 0x330en; // srand48(1)
  return Float32Array.from({ length: 1 << 18 }, () => {
    x = (a * x + 0xbn) & mask;
    return Number(x) / 2 ** 48;
  });
}

/** @return the median and 10th and 90th percentiles of `samples`, which
 *  interpolate linearly between samples, as the harness's do */
export function stats(samples: number[]): Omit<Timing, "name"> {
  const s = [...samples].sort((a, b) => a - b);
  const at = (p: number) => {
    const i = p * (s.length - 1);
    const lo = Math.floor(i);
    return s[lo] + (s[Math.min(lo + 1, s.length - 1)] - s[lo]) * (i - lo);
  };
  return { median: at(0.5), p10: at(0.1), p90: at(0.9) };
}
