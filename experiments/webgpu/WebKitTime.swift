// Times WGSL kernels through the system's WebKit, which Safari uses too, as
// dawn-time.ts times them through Dawn: the same inputs, one command buffer
// per dispatch, kernels taking turns, and 5 warmup and 50 timed rounds. GPU
// time is the difference of timestamps written at the start and end of the
// compute pass. Prints the timings, and writes them to <out dir>/timings.json.
// Writes each kernel's output to <out dir>/<name>.out.bin.
//
// Unlike dawn-time.ts, it submits the rounds in 5 batches, each with 1 warmup
// round and 10 timed rounds, and waits only between batches. Waiting for each
// pass leaves the GPU idle while the page hears back, and the medians then came
// out up to 4 times as high, with the 10th percentiles unchanged. Submitting
// all 55 rounds at once doesn't work for kernels this slow, because WebKit
// reports the device lost after about 3 seconds of queued work.
// Usage: lockf -k /tmp/gpu-timing.lock webkit-time <out dir> <file.wgsl>...
import AppKit
import WebKit

/// Reports an error in the page's main script, such as a syntax error, which
/// would otherwise leave the tool waiting.
let onError = "window.onerror = m => webkit.messageHandlers.host.postMessage({ kind: 'error', name: '', text: String(m) });"

/// Runs in the page, and posts each kernel's output and then the timings.
let script = """
  const post = (kind, name, text) => webkit.messageHandlers.host.postMessage({ kind, name, text });
  const batches = 5, batchRounds = 11;
  let device, src, dst, steps, querySet, readback;

  (async () => {
    try {
      const adapter = await navigator.gpu.requestAdapter({ powerPreference: "high-performance" });
      device = await adapter.requestDevice({ requiredFeatures: ["timestamp-query"] });
      device.addEventListener("uncapturederror", e => post("error", "", e.error.message));
      device.lost.then(info => post("error", "", "WebKit lost the device: " + info.message));
      const storage = GPUBufferUsage.STORAGE | GPUBufferUsage.COPY_DST | GPUBufferUsage.COPY_SRC;
      src = buffer(storage, inputData());
      dst = buffer(storage, new Float32Array(1 << 20));
      steps = buffer(GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST, new Uint32Array([256]));
      readback = device.createBuffer({ size: dst.size, usage: GPUBufferUsage.MAP_READ | GPUBufferUsage.COPY_DST });

      const kernels = shaders.map(kernel);
      querySet = device.createQuerySet({ type: "timestamp", count: kernels.length * batchRounds * 2 });
      for (const k of kernels) {
        dispatch(k);
        post("output", k.name, base64(await read(dst, dst.size)));
      }
      const samples = kernels.map(() => []);
      for (let batch = 0; batch < batches; batch++) {
        for (let round = 0; round < batchRounds; round++) {
          kernels.forEach((k, i) => dispatch(k, (round * kernels.length + i) * 2));
        }
        const ms = await passTimes();
        // The batch's first round is a warmup, after the wait.
        ms.slice(kernels.length).forEach((t, pass) => samples[pass % kernels.length].push(t));
      }
      const timings = kernels.map((k, i) => ({ name: k.name, ...stats(samples[i]) }));
      post("timings", "", JSON.stringify(timings, null, 1) + "\\n");
    } catch (e) { post("error", "", String(e.message)); }
  })();

  function kernel({ name, code }) {
    const module = device.createShaderModule({ code });
    const pipeline = device.createComputePipeline({ layout: "auto", compute: { module } });
    const entries = [src, dst, steps].map((b, binding) => ({ binding, resource: { buffer: b } }));
    const bindGroup = device.createBindGroup({ layout: pipeline.getBindGroupLayout(0), entries });
    return { name, pipeline, bindGroup };
  }

  // Submits one dispatch of `k` in its own command buffer. With `query`, the
  // pass writes its start and end times to that query and the next.
  function dispatch(k, query) {
    const encoder = device.createCommandEncoder();
    const stamps = { querySet, beginningOfPassWriteIndex: query, endOfPassWriteIndex: query + 1 };
    const pass = encoder.beginComputePass(query === undefined ? {} : { timestampWrites: stamps });
    pass.setPipeline(k.pipeline);
    pass.setBindGroup(0, k.bindGroup);
    pass.dispatchWorkgroups(262144 / 64);
    pass.end();
    device.queue.submit([encoder.finish()]);
  }

  // Returns the GPU time in ms of each pass of a batch, in the order submitted.
  async function passTimes() {
    // Resolve after the passes finish, in case WebKit can otherwise resolve
    // before the last timestamp is written, as wgpu can.
    await device.queue.onSubmittedWorkDone();
    const size = querySet.count * 8;
    const resolve = device.createBuffer({ size, usage: GPUBufferUsage.QUERY_RESOLVE | GPUBufferUsage.COPY_SRC });
    const encoder = device.createCommandEncoder();
    encoder.resolveQuerySet(querySet, 0, querySet.count, resolve, 0);
    device.queue.submit([encoder.finish()]);
    const stamps = new BigUint64Array(await read(resolve, size));
    return Array.from({ length: stamps.length / 2 }, (_, i) => Number(stamps[i * 2 + 1] - stamps[i * 2]) / 1e6);
  }

  async function read(from, size) {
    const encoder = device.createCommandEncoder();
    encoder.copyBufferToBuffer(from, 0, readback, 0, size);
    device.queue.submit([encoder.finish()]);
    await readback.mapAsync(GPUMapMode.READ, 0, size);
    const data = readback.getMappedRange(0, size).slice(0);
    readback.unmap();
    return data;
  }

  function buffer(usage, data) {
    const b = device.createBuffer({ size: data.byteLength, usage });
    device.queue.writeBuffer(b, 0, data);
    return b;
  }

  // The harness's `in` buffer: 2^18 floats from drand48 after srand48(1).
  function inputData() {
    const a = 0x5deece66dn;
    const mask = (1n << 48n) - 1n;
    let x = (1n << 16n) | 0x330en;
    return Float32Array.from({ length: 1 << 18 }, () => {
      x = (a * x + 0xbn) & mask;
      return Number(x) / 2 ** 48;
    });
  }

  // The median and 10th and 90th percentiles, interpolated as the harness does.
  function stats(samples) {
    const s = [...samples].sort((a, b) => a - b);
    const at = p => {
      const i = p * (s.length - 1);
      const lo = Math.floor(i);
      return s[lo] + (s[Math.min(lo + 1, s.length - 1)] - s[lo]) * (i - lo);
    };
    return { median: at(0.5), p10: at(0.1), p90: at(0.9) };
  }

  function base64(data) {
    const bytes = new Uint8Array(data);
    let text = "";
    for (let i = 0; i < bytes.length; i += 32768) text += String.fromCharCode(...bytes.subarray(i, i + 32768));
    return btoa(text);
  }
  """

final class Host: NSObject, WKScriptMessageHandler {
  let outDir: String
  var webView: WKWebView!

  init(outDir: String) { self.outDir = outDir }

  func load(_ shaders: [[String: String]]) {
    let config = WKWebViewConfiguration()
    config.userContentController.add(self, name: "host")
    // A web view outside a window is inactive, and by default WebKit then
    // delays its work. A run that waited for each pass took over 10 minutes
    // that way, against 11 seconds.
    config.preferences.inactiveSchedulingPolicy = .none
    webView = WKWebView(frame: .zero, configuration: config)
    let json = String(data: try! JSONSerialization.data(withJSONObject: shaders), encoding: .utf8)!
    let main = "const shaders = \(json);\n\(script)"
    let page = "<!doctype html><meta charset=\"utf-8\"><script>\(onError)</script><script>\(main)</script>"
    // WebGPU needs a secure origin, which an https base URL gives the page.
    webView.loadHTMLString(page, baseURL: URL(string: "https://loop-unroll.test/"))
  }

  func userContentController(_ c: WKUserContentController, didReceive message: WKScriptMessage) {
    guard let m = message.body as? [String: String], let kind = m["kind"], let text = m["text"] else { return }
    switch kind {
    case "output":
      try! Data(base64Encoded: text)!.write(to: URL(fileURLWithPath: "\(outDir)/\(m["name"]!).out.bin"))
    case "timings":
      try! text.write(toFile: "\(outDir)/timings.json", atomically: true, encoding: .utf8)
      report(text)
      exit(0)
    default: fail(text)
    }
  }
}

func report(_ json: String) {
  let timings = try! JSONSerialization.jsonObject(with: json.data(using: .utf8)!) as! [[String: Any]]
  for t in timings {
    let ms = ["median", "p10", "p90"].map { String(format: "%9.3f", t[$0] as! Double) }
    let name = (t["name"] as! String).padding(toLength: 12, withPad: " ", startingAt: 0)
    print("\(name)\(ms[0]) ms  p10\(ms[1])  p90\(ms[2])")
  }
}

func fail(_ text: String) -> Never {
  FileHandle.standardError.write("webkit-time: \(text)\n".data(using: .utf8)!)
  exit(1)
}

let args = CommandLine.arguments
guard args.count >= 3 else { fail("usage: webkit-time <out dir> <file.wgsl>...") }
try! FileManager.default.createDirectory(atPath: args[1], withIntermediateDirectories: true)
let shaders = args[2...].map { path -> [String: String] in
  let name = URL(fileURLWithPath: path).deletingPathExtension().lastPathComponent
  return ["name": name, "code": try! String(contentsOfFile: path, encoding: .utf8)]
}
let app = NSApplication.shared
app.setActivationPolicy(.prohibited)
let host = Host(outDir: args[1])
host.load(shaders)
DispatchQueue.main.asyncAfter(deadline: .now() + 300) { fail("timed out") }
app.run()
