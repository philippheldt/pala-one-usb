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

    /// Texts in the sync folder and the folders in it, without the notes.
    static func files(in folder: URL) -> [URL] {
        let all = FileManager.default.enumerator(at: folder, includingPropertiesForKeys: nil, options: [.skipsHiddenFiles])
        return (all?.allObjects as? [URL] ?? []).filter {
            ["txt", "md", "epub"].contains($0.pathExtension.lowercased()) && !$0.pathComponents.contains("Notes")
        }
    }

    /// Put away by the sync after reading
    static func wasRead(_ file: URL, in folder: URL) -> Bool {
        let inside = file.standardizedFileURL.pathComponents.dropFirst(folder.standardizedFileURL.pathComponents.count)
        return inside.count > 1 && inside.first == "Gelesen"
    }

    /// Whether the file holds this article, maybe saved in another way, and not another one with the same title.
    private func isIn(_ file: URL) -> Bool {
        guard file.pathExtension.lowercased() != "epub", let other = try? String(contentsOf: file, encoding: .utf8) else { return true }
        func letters(_ s: String) -> String { String(s.precomposedStringWithCanonicalMapping.lowercased().filter(\.isLetter)) }
        let plain = letters(other)
        let parts = text.components(separatedBy: "\n\n").dropFirst(2).map { String(letters($0).prefix(60)) }.filter { $0.count >= 40 }
        return parts.isEmpty || parts.contains { plain.contains($0) }
    }

    /// Puts it into the sync folder. A file that is there stays as it is.
    func save(to folder: URL) throws -> Saved {
        guard FileManager.default.fileExists(atPath: folder.path) else { throw Instapaper.Problem.folder }
        let files = Self.files(in: folder)
        let base = String(Self.fileName(title).dropLast(4))
        for number in 1...50 {
            let name = ((number == 1 ? base : "\(base) \(number)") + ".txt").precomposedStringWithCanonicalMapping
            // macOS gives names back with ä as a and dots
            let same = files.filter { bookKey($0.lastPathComponent.precomposedStringWithCanonicalMapping) == bookKey(name) }
            if same.contains(where: isIn) { return .already }
            guard same.isEmpty else { continue }
            try Data(text.utf8).write(to: folder.appendingPathComponent(name), options: .atomic)
            return .new
        }
        return .already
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
    /// The page to begin with, with the list of Instapaper
    @Published var showsStart = true
    /// The article of the list that was opened; its page may have another address in the end
    private var entry: URL?
    /// Works without a window
    private let quiet: Bool

    private var waiting: CheckedContinuation<Bool, Never>?
    private var loads = 0
    private var watching: [NSKeyValueObservation] = []
    private var popups: [NSWindow] = []

    init(quiet: Bool = false) {
        self.quiet = quiet
        let configuration = WKWebViewConfiguration()
        if quiet { configuration.mediaTypesRequiringUserActionForPlayback = .all }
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

    func open(_ entry: Instapaper.Entry) {
        open(entry.url.absoluteString)
        self.entry = entry.url
    }

    /// Loads a page and reads it, for the sync. nil: it doesn't load.
    func fetch(_ url: URL) async throws -> Article? {
        guard await load(url) else { return nil }
        var article = try await settled()
        if let whole = article.whole, whole.host == web.url?.host {
            guard await load(whole) else { return nil }
            article = try await settled()
            guard article.whole == nil else { return nil }   // still the first page
        }
        return article
    }

    /// Many pages bring the text, or what belongs to the login, a moment later.
    private func settled() async throws -> Article {
        try await Task.sleep(nanoseconds: 1_500_000_000)
        let first = try await Article.read(web)
        if first.state == .ok { return first }
        try await Task.sleep(nanoseconds: 4_000_000_000)
        return try await Article.read(web)
    }

    func open(_ text: String) {
        guard let url = Self.url(text) else {
            note = .bad("Das ist keine Internetadresse.")
            return
        }
        note = .none
        entry = nil
        showsStart = false
        web.load(URLRequest(url: url))
    }

    /// Takes the article of the open page into the sync folder.
    func take(into folder: URL?, list: Instapaper) async {
        guard let folder else {
            note = .bad("Wähle zuerst unten rechts im Hauptfenster den Sync-Ordner.")
            return
        }
        if case .busy = note { return }
        let opened = [entry, web.url].compactMap { $0 }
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
                if list.connected { opened.forEach { list.markDone($0, folder: folder) } }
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
                MainActor.assumeIsolated {
                    guard let self, self.loads == load else { return }
                    // The text is often there while advertisements still load
                    self.finished(self.web.url?.host == url.host && self.web.estimatedProgress > 0.5)
                }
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
        if error.domain == NSURLErrorDomain && error.code == NSURLErrorCancelled { return }
        // Not a page but a file, for example
        if error.domain == "WebKitErrorDomain" { return finished(false) }
        if waiting != nil { finished(false) } else { note = .bad("Die Seite lädt nicht: \(error.localizedDescription)") }
    }

    /// Some logins open a window of their own and report back to the page.
    func webView(_ web: WKWebView, createWebViewWith configuration: WKWebViewConfiguration, for action: WKNavigationAction,
                 windowFeatures: WKWindowFeatures) -> WKWebView? {
        if quiet { return nil }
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
    private static let browser = ArticleBrowser()

    static func show(model: SyncModel) {
        browser.showsStart = true
        if window == nil {
            let w = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 1060, height: 780),
                             styleMask: [.titled, .closable, .miniaturizable, .resizable], backing: .buffered, defer: false)
            w.title = "Artikel holen"
            w.isReleasedWhenClosed = false
            w.appearance = NSAppearance(named: .aqua)
            w.titlebarAppearsTransparent = true
            w.backgroundColor = .white
            w.contentView = NSHostingView(rootView: ArticleView(browser: browser, list: model.instapaper).environmentObject(model))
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
    @ObservedObject var list: Instapaper
    @State private var link = ""

    var body: some View {
        VStack(spacing: 0) {
            bar
            Color(hex: 0xe6eae8).frame(height: 1)
            note
            ZStack {
                WebPage(web: browser.web)
                if browser.showsStart { start }
            }
        }
        .frame(minWidth: 720, minHeight: 480)
        .background(Color.white)
        .foregroundStyle(Look.text)
        .tint(Look.ground)
    }

    private var bar: some View {
        HStack(spacing: 6) {
            Button { browser.showsStart = true } label: { Image(systemName: "list.bullet") }
                .disabled(browser.showsStart).accessibilityLabel("Liste").help("Zur Liste")
            Button { browser.web.goBack() } label: { Image(systemName: "chevron.left") }
                .disabled(!browser.canGoBack || browser.showsStart).accessibilityLabel("Zurück")
            Button { browser.web.goForward() } label: { Image(systemName: "chevron.right") }
                .disabled(!browser.canGoForward || browser.showsStart).accessibilityLabel("Vor")
            TextField("Link des Artikels einfügen", text: $browser.address)
                .modifier(LookField())
                .onSubmit { browser.open(browser.address) }
            ForEach(ArticleBrowser.sites) { site in
                Button(site.name) { browser.open(site.host) }
            }
            Button("Artikel übernehmen") { Task { await browser.take(into: model.sourceFolder, list: list) } }
                .buttonStyle(LookButton(main: true))
                .disabled(!browser.hasPage || browser.showsStart || browser.loading || isBusy)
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
        ScrollView {
            VStack(alignment: .leading, spacing: 26) {
                VStack(alignment: .leading, spacing: 8) {
                    Text("Deine Seiten").font(Look.font(14, .semibold))
                    text("Melde dich einmal an. Die Anmeldungen bleiben auf diesem Mac, wie in einem normalen Browser.")
                    HStack(spacing: 8) {
                        ForEach(ArticleBrowser.sites) { site in
                            Button(site.name) { browser.open(site.host) }.buttonStyle(LookButton(main: !list.connected))
                        }
                    }
                    .padding(.leading, list.connected ? -10 : 0)
                }
                if list.connected { articles } else { connect }
            }
            .buttonStyle(LookButton())
            .frame(width: 560, alignment: .leading)
            .padding(.vertical, 36)
            .frame(maxWidth: .infinity)
        }
        .background(Color.white)
    }

    private var connect: some View {
        VStack(alignment: .leading, spacing: 8) {
            Text("Artikel von selbst holen").font(Look.font(14, .semibold))
            text("Füge den RSS-Link deiner Instapaper-Liste ein. Dann kommen neue Artikel bei jedem Sync mit, bis du sie archivierst.")
            HStack(spacing: 6) {
                TextField("https://www.instapaper.com/rss/…", text: $link).modifier(LookField())
                    .onSubmit(join)
                Button("Verbinden", action: join).buttonStyle(LookButton(main: true)).disabled(link.isEmpty || list.busy)
            }
            problem
            text("Der Link ist privat. Er bleibt auf diesem Mac.").foregroundStyle(Look.quiet)
        }
    }

    private func join() { Task { await list.connect(link, folder: model.sourceFolder); if list.connected { link = "" } } }

    private var articles: some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack(spacing: 4) {
                Text("Aus Instapaper").font(Look.font(14, .semibold))
                Spacer()
                Button("Trennen") { list.disconnect() }.help("Die App vergisst den Link. Geholte Artikel bleiben.")
                if !list.open.isEmpty {
                    Button("Alle überspringen") { list.skipAll(folder: model.sourceFolder) }
                        .help("Diese Artikel nicht holen, nur die, die du ab jetzt speicherst")
                }
                Button("Jetzt holen") { model.fetchArticles() }.buttonStyle(LookButton(main: true))
            }
            .disabled(list.busy || model.isSyncing)
            if model.isSyncing {
                text(model.currentStep).foregroundStyle(Look.quiet)
            } else if list.message == nil {
                let waiting = list.open.count - list.stuck.count
                text(list.entries.isEmpty ? "Neue Artikel kommen bei jedem Sync von selbst mit."
                     : waiting == 1 ? "1 Artikel ist neu. Er kommt beim nächsten Sync mit."
                     : waiting > 1 ? "\(waiting) Artikel sind neu. Sie kommen bei den nächsten Syncs mit, höchstens \(Instapaper.perSync) auf einmal."
                     : list.stuck.isEmpty ? "Alles geholt. Neue Artikel kommen beim nächsten Sync mit."
                     : "Diese Artikel brauchen dich: öffnen, falls nötig anmelden, dann „Artikel übernehmen“.")
            }
            problem
            VStack(spacing: 0) {
                ForEach(list.stuck + list.open.filter { list.state.trouble[$0.id] == nil }) { entry in
                    HStack(spacing: 10) {
                        VStack(alignment: .leading, spacing: 1) {
                            Text(entry.title).font(Look.font(12.5)).lineLimit(1)
                            Text(list.state.trouble[entry.id].map(Instapaper.text) ?? entry.url.host ?? "")
                                .font(Look.font(11, .regular))
                                .foregroundStyle(list.state.trouble[entry.id] == nil ? Look.quiet : Color(hex: 0xa34a1f))
                        }
                        Spacer()
                        Button("Öffnen") { browser.open(entry) }
                    }
                    .padding(.vertical, 7)
                    .overlay(alignment: .top) { Color(hex: 0xeef1ef).frame(height: 1) }
                }
            }
        }
    }

    @ViewBuilder
    private var problem: some View {
        if let message = list.message { text(message).foregroundStyle(Color(hex: 0xa34a1f)) }
    }

    private func text(_ text: String) -> some View {
        Text(text).font(Look.font(12, .regular)).fixedSize(horizontal: false, vertical: true)
    }
}

private struct WebPage: NSViewRepresentable {
    let web: WKWebView
    func makeNSView(context: Context) -> WKWebView { web }
    func updateNSView(_ view: WKWebView, context: Context) {}
}
