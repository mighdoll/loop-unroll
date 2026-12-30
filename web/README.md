# Unrolling test page

This page times a few WebGPU shaders with their loops as written and with the
loops unrolled in WGSL. It shows whether unrolling in source helps on the
visitor's GPU and browser. The results are text to copy, and nothing is
uploaded.

```sh
pnpm install
pnpm dev      # serve it locally
pnpm build    # write a static site to dist/
pnpm test     # check the shaders through Dawn, without a browser
```

`dist/` uses relative paths, so any static host can serve it. WebGPU needs
https, except on localhost.

## Reading the results

- A speedup near 1 means that unrolling in source doesn't help there. The driver
  may have unrolled the loop by itself, or the GPU may handle indexed arrays
  well.
- The page measures the browser and the driver together. Comparing Chrome and
  Firefox on one machine helps to separate them, because they generate different
  code.
- The page can't test unroll hints, because WGSL has none.

| Shader         | What it tests                                                     |
| -------------- | ----------------------------------------------------------------- |
| `array-4` to `array-32` | a small loop body that indexes two arrays, at 4 sizes    |
| `while-8`      | `array-8` with its loops written as `while`, which makes Chrome add a loop counter |
| `filter-8`     | a larger loop body, in an edge preserving image filter            |
| `kuwahara`     | the Blender shader that [a post](https://aras-p.info/blog/2026/10/05/Unroll-a-loop-make-shader-10x-faster/) made 10x faster by unrolling |
| `noise-8`      | a loop with no arrays, where unrolling should matter little       |

The unrolled versions declare the index of each copy with `let` or `const`. The
[main README](../README.md#unrolling-in-a-preprocessor) explains the difference.

`src/Kuwahara.ts` is a port of Blender's shader at commit `34c1fdf851cf`, and is
licensed GPL-2.0-or-later. On three 256x256 crops of the test image in
[experiments/kuwahara](../experiments/kuwahara/README.md), its output matches
the Metal port there to within 0.0001. The page makes its own 256x256 image.

## Stress test

`stress.html` unrolls loops of 8 to 256 iterations, to find where unrolling makes
a shader slower, slow to compile, or too big for the driver. It has three loop
bodies, because arrays use registers and a large body makes long code.

- After a failure, it skips longer loops with the same body and goes on with a
  new device. A failure is a rejected pipeline, a lost device, or a step that
  takes over a minute.
- It saves its progress in local storage before each step. If a driver problem
  closes the page, opening it again shows the results so far, with the step that
  it stopped in, and offers to continue.
- It adds a random constant to each shader, so that browsers and drivers don't
  reuse compiled code from an earlier run. Compile times would otherwise be too
  short.

## WebKit's loop counter

`public/webkit-loop-counter.html` is a test case for WebKit bug reports. It shows
that WebKit's loop counter stops finite loops after 1048576 iterations, and how
much the counter slows down short loops. The first problem is in WebKit
331759@main (December 2026), and not in Safari 27.2.

## Deploying

The site is on Cloudflare Pages, at https://loop-unroll.wesl-lang.dev. Commit
first, because the build packs the last commit of `web/` into
`dist/source.tar.gz`. The page links to that archive as its source code, as the
GPL requires.

```sh
pnpm deploy:site
```

Setting up the Pages project is needed only once.

```sh
alias wrangler="pnpx --allow-build=esbuild --allow-build=workerd wrangler"
wrangler login
wrangler pages project create loop-unroll --production-branch main
```

After the first deploy, add `loop-unroll.wesl-lang.dev` to the project in the
Cloudflare dashboard, under Custom domains. Wrangler has no command for that.

## Timing

Each pass is sized to take about 10 ms, and the three versions of a shader take
turns. The passes are queued together, because an idle GPU lowers its clock
speed. Without GPU timestamps, the page uses longer passes and the wall clock.

[results/](results/README.md) has the results from each device so far, and
[results/stress/](results/stress/) those of the stress test.
