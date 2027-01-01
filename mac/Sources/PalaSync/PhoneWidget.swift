import AppKit
import SwiftUI
import WebKit

/// Writes the planet and the current books into a public folder, from where a script
/// in the iPhone app Scriptable shows them as a widget (mac/planet/pala-widget.js).
final class PhoneWidget: ObservableObject {
    struct Book: Codable, Equatable {
        let title: String
        let percent: Int
    }

    /// One file, so the picture and the books always belong together and one link is enough.
    struct State: Codable {
        var picture: Data   // PNG, as base64
        var books: [Book]
    }

    static let fileName = "leseplanet.json"

    @Published private(set) var folder: URL?
    @Published var link: String { didSet { defaults.set(link, forKey: Keys.link) } }

    private enum Keys {
        static let folder = "phoneFolder"
        static let link = "phoneLink"
        static let written = "phoneWritten"
    }

    private let defaults: UserDefaults

    init(defaults: UserDefaults = .standard) {
        self.defaults = defaults
        folder = defaults.string(forKey: Keys.folder).map { URL(fileURLWithPath: $0) }
        link = defaults.string(forKey: Keys.link) ?? ""
    }

    var file: URL? { folder?.appendingPathComponent(Self.fileName) }

    func use(_ folder: URL?) {
        self.folder = folder
        defaults.set(folder?.path, forKey: Keys.folder)
        defaults.removeObject(forKey: Keys.written)
    }

    /// Writes the file if something changed. Returns what went wrong.
    @MainActor
    func update(planet: String, books: [Book]) async -> String? {
        guard let folder, let file else { return nil }
        // A new version of the app may draw the planet differently
        let version = Bundle.main.infoDictionary?["CFBundleVersion"] as? String ?? ""
        let content = version + "\n" + planet + books.map { "\n\($0.percent) \($0.title)" }.joined()
        if content == defaults.string(forKey: Keys.written), FileManager.default.fileExists(atPath: file.path) { return nil }
        // Not created here: without pCloud running it would end up beside the cloud
        guard FileManager.default.fileExists(atPath: folder.path) else {
            return "iPhone-Widget: Der Ordner \(folder.path) ist nicht da. Läuft pCloud?"
        }
        do {
            let state = State(picture: try await PlanetPicture.png(planet), books: books)
            // Written in place, not atomically: a replaced file could lose its link
            try JSONEncoder().encode(state).write(to: file)
            defaults.set(content, forKey: Keys.written)
            return nil
        } catch {
            return "iPhone-Widget: \(error.localizedDescription)"
        }
    }

    /// The file behind the link. pCloud's public folder also gives links to a whole folder.
    static func url(_ text: String) -> URL? {
        guard let url = URL(string: text.trimmingCharacters(in: .whitespacesAndNewlines)),
              url.scheme == "https", url.host != nil else { return nil }
        return url.pathExtension.isEmpty && url.query == nil ? url.appendingPathComponent(fileName) : url
    }

    /// What the iPhone would get from the link. nil if that is the file as it is now.
    func problem(with link: String) async -> String? {
        guard let url = Self.url(link), let file, var parts = URLComponents(url: url, resolvingAgainstBaseURL: false) else {
            return "Das ist kein Link, der mit https:// beginnt."
        }
        // As in the script: never an old copy from a cache
        parts.queryItems = (parts.queryItems ?? []) + [URLQueryItem(name: "t", value: "\(Int(Date().timeIntervalSince1970))")]
        guard let address = parts.url else { return "Dieser Link lässt sich nicht öffnen." }
        do {
            let (data, _) = try await URLSession.shared.data(for: URLRequest(url: address, cachePolicy: .reloadIgnoringLocalCacheData, timeoutInterval: 20))
            guard (try? JSONDecoder().decode(State.self, from: data)) != nil else {
                return "Hinter dem Link liegt nicht die Datei selbst. Entweder lädt pCloud sie noch hoch, oder es ist ein Link zu einer Download-Seite oder zu einem anderen Ordner."
            }
            return data == (try? Data(contentsOf: file)) ? nil : "Der Link stimmt, zeigt aber noch einen älteren Stand. pCloud braucht dafür ein, zwei Minuten."
        } catch {
            return "pCloud antwortet nicht: \(error.localizedDescription)"
        }
    }

    /// The script for Scriptable with the link in it.
    static func script(link: String) -> String? {
        guard let url = url(link), let file = PlanetView.pageFolder()?.appendingPathComponent("pala-widget.js"),
              let text = try? String(contentsOf: file, encoding: .utf8) else { return nil }
        let safe = url.absoluteString.replacingOccurrences(of: "\\", with: "%5C").replacingOccurrences(of: "\"", with: "%22")
        return text.replacingOccurrences(of: "__LINK__", with: safe)
    }
}

/// Photographs the planet page, without a background and cut to what is there, with the planet in the middle.
@MainActor
final class PlanetPicture: NSObject, WKNavigationDelegate {
    enum Problem: LocalizedError {
        case page, picture
        var errorDescription: String? { self == .page ? "Die Planetenseite fehlt in der App." : "Das Bild des Planeten ist leer." }
    }

    private static let side = 620
    private var loading: CheckedContinuation<Void, Error>?

    static func png(_ planet: String) async throws -> Data { try await PlanetPicture().take(planet) }

    private func take(_ planet: String) async throws -> Data {
        guard let folder = PlanetView.pageFolder() else { throw Problem.page }
        let web = WKWebView(frame: CGRect(x: 0, y: 0, width: Self.side, height: Self.side), configuration: WKWebViewConfiguration())
        web.setValue(false, forKey: "drawsBackground")
        web.navigationDelegate = self
        try await withCheckedThrowingContinuation { (continuation: CheckedContinuation<Void, Error>) in
            loading = continuation
            web.loadFileURL(folder.appendingPathComponent("index.html"), allowingReadAccessTo: folder)
        }
        _ = try await web.callAsyncJavaScript("await picture(JSON.parse(planet)); return true",
                                              arguments: ["planet": planet], in: nil, contentWorld: .page)
        let image = try await web.takeSnapshot(configuration: nil)
        guard let picture = image.cgImage(forProposedRect: nil, context: nil, hints: nil), let png = Self.trimmed(picture) else { throw Problem.picture }
        return png
    }

    private static func trimmed(_ picture: CGImage) -> Data? {
        func context(_ width: Int, _ height: Int) -> CGContext? {
            let context = CGContext(data: nil, width: width, height: height, bitsPerComponent: 8, bytesPerRow: width * 4,
                                    space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)
            context?.interpolationQuality = .high
            return context
        }
        guard let all = context(side, side) else { return nil }
        all.draw(picture, in: CGRect(x: 0, y: 0, width: side, height: side))
        guard let pixels = all.data?.assumingMemoryBound(to: UInt8.self), let image = all.makeImage() else { return nil }
        var left = side, right = -1, top = side, bottom = -1
        for y in 0..<side {
            for x in 0..<side where pixels[(y * side + x) * 4 + 3] > 12 {
                left = min(left, x); right = max(right, x); top = min(top, y); bottom = max(bottom, y)
            }
        }
        // As much on the left as on the right, so a cloud on one side doesn't push the planet to the other
        let half = max(side / 2 - left, right + 1 - side / 2)
        (left, right) = (side / 2 - half, side / 2 + half - 1)
        guard right >= left, let cut = image.cropping(to: CGRect(x: left, y: top, width: right - left + 1, height: bottom - top + 1)) else { return nil }
        return NSBitmapImageRep(cgImage: cut).representation(using: .png, properties: [:])
    }

    func webView(_ web: WKWebView, didFinish navigation: WKNavigation!) { done(.success(())) }
    func webView(_ web: WKWebView, didFail navigation: WKNavigation!, withError error: Error) { done(.failure(error)) }
    func webView(_ web: WKWebView, didFailProvisionalNavigation navigation: WKNavigation!, withError error: Error) { done(.failure(error)) }

    private func done(_ result: Result<Void, Error>) {
        loading?.resume(with: result)
        loading = nil
    }
}

/// Sets up the widget in three steps.
struct PhoneView: View {
    private enum Check: Equatable { case none, running, good, bad(String) }

    @EnvironmentObject var model: SyncModel
    @EnvironmentObject var desk: Desk
    @ObservedObject var phone: PhoneWidget
    @State private var check = Check.none
    @State private var copied = false

    var body: some View {
        SheetFrame(title: "Planet aufs iPhone", hint: "Als Widget, mit der kostenlosen App Scriptable. Nach jedem Sync kommt der neue Stand.", width: 480) {
            step(1, "Public Folder wählen", "Dein Public Folder in pCloud. Die App legt dort „\(PhoneWidget.fileName)“ ab.") {
                Button { choose() } label: { Label(phone.folder?.lastPathComponent ?? "Ordner wählen …", systemImage: "folder") }
                    .buttonStyle(LookButton(main: phone.folder == nil))
                    .help(phone.folder?.path ?? "")
            }
            step(2, "Link einfügen", "In pCloud den direkten Link dieser Datei oder ihres Ordners kopieren.") {
                HStack(spacing: 6) {
                    TextField("https://…", text: $phone.link).modifier(LookField())
                        .onChange(of: phone.link) { _ in check = .none; copied = false }
                    Button("Prüfen") { test() }
                        .disabled(phone.link.isEmpty || check == .running)
                }
                switch check {
                case .none: EmptyView()
                case .running: note("Wird geprüft …", Look.quiet)
                case .good: note("Passt, der Link zeigt den aktuellen Planeten.", Look.leaf)
                case .bad(let text): note(text, Look.red)
                }
            }
            .disabled(phone.folder == nil)
            .opacity(phone.folder == nil ? 0.45 : 1)
            step(3, "Skript in Scriptable einfügen", "Auf dem iPhone in Scriptable mit + ein neues Skript anlegen und einfügen. Dann ein Scriptable-Widget auf den Home-Bildschirm legen, lange darauf drücken und das Skript auswählen.") {
                Button(copied ? "Kopiert" : "Skript kopieren") { copy() }
                    .buttonStyle(LookButton(main: phone.folder != nil && !copied))
            }
            .disabled(PhoneWidget.url(phone.link) == nil || phone.folder == nil)
            .opacity(PhoneWidget.url(phone.link) == nil || phone.folder == nil ? 0.45 : 1)
            Text("Wer den Link kennt, sieht den Planeten und die Titel der Bücher, die du gerade liest.")
                .font(Look.font(11, .regular)).foregroundStyle(Look.quiet)
                .fixedSize(horizontal: false, vertical: true)
        } buttons: {
            if phone.folder != nil {
                Button("Ausschalten") { phone.use(nil); check = .none }
                    .padding(.leading, -10)
                    .help("Die App schreibt die Datei dann nicht mehr. Sie bleibt in pCloud liegen.")
            }
            Spacer()
            Button("Fertig") { desk.sheet = nil }
                .buttonStyle(LookButton(main: copied))
                .keyboardShortcut(.cancelAction)
        }
    }

    private func step(_ number: Int, _ title: String, _ text: String, @ViewBuilder content: () -> some View) -> some View {
        HStack(alignment: .top, spacing: 12) {
            Text("\(number)")
                .font(Look.font(12, .semibold)).foregroundStyle(Look.leaf)
                .frame(width: 24, height: 24)
                .background(Circle().fill(Look.mint))
            VStack(alignment: .leading, spacing: 6) {
                Text(title).font(Look.font(12.5, .semibold)).frame(minHeight: 24)
                Text(text).font(Look.font(12, .regular)).fixedSize(horizontal: false, vertical: true).padding(.top, -6)
                content()
            }
            .frame(maxWidth: .infinity, alignment: .leading)
        }
        .buttonStyle(LookButton())
    }

    private func note(_ text: String, _ color: Color) -> some View {
        Text(text).font(Look.font(11, .regular)).foregroundStyle(color).fixedSize(horizontal: false, vertical: true)
    }

    private func choose() {
        let panel = NSOpenPanel()
        panel.message = "Public Folder in pCloud"
        panel.prompt = "Auswählen"
        panel.canChooseDirectories = true
        panel.canChooseFiles = false
        let cloud = FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("pCloud Drive")
        let usual = cloud.appendingPathComponent("Public Folder")
        panel.directoryURL = phone.folder ?? (FileManager.default.fileExists(atPath: usual.path) ? usual : cloud)
        guard panel.runModal() == .OK, let url = panel.url else { return }
        phone.use(url)
        check = .none
        if model.planetJSON == nil {
            check = .bad("Die Datei kommt mit dem nächsten Sync, vorher kennt die App deinen Planeten nicht.")
        }
        model.updatePhone()
    }

    private func test() {
        check = .running
        Task { @MainActor in
            let problem = await phone.problem(with: phone.link)
            check = problem.map { Check.bad($0) } ?? .good
        }
    }

    private func copy() {
        guard let script = PhoneWidget.script(link: phone.link) else {
            check = .bad("Das Skript fehlt in der App.")
            return
        }
        NSPasteboard.general.clearContents()
        copied = NSPasteboard.general.setString(script, forType: .string)
    }
}
