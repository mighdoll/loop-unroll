// Writes the MSL that the system's WebKit generates for WGSL compute shaders,
// as <out dir>/<name>.metal. Safari uses the same WebKit.
//
// When Metal rejects the MSL, WebKit's pipeline error includes it. So each
// shader gets one extra statement at the end of its last function, a sum of
// 300 terms. WebKit writes the sum with a pair of parentheses around each
// addition, and Metal's compiler stops at 256 nested parentheses. The
// statement is then cut from the reported MSL.
// Usage: webkit-msl <out dir> <file.wgsl>...
import AppKit
import WebKit

let terms = 300

/// Reports an error in the page's main script, such as a syntax error, which
/// would otherwise leave the tool waiting.
let onError = "window.onerror = m => webkit.messageHandlers.host.postMessage({ kind: 'error', name: '', text: String(m) });"

/// Runs in the page. It creates a pipeline for each shader, and posts the
/// message of the error that WebKit reports.
let script = """
  const post = (kind, name, text) => webkit.messageHandlers.host.postMessage({ kind, name, text: String(text) });
  (async () => {
    try {
      const adapter = await navigator.gpu.requestAdapter();
      const device = await adapter.requestDevice();
      for (const { name, code } of shaders) {
        const module = device.createShaderModule({ code });
        const info = await module.getCompilationInfo();
        const error = info.messages.find(m => m.type === "error");
        if (error) throw new Error(name + ": " + error.message);
        try {
          await device.createComputePipelineAsync({ layout: "auto", compute: { module } });
        } catch (e) {
          if (!(e instanceof GPUPipelineError)) throw e;
          post("msl", name, e.message);
          continue;
        }
        throw new Error(name + ": Metal compiled the shader, so WebKit reported no MSL");
      }
      post("done", "", "");
    } catch (e) { post("error", "", e.message); }
  })();
  """

final class Host: NSObject, WKScriptMessageHandler {
  let outDir: String
  var webView: WKWebView!

  init(outDir: String) { self.outDir = outDir }

  func load(_ shaders: [[String: String]]) {
    let config = WKWebViewConfiguration()
    config.userContentController.add(self, name: "host")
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
    case "msl":
      let name = m["name"]!
      try! mslWithoutSum(text, name).write(toFile: "\(outDir)/\(name).metal", atomically: true, encoding: .utf8)
    case "done": exit(0)
    default: fail(text)
    }
  }
}

/// @return the WGSL with the sum as the last statement of its last function
func withSum(_ wgsl: String) -> String {
  guard let close = wgsl.range(of: "}", options: .backwards) else { fail("no closing brace in the WGSL") }
  let sum = Array(repeating: "wk_sum", count: terms).joined(separator: " + ")
  return wgsl.replacingCharacters(in: close, with: "  var wk_sum = 0.0;\n  wk_sum = \(sum);\n}")
}

/// @return the MSL in WebKit's error message, without the two lines that
/// declare the sum's variable and assign the sum
func mslWithoutSum(_ error: String, _ name: String) -> String {
  guard let start = error.range(of: "generated metal:\n"),
    let end = error.range(of: " - error ", options: .backwards)
  else { fail("\(name): no MSL in WebKit's error: \(error.prefix(400))") }
  var lines = error[start.upperBound..<end.lowerBound].components(separatedBy: "\n")
  let sums = lines.indices.filter { lines[$0].filter { $0 == "(" }.count >= terms - 1 }
  guard sums.count == 1, let i = sums.first, i > 0 else { fail("\(name): expected one sum, found \(sums.count)") }
  let variable = lines[i].trimmingCharacters(in: .whitespaces).prefix { $0 != " " }
  guard lines[i - 1].trimmingCharacters(in: .whitespaces) == "float \(variable) = 0.;" else {
    fail("\(name): expected the declaration of \(variable) before the sum, found: \(lines[i - 1])")
  }
  lines.removeSubrange((i - 1)...i)
  return lines.joined(separator: "\n") + "\n"
}

func fail(_ text: String) -> Never {
  FileHandle.standardError.write("webkit-msl: \(text)\n".data(using: .utf8)!)
  exit(1)
}

let args = CommandLine.arguments
guard args.count >= 3 else { fail("usage: webkit-msl <out dir> <file.wgsl>...") }
try! FileManager.default.createDirectory(atPath: args[1], withIntermediateDirectories: true)
let shaders = args[2...].map { path -> [String: String] in
  let name = URL(fileURLWithPath: path).deletingPathExtension().lastPathComponent
  return ["name": name, "code": withSum(try! String(contentsOfFile: path, encoding: .utf8))]
}
let app = NSApplication.shared
app.setActivationPolicy(.prohibited)
let host = Host(outDir: args[1])
host.load(shaders)
DispatchQueue.main.asyncAfter(deadline: .now() + 120) { fail("timed out") }
app.run()
