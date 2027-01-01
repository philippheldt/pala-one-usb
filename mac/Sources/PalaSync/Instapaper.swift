import Foundation

/// The unread articles of Instapaper, from the private RSS link of that list,
/// and which of them were fetched already.
final class Instapaper: ObservableObject {
    struct Entry: Equatable, Identifiable {
        let url: URL
        let title: String
        var id: String { Instapaper.key(url) }
    }

    /// Why an article is still missing
    enum Trouble: String, Codable { case locked, none, failed }

    /// In the sync folder, so that all Macs know the same.
    struct State: Codable, Equatable {
        var done: Set<String> = []
        var trouble: [String: Trouble] = [:]
        var tries: [String: Int] = [:]
    }

    static let fileName = ".pala_articles.json"
    /// The Pala lists 80 texts; some room stays for books.
    static let room = 70
    /// So that a long list doesn't hold up the sync; the rest comes with the next ones.
    static let perSync = 15
    static let maxTries = 3

    @Published private(set) var link: String
    @Published var entries: [Entry] = []
    @Published var state = State()
    @Published private(set) var message: String?
    @Published private(set) var busy = false
    /// The line in the main window was put away
    @Published var later = false

    private let defaults: UserDefaults
    private static let linkKey = "instapaperLink"

    init(defaults: UserDefaults = .standard) {
        self.defaults = defaults
        link = defaults.string(forKey: Self.linkKey) ?? ""
    }

    var connected: Bool { !link.isEmpty }
    var open: [Entry] { entries.filter { !state.done.contains($0.id) } }
    /// Those the user has to look at
    var stuck: [Entry] { open.filter { state.trouble[$0.id] != nil } }

    // MARK: - Connecting

    /// Checks the link and keeps it if there is a list behind it. Nothing is fetched yet.
    @MainActor
    func connect(_ text: String, folder: URL?) async {
        guard !busy else { return }
        busy = true
        defer { busy = false }
        guard let url = ArticleBrowser.url(text) else {
            message = "Das ist kein Link."
            return
        }
        do {
            entries = try await Self.download(url)
            state = try Self.load(folder)
            link = url.absoluteString
            defaults.set(link, forKey: Self.linkKey)
            message = nil
        } catch {
            message = Self.text(error)
        }
    }

    func disconnect() {
        link = ""
        entries = []
        message = nil
        defaults.removeObject(forKey: Self.linkKey)
    }

    /// Only what is saved from now on comes to the Pala.
    func skipAll(folder: URL?) {
        change(folder) { state in self.entries.forEach { Self.finish($0.id, &state) } }
    }

    func markDone(_ url: URL, folder: URL?) {
        change(folder) { Self.finish(Self.key(url), &$0) }
    }

    // MARK: - Fetching

    /// Fetches what is new into the sync folder. `again`: also what didn't work several times.
    /// Returns lines for the log; the private link is never in them.
    @MainActor
    func fetch(into folder: URL, again: Bool = false, progress: (Int, Int) -> Void = { _, _ in }) async -> [String] {
        guard !busy, let url = URL(string: link), connected else { return [] }
        busy = true
        defer { busy = false }
        message = nil
        later = false
        do {
            state = try Self.load(folder)
            entries = try await Self.download(url)
        } catch {
            message = Self.text(error)
            return ["Instapaper: " + Self.text(error)]
        }
        let wanted = open.filter { again || state.tries[$0.id, default: 0] < Self.maxTries }
        guard !wanted.isEmpty else { return ["Instapaper: nichts Neues"] }
        var texts = Self.texts(in: folder)
        var log: [String] = []
        let now = Array(wanted.prefix(Self.perSync))
        for (number, entry) in now.enumerated() {
            guard texts < Self.room else {
                message = "Im Sync-Ordner liegen schon \(texts) Texte, mehr als 80 zeigt der Pala nicht an. Die übrigen Artikel kommen, sobald Platz ist."
                log.append("Instapaper: " + (message ?? ""))
                break
            }
            progress(number + 1, now.count)
            var trouble: Trouble?
            do {
                // A new one each time, so that never the page before is read
                let article = try await ArticleBrowser(quiet: true).fetch(entry.url)
                switch article?.state {
                case .ok?:
                    if try article?.save(to: folder) == .new { texts += 1 }
                case .locked?: trouble = .locked
                case Article.State.none?: trouble = Trouble.none
                case nil: trouble = .failed
                }
            } catch { trouble = .failed }
            log.append("Artikel „\(entry.title)“: " + (trouble.map(Self.text) ?? "geholt"))
            change(folder) { state in
                if let trouble {
                    state.trouble[entry.id] = trouble
                    state.tries[entry.id, default: 0] += 1
                } else { Self.finish(entry.id, &state) }
            }
        }
        return log
    }

    static func text(_ trouble: Trouble) -> String {
        switch trouble {
        case .locked: return "Nur der Anfang ist lesbar, die Anmeldung fehlt"
        case .none: return "Kein Artikel zu erkennen"
        case .failed: return "Die Seite lädt nicht"
        }
    }

    // MARK: - State

    private static func finish(_ id: String, _ state: inout State) {
        state.done.insert(id)
        state.trouble[id] = nil
        state.tries[id] = nil
    }

    /// Reads it again before each change: another Mac may have written it.
    private func change(_ folder: URL?, _ edit: (inout State) -> Void) {
        guard let folder else { return }
        do {
            var now = try Self.load(folder)
            edit(&now)
            state = now
            try JSONEncoder().encode(now).write(to: folder.appendingPathComponent(Self.fileName), options: .atomic)
        } catch {
            message = "Der Stand der Artikel lässt sich nicht speichern: \(error.localizedDescription)"
        }
    }

    /// A file that can't be read is an error, or everything would be fetched once more.
    static func load(_ folder: URL?) throws -> State {
        guard let folder else { throw Problem.folder }
        let file = folder.appendingPathComponent(fileName)
        guard FileManager.default.fileExists(atPath: folder.path) else { throw Problem.folder }
        guard FileManager.default.fileExists(atPath: file.path) else { return State() }
        return try JSONDecoder().decode(State.self, from: Data(contentsOf: file))
    }

    private static func texts(in folder: URL) -> Int {
        Article.files(in: folder).filter { !Article.wasRead($0, in: folder) }.count
    }

    // MARK: - The list

    enum Problem: LocalizedError {
        case folder, noList, answer(Int)
        var errorDescription: String? {
            switch self {
            case .folder: return "Der Sync-Ordner ist nicht da. Läuft pCloud?"
            case .noList: return "Hinter dem Link liegt keine RSS-Liste."
            case .answer(let code): return "Instapaper antwortet mit Fehler \(code)."
            }
        }
    }

    private static func text(_ error: Error) -> String {
        error is URLError ? "Die Liste lädt nicht: \(error.localizedDescription)" : error.localizedDescription
    }

    private static func download(_ url: URL) async throws -> [Entry] {
        let request = URLRequest(url: url, cachePolicy: .reloadIgnoringLocalCacheData, timeoutInterval: 20)
        let (data, answer) = try await URLSession.shared.data(for: request)
        if let code = (answer as? HTTPURLResponse)?.statusCode, code != 200 { throw Problem.answer(code) }
        guard let entries = parse(data) else { throw Problem.noList }
        return entries
    }

    /// nil if it is no RSS
    static func parse(_ data: Data) -> [Entry]? {
        let reader = Reader()
        let parser = XMLParser(data: data)
        parser.delegate = reader
        guard parser.parse(), reader.isFeed else { return nil }
        var seen = Set<String>()
        return reader.entries.filter { seen.insert($0.id).inserted }
    }

    /// The same for an address with and without www, a section mark or the marks of newsletters.
    static func key(_ url: URL) -> String {
        guard var parts = URLComponents(url: url, resolvingAgainstBaseURL: false) else { return url.absoluteString }
        parts.scheme = nil
        parts.fragment = nil
        var host = (parts.host ?? "").lowercased()
        if host.hasPrefix("www.") { host = String(host.dropFirst(4)) }
        let items = (parts.queryItems ?? []).filter { !$0.name.lowercased().hasPrefix("utm_") }
        let query = items.isEmpty ? "" : "?" + items.map { "\($0.name)=\($0.value ?? "")" }.joined(separator: "&")
        var path = parts.path
        for end in ["/komplettansicht", "/"] where path.hasSuffix(end) { path = String(path.dropLast(end.count)) }
        return host + path + query
    }

    private final class Reader: NSObject, XMLParserDelegate {
        var entries: [Entry] = []
        var isFeed = false
        private var inItem = false
        private var text = "", title = "", link = ""

        func parser(_ parser: XMLParser, didStartElement name: String, namespaceURI: String?, qualifiedName: String?,
                    attributes: [String: String] = [:]) {
            if name == "rss" || name == "rdf:RDF" { isFeed = true }
            if name == "item" { inItem = true; title = ""; link = "" }
            text = ""
        }

        func parser(_ parser: XMLParser, foundCharacters string: String) { text += string }
        func parser(_ parser: XMLParser, foundCDATA block: Data) { text += String(decoding: block, as: UTF8.self) }

        func parser(_ parser: XMLParser, didEndElement name: String, namespaceURI: String?, qualifiedName: String?) {
            let value = text.trimmingCharacters(in: .whitespacesAndNewlines)
            text = ""
            guard inItem else { return }
            switch name {
            case "title": title = value
            case "link": link = value
            case "item":
                inItem = false
                if let url = ArticleBrowser.url(link) { entries.append(Entry(url: url, title: title.isEmpty ? link : title)) }
            default: break
            }
        }
    }
}
