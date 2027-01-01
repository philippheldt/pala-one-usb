import SwiftUI
import WebKit

/// The reading planet, on a transparent background. The picture itself is the page
/// in mac/planet.
struct PlanetView: NSViewRepresentable {
    private static let zoom: CGFloat = 1.5
    static let size = CGSize(width: 200 * zoom, height: 186 * zoom)
    /// Reading planet as JSON, as last seen on the Pala.
    let planet: String?

    func makeCoordinator() -> Coordinator { Coordinator() }

    func makeNSView(context: Context) -> WKWebView {
        let web = PlanetWebView(frame: CGRect(origin: .zero, size: Self.size), configuration: WKWebViewConfiguration())
        web.setValue(false, forKey: "drawsBackground")
        web.pageZoom = Self.zoom
        web.navigationDelegate = context.coordinator
        if let folder = Self.pageFolder() {
            web.loadFileURL(folder.appendingPathComponent("index.html"), allowingReadAccessTo: folder)
        }
        return web
    }

    func updateNSView(_ web: WKWebView, context: Context) {
        context.coordinator.show(planet, in: web)
    }

    private static func pageFolder() -> URL? {
        if let url = Bundle.main.resourceURL?.appendingPathComponent("planet"),
           FileManager.default.fileExists(atPath: url.appendingPathComponent("index.html").path) { return url }
        // Development fallback: folder made by mac/planet/collect.sh
        return ProcessInfo.processInfo.environment["PALA_PLANET_DIR"].map { URL(fileURLWithPath: $0) }
    }

    final class Coordinator: NSObject, WKNavigationDelegate {
        private var loaded = false
        private var planet: String?

        func show(_ planet: String?, in web: WKWebView) {
            self.planet = planet
            // The page ignores a planet that hasn't changed
            if loaded { web.evaluateJavaScript("show(\(planet ?? "null"))", completionHandler: nil) }
        }

        func webView(_ web: WKWebView, didFinish navigation: WKNavigation!) {
            loaded = true
            show(planet, in: web)
        }

        func webViewWebContentProcessDidTerminate(_ web: WKWebView) {
            loaded = false
            web.reload()
        }
    }
}

/// Passes the mouse on to the page by hand: hover(), leave() and tap().
private final class PlanetWebView: WKWebView {
    private var tracking: NSTrackingArea?
    private lazy var tracker = Tracker(view: self)

    override func mouseDown(with event: NSEvent) {}
    override func mouseDragged(with event: NSEvent) {}
    override func mouseUp(with event: NSEvent) { send("tap", event) }
    override func menu(for event: NSEvent) -> NSMenu? { nil }   // no "Reload"

    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        if let tracking { removeTrackingArea(tracking) }
        let area = NSTrackingArea(rect: bounds, options: [.mouseMoved, .mouseEnteredAndExited, .activeInActiveApp],
                                  owner: tracker, userInfo: nil)
        addTrackingArea(area)
        tracking = area
    }

    fileprivate func send(_ function: String, _ event: NSEvent) {
        let p = convert(event.locationInWindow, from: nil)
        let y = isFlipped ? p.y : bounds.height - p.y
        evaluateJavaScript("\(function)(\(Double(p.x / pageZoom)), \(Double(y / pageZoom)))", completionHandler: nil)
    }

    private final class Tracker: NSResponder {
        private weak var view: PlanetWebView?

        init(view: PlanetWebView) {
            self.view = view
            super.init()
        }

        required init?(coder: NSCoder) { nil }

        override func mouseEntered(with event: NSEvent) { view?.send("hover", event) }
        override func mouseMoved(with event: NSEvent) { view?.send("hover", event) }
        override func mouseExited(with event: NSEvent) { view?.evaluateJavaScript("leave()", completionHandler: nil) }
    }
}
