import AppKit
import Combine
import WebKit

/// The reading planet, floating on the desktop without a window frame.
/// The picture itself is the page in mac/planet.
final class PlanetWindow: NSObject, WKNavigationDelegate, WKScriptMessageHandler {
    static let shared = PlanetWindow()

    private static let size = NSSize(width: 240, height: 236)
    private var panel: PlanetPanel?
    private var webView: PlanetWebView?
    private var subscription: AnyCancellable?
    private var loaded = false
    private var planet: String?
    /// Opened by plugging in the Pala, so unplugging closes it again.
    private var automatic = false

    func show(model: SyncModel, automatic: Bool) {
        if panel == nil { build(model: model) }
        guard let panel else { return }
        if !panel.isVisible { self.automatic = automatic }
        if !automatic { self.automatic = false }
        // Never takes the keyboard away from the app in use
        panel.orderFrontRegardless()
    }

    func hideIfAutomatic() {
        if automatic { panel?.orderOut(nil) }
    }

    private func build(model: SyncModel) {
        guard let folder = Self.pageFolder() else { return }
        let config = WKWebViewConfiguration()
        config.userContentController.add(self, name: "close")
        let web = PlanetWebView(frame: NSRect(origin: .zero, size: Self.size), configuration: config)
        web.setValue(false, forKey: "drawsBackground")
        web.navigationDelegate = self
        web.loadFileURL(folder.appendingPathComponent("index.html"), allowingReadAccessTo: folder)

        let p = PlanetPanel(contentRect: NSRect(origin: .zero, size: Self.size),
                            styleMask: [.borderless, .nonactivatingPanel], backing: .buffered, defer: false)
        p.isOpaque = false
        p.backgroundColor = .clear
        p.hasShadow = false
        p.hidesOnDeactivate = false
        p.isReleasedWhenClosed = false
        p.collectionBehavior = [.moveToActiveSpace]
        let backdrop = Self.backdrop()
        web.autoresizingMask = [.width, .height]
        backdrop.autoresizingMask = [.width, .height]
        let content = NSView(frame: NSRect(origin: .zero, size: Self.size))
        content.addSubview(backdrop)
        content.addSubview(web)
        p.contentView = content
        if !p.setFrameUsingName("LeseplanetFenster"), let screen = NSScreen.main?.visibleFrame {
            p.setFrameOrigin(NSPoint(x: screen.maxX - Self.size.width - 10, y: screen.maxY - Self.size.height - 10))
        }
        p.setFrameAutosaveName("LeseplanetFenster")

        panel = p
        webView = web
        subscription = model.$planetJSON.sink { [weak self] json in
            self?.planet = json
            self?.update()
        }
    }

    /// Blurs what lies behind the planet and makes it a little lighter (darker in dark
    /// mode), in a circle that fades out towards its edge.
    private static func backdrop() -> NSView {
        let view = NSVisualEffectView(frame: NSRect(origin: .zero, size: size))
        view.material = .popover
        view.blendingMode = .behindWindow
        view.state = .active   // also while another app is in front
        view.maskImage = NSImage(size: size, flipped: false) { rect in
            let centre = NSPoint(x: rect.midX, y: rect.midY + 6)   // the page draws the planet a little higher
            NSGradient(colorsAndLocations: (.black, 0), (.black, 0.7), (.clear, 1))?
                .draw(fromCenter: centre, radius: 0, toCenter: centre, radius: 112, options: [])
            return true
        }
        return view
    }

    private static func pageFolder() -> URL? {
        if let url = Bundle.main.resourceURL?.appendingPathComponent("planet"),
           FileManager.default.fileExists(atPath: url.appendingPathComponent("index.html").path) { return url }
        // Development fallback: folder made by mac/planet/collect.sh
        return ProcessInfo.processInfo.environment["PALA_PLANET_DIR"].map { URL(fileURLWithPath: $0) }
    }

    private func update() {
        guard loaded else { return }
        webView?.evaluateJavaScript("show(\(planet ?? "null"))", completionHandler: nil)
    }

    func webView(_ webView: WKWebView, didFinish navigation: WKNavigation!) {
        loaded = true
        update()
    }

    func webViewWebContentProcessDidTerminate(_ webView: WKWebView) {
        loaded = false
        webView.reload()
    }

    func userContentController(_ controller: WKUserContentController, didReceive message: WKScriptMessage) {
        panel?.orderOut(nil)
    }
}

private final class PlanetPanel: NSPanel {
    override var canBecomeKey: Bool { true }

    override func cancelOperation(_ sender: Any?) { orderOut(nil) }
}

/// Dragging moves the window, a click goes to the page. The mouse is passed on by
/// hand because the page wouldn't notice it while another app is active.
private final class PlanetWebView: WKWebView {
    private var dragStart: (mouse: NSPoint, origin: NSPoint)?
    private var dragged = false
    private var tracking: NSTrackingArea?
    private lazy var tracker = Tracker(view: self)

    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }

    override func mouseDown(with event: NSEvent) {
        guard let window else { return }
        dragStart = (NSEvent.mouseLocation, window.frame.origin)
        dragged = false
    }

    override func mouseDragged(with event: NSEvent) {
        guard let window, let start = dragStart else { return }
        let now = NSEvent.mouseLocation
        let dx = now.x - start.mouse.x, dy = now.y - start.mouse.y
        if abs(dx) + abs(dy) > 3 { dragged = true }
        if dragged { window.setFrameOrigin(NSPoint(x: start.origin.x + dx, y: start.origin.y + dy)) }
    }

    override func mouseUp(with event: NSEvent) {
        if dragStart != nil && !dragged { send("tap", event) }
        dragStart = nil
    }

    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        if let tracking { removeTrackingArea(tracking) }
        let area = NSTrackingArea(rect: bounds, options: [.mouseMoved, .mouseEnteredAndExited, .activeAlways],
                                  owner: tracker, userInfo: nil)
        addTrackingArea(area)
        tracking = area
    }

    fileprivate func send(_ function: String, _ event: NSEvent) {
        let p = convert(event.locationInWindow, from: nil)
        let y = isFlipped ? p.y : bounds.height - p.y
        evaluateJavaScript("\(function)(\(Double(p.x)), \(Double(y)))", completionHandler: nil)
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
