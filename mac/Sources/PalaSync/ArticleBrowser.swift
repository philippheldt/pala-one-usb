import SwiftUI
import WebKit

/// What `articles/article.js` read from a web page.
struct Article: Decodable, Equatable {
    enum State: String, Decodable { case ok, locked, none }

    let state: State
    let title: String
    let text: String
    let words: Int
    /// Address with the whole article, if this page shows only a part of it
    let whole: URL?

    /// Name of the file, as the title but without what file systems and the Pala don't take.
    static func fileName(_ title: String) -> String {
        var name = title.components(separatedBy: CharacterSet(charactersIn: "/\\:*?\"<>|„“”»«").union(.controlCharacters))
            .joined(separator: " ").split(separator: " ").joined(separator: " ")
        // Without letters the sync couldn't tell it from others
        if bookKey(name).isEmpty { name = "Artikel " + name }
        while name.utf8.count > 60 {
            guard let space = name.lastIndex(of: " ") else {
                while name.utf8.count > 60 { name.removeLast() }
                break
            }
            name = String(name[..<space])
        }
        return name.trimmingCharacters(in: CharacterSet(charactersIn: " .,-–—")) + ".txt"
    }

    enum Saved: Equatable { case new, already }

    /// Puts it into the sync folder. A file that is there stays as it is.
    func save(to folder: URL) throws -> Saved {
        let file = folder.appendingPathComponent(Self.fileName(title))
        let key = bookKey(file.lastPathComponent)
        let there = try FileManager.default.contentsOfDirectory(at: folder, includingPropertiesForKeys: nil)
        if there.contains(where: { ["txt", "md", "epub"].contains($0.pathExtension.lowercased()) && bookKey($0.lastPathComponent) == key }) {
            return .already
        }
        try Data(text.utf8).write(to: file, options: .atomic)
        return .new
    }

    private static func scripts() -> String? {
        let bundled = Bundle.main.resourceURL?.appendingPathComponent("articles")
        // Development fallback: PALA_ARTICLES_DIR=/path/to/mac/articles
        let folders = [bundled, ProcessInfo.processInfo.environment["PALA_ARTICLES_DIR"].map { URL(fileURLWithPath: $0) }]
        for folder in folders.compactMap({ $0 }) {
            let files = ["Readability.js", "article.js"].compactMap {
                try? String(contentsOf: folder.appendingPathComponent($0), encoding: .utf8)
            }
            if files.count == 2 { return files.joined(separator: "\n") }
        }
        return nil
    }

    /// Reads the open page, in a world of its own, so the page and the script don't see each other.
    @MainActor
    static func read(_ web: WKWebView) async throws -> Article {
        guard let scripts = scripts() else { throw CocoaError(.fileNoSuchFile) }
        let result = try await web.callAsyncJavaScript(scripts + "\nreturn JSON.stringify(palaArticle());",
                                                       arguments: [:], in: nil, contentWorld: .defaultClient)
        guard let json = result as? String else { throw CocoaError(.coderReadCorrupt) }
        return try JSONDecoder().decode(Article.self, from: Data(json.utf8))
    }
}

/// The built-in browser. It keeps the logins like any browser, in the app's own storage on this Mac.
@MainActor
final class ArticleBrowser: NSObject, ObservableObject, WKNavigationDelegate, WKUIDelegate {
    enum Note: Equatable { case none, busy(String), good(String), bad(String) }

    struct Site: Identifiable {
        let name, host: String
        var id: String { host }
    }

    static let sites = [Site(name: "ZEIT", host: "www.zeit.de"), Site(name: "11FREUNDE", host: "www.11freunde.de"),
                        Site(name: "The Verge", host: "www.theverge.com")]

    let web: WKWebView
    @Published var address = ""
    @Published private(set) var loading = false
    @Published private(set) var canGoBack = false
    @Published private(set) var canGoForward = false
    @Published private(set) var hasPage = false
    @Published private(set) var note = Note.none

    private var waiting: CheckedContinuation<Bool, Never>?
    private var loads = 0
    private var watching: [NSKeyValueObservation] = []
    private var popups: [NSWindow] = []

    override init() {
        let configuration = WKWebViewConfiguration()
        configuration.websiteDataStore = .default()
        web = WKWebView(frame: CGRect(x: 0, y: 0, width: 1000, height: 700), configuration: configuration)
        super.init()
        web.allowsBackForwardNavigationGestures = true
        web.navigationDelegate = self
        web.uiDelegate = self
        let update: (WKWebView) -> Void = { [weak self] _ in
            DispatchQueue.main.async { MainActor.assumeIsolated { self?.update() } }
        }
        watching = [web.observe(\.url) { web, _ in update(web) }, web.observe(\.isLoading) { web, _ in update(web) },
                    web.observe(\.canGoBack) { web, _ in update(web) }, web.observe(\.canGoForward) { web, _ in update(web) }]
    }

    private func update() {
        if let url = web.url, url.absoluteString != "about:blank" {
            if !hasPage || address != url.absoluteString { address = url.absoluteString }
            hasPage = true
        }
        loading = web.isLoading
        canGoBack = web.canGoBack
        canGoForward = web.canGoForward
    }

    /// From what was typed or pasted. Always https.
    nonisolated static func url(_ text: String) -> URL? {
        var text = text.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !text.isEmpty, !text.contains(" ") else { return nil }
        if text.lowercased().hasPrefix("http://") { text = String(text.dropFirst(7)) }
        if !text.lowercased().hasPrefix("https://") { text = "https://" + text }
        guard let url = URL(string: text), let host = url.host, host.contains(".") else { return nil }
        return url
    }

    func open(_ text: String) {
        guard let url = Self.url(text) else {
            note = .bad("Das ist keine Internetadresse.")
            return
        }
        note = .none
        web.load(URLRequest(url: url))
    }

    /// Takes the article of the open page into the sync folder.
    func take(into folder: URL?) async {
        guard let folder else {
            note = .bad("Wähle zuerst unten rechts im Hauptfenster den Sync-Ordner.")
            return
        }
        if case .busy = note { return }
        note = .busy("Artikel wird gelesen …")
        do {
            var article = try await Article.read(web)
            if let whole = article.whole, whole.host == web.url?.host {
                note = .busy("Alle Seiten werden geladen …")
                guard await load(whole) else {
                    note = .bad("Der Artikel hat mehrere Seiten, und die Gesamtansicht lädt nicht.")
                    return
                }
                article = try await Article.read(web)
            }
            let site = (web.url?.host ?? "der Seite").replacingOccurrences(of: "www.", with: "")
            switch article.state {
            case .none:
                note = .bad("Auf dieser Seite ist kein Artikel zu erkennen.")
            case .locked:
                note = .bad("Hier ist nur der Anfang lesbar. Bist du bei \(site) angemeldet?")
            case .ok:
                let saved = try article.save(to: folder)
                note = saved == .new ? .good("„\(article.title)“ ist beim nächsten Sync dabei, \(article.words) Wörter.")
                    : .good("„\(article.title)“ liegt schon im Sync-Ordner.")
            }
        } catch {
            note = .bad("Das hat nicht geklappt: \(error.localizedDescription)")
        }
    }

    private func load(_ url: URL) async -> Bool {
        await withCheckedContinuation { continuation in
            waiting = continuation
            loads += 1
            let load = loads
            guard web.load(URLRequest(url: url)) != nil else { return finished(false) }
            // A page that never ends loading must not block the button
            DispatchQueue.main.asyncAfter(deadline: .now() + 30) { [weak self] in
                MainActor.assumeIsolated { if self?.loads == load { self?.finished(false) } }
            }
        }
    }

    private func finished(_ good: Bool) {
        waiting?.resume(returning: good)
        waiting = nil
    }

    // MARK: - Web view

    func webView(_ web: WKWebView, didStartProvisionalNavigation navigation: WKNavigation!) {
        guard web === self.web, waiting == nil else { return }
        note = .none
    }

    func webView(_ web: WKWebView, didFinish navigation: WKNavigation!) { if web === self.web { finished(true) } }
    func webView(_ web: WKWebView, didFail navigation: WKNavigation!, withError error: Error) { failed(web, error) }
    func webView(_ web: WKWebView, didFailProvisionalNavigation navigation: WKNavigation!, withError error: Error) { failed(web, error) }

    private func failed(_ web: WKWebView, _ error: Error) {
        guard web === self.web else { return }
        let error = error as NSError
        // Left for another page before it was there: no error
        if error.domain == NSURLErrorDomain && error.code == NSURLErrorCancelled || error.domain == "WebKitErrorDomain" { return }
        if waiting != nil { finished(false) } else { note = .bad("Die Seite lädt nicht: \(error.localizedDescription)") }
    }

    /// Some logins open a window of their own and report back to the page.
    func webView(_ web: WKWebView, createWebViewWith configuration: WKWebViewConfiguration, for action: WKNavigationAction,
                 windowFeatures: WKWindowFeatures) -> WKWebView? {
        if action.navigationType == .linkActivated {
            self.web.load(action.request)
            return nil
        }
        let size = CGSize(width: windowFeatures.width?.doubleValue ?? 520, height: windowFeatures.height?.doubleValue ?? 640)
        let window = NSWindow(contentRect: CGRect(origin: .zero, size: size), styleMask: [.titled, .closable, .resizable],
                              backing: .buffered, defer: false)
        window.isReleasedWhenClosed = false
        let popup = WKWebView(frame: CGRect(origin: .zero, size: size), configuration: configuration)
        popup.uiDelegate = self
        popup.navigationDelegate = self
        window.title = action.request.url?.host ?? "Anmelden"
        window.contentView = popup
        window.center()
        window.makeKeyAndOrderFront(nil)
        popups = popups.filter(\.isVisible) + [window]
        return popup
    }

    func webViewDidClose(_ web: WKWebView) {
        popups.first { $0.contentView === web }?.close()
        popups.removeAll { $0.contentView === web }
    }
}

/// Window of the browser, with AppKit like the others.
@MainActor
enum ArticleWindow {
    private static var window: NSWindow?

    static func show(model: SyncModel) {
        if window == nil {
            let w = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 1060, height: 780),
                             styleMask: [.titled, .closable, .miniaturizable, .resizable], backing: .buffered, defer: false)
            w.title = "Artikel holen"
            w.isReleasedWhenClosed = false
            w.appearance = NSAppearance(named: .aqua)
            w.titlebarAppearsTransparent = true
            w.backgroundColor = .white
            w.contentView = NSHostingView(rootView: ArticleView(browser: ArticleBrowser()).environmentObject(model))
            w.setFrameAutosaveName("PalaArtikel")
            if !w.setFrameUsingName("PalaArtikel") { w.center() }
            window = w
        }
        NSApp.activate(ignoringOtherApps: true)
        window?.makeKeyAndOrderFront(nil)
    }
}

struct ArticleView: View {
    @EnvironmentObject var model: SyncModel
    @ObservedObject var browser: ArticleBrowser

    var body: some View {
        VStack(spacing: 0) {
            bar
            Color(hex: 0xe6eae8).frame(height: 1)
            note
            ZStack {
                WebPage(web: browser.web)
                if !browser.hasPage { start }
            }
        }
        .frame(minWidth: 720, minHeight: 480)
        .background(Color.white)
        .foregroundStyle(Look.text)
        .tint(Look.ground)
    }

    private var bar: some View {
        HStack(spacing: 6) {
            Button { browser.web.goBack() } label: { Image(systemName: "chevron.left") }
                .disabled(!browser.canGoBack).accessibilityLabel("Zurück")
            Button { browser.web.goForward() } label: { Image(systemName: "chevron.right") }
                .disabled(!browser.canGoForward).accessibilityLabel("Vor")
            TextField("Link des Artikels einfügen", text: $browser.address)
                .modifier(LookField())
                .onSubmit { browser.open(browser.address) }
            ForEach(ArticleBrowser.sites) { site in
                Button(site.name) { browser.open(site.host) }
            }
            Button("Artikel übernehmen") { Task { await browser.take(into: model.sourceFolder) } }
                .buttonStyle(LookButton(main: true))
                .disabled(!browser.hasPage || browser.loading && !isBusy || isBusy)
                .help("Legt den Text des offenen Artikels als TXT in den Sync-Ordner")
        }
        .buttonStyle(LookButton())
        .padding(.horizontal, 16)
        .padding(.vertical, 9)
    }

    private var isBusy: Bool { if case .busy = browser.note { return true } else { return false } }

    @ViewBuilder
    private var note: some View {
        switch browser.note {
        case .none: EmptyView()
        case .busy(let text): strip(text, Look.quiet, Look.page)
        case .good(let text): strip(text, Look.leaf, Color(hex: 0xeef5f1))
        case .bad(let text): strip(text, Color(hex: 0xa34a1f), Look.sand)
        }
    }

    private func strip(_ text: String, _ color: Color, _ ground: Color) -> some View {
        Text(text)
            .font(Look.font(12)).foregroundStyle(color)
            .fixedSize(horizontal: false, vertical: true)
            .frame(maxWidth: .infinity, alignment: .leading)
            .padding(.horizontal, 20).padding(.vertical, 9)
            .background(ground)
    }

    private var start: some View {
        VStack(alignment: .leading, spacing: 10) {
            Text("Artikel holen").font(Look.font(16, .semibold))
            Text("Melde dich einmal bei deinen Seiten an. Öffne dann einen Artikel und klicke auf „Artikel übernehmen“.")
                .font(Look.font(12.5, .regular)).fixedSize(horizontal: false, vertical: true)
            HStack(spacing: 8) {
                ForEach(ArticleBrowser.sites) { site in
                    Button(site.name) { browser.open(site.host) }.buttonStyle(LookButton(main: true))
                }
            }
            Text("Die Anmeldungen bleiben auf diesem Mac, wie in einem normalen Browser.")
                .font(Look.font(11, .regular)).foregroundStyle(Look.quiet)
        }
        .frame(width: 420, alignment: .leading)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(Color.white)
    }
}

private struct WebPage: NSViewRepresentable {
    let web: WKWebView
    func makeNSView(context: Context) -> WKWebView { web }
    func updateNSView(_ view: WKWebView, context: Context) {}
}
