import AppKit
import Foundation

/// The same for a book as .epub, .txt and as the title of a note (book_key in sync_books.py).
func bookKey(_ name: String) -> String {
    var n = (name as NSString).lastPathComponent
    for ext in [".txt", ".epub", ".md"] where n.lowercased().hasSuffix(ext) {
        n = String(n.dropLast(ext.count))
        break
    }
    return String(decoding: n.utf8.filter { (48...57).contains($0) || (65...90).contains($0) || (97...122).contains($0) },
                  as: UTF8.self).lowercased()
}

/// A book that was read to the end.
struct ReadBook: Equatable {
    var name: String
    /// yyyy-MM-dd, nil if it was finished before the sync kept a list.
    var finished: String?
    var article = false
    var bytes: Int?

    var key: String { bookKey(name) }
    var title: String { SyncModel.prettyName(name) }
    var year: Int? { finished.flatMap { Int($0.prefix(4)) } }
    var month: Int? { finished.flatMap { Int($0.dropFirst(5).prefix(2)) } }
    /// Standard pages of 1800 characters.
    var pages: Int { (bytes ?? 0) / 1800 }

    var date: Date? { finished.flatMap { Self.iso.date(from: $0) } }
    var dateText: String? { date.map { Self.german.string(from: $0) } }

    static let iso: DateFormatter = {
        let f = DateFormatter()
        f.locale = Locale(identifier: "en_US_POSIX")
        f.calendar = Calendar(identifier: .gregorian)
        f.dateFormat = "yyyy-MM-dd"
        return f
    }()

    private static let german: DateFormatter = {
        let f = DateFormatter()
        f.locale = Locale(identifier: "de_DE")
        f.dateFormat = "d. MMMM yyyy"
        return f
    }()
}

/// The books that were read and the covers. Both are in the sync folder
/// (.pala_history.json and .pala_covers), where the sync adds to them as well.
final class Library: ObservableObject {
    @Published private(set) var read: [ReadBook] = []
    @Published private(set) var covers: [String: NSImage] = [:]
    @Published var errorMessage: String?
    @Published var searchCovers: Bool {
        didSet {
            UserDefaults.standard.set(searchCovers, forKey: "searchCovers")
            if searchCovers { findCovers() }
        }
    }

    var folder: URL? {
        didSet { if folder != oldValue { covers = [:]; loadedCovers = [:]; reload() } }
    }

    private var loadedCovers: [String: Date] = [:]
    /// key: title of the books that should have a cover
    private var wanted: [String: String] = [:]
    private var searching = false

    private var historyFile: URL? { folder?.appendingPathComponent(".pala_history.json") }
    private var coverFolder: URL? { folder?.appendingPathComponent(".pala_covers") }

    init() {
        UserDefaults.standard.register(defaults: ["searchCovers": true])
        searchCovers = UserDefaults.standard.bool(forKey: "searchCovers")
    }

    func reload() {
        let entries = (loadHistory()?["books"] as? [[String: Any]]) ?? []
        let list = entries.compactMap { e -> ReadBook? in
            guard let name = e["name"] as? String, e["hidden"] as? Bool != true else { return nil }
            return ReadBook(name: name, finished: e["finished"] as? String,
                            article: e["article"] as? Bool ?? false, bytes: e["bytes"] as? Int)
        }.sorted { ($0.finished ?? "", $1.title) > ($1.finished ?? "", $0.title) }
        if list != read { read = list }
        loadCovers()
    }

    // MARK: Reading list

    /// Empty if there's no list yet, nil if the file can't be read.
    private func loadHistory() -> [String: Any]? {
        guard let file = historyFile, FileManager.default.fileExists(atPath: file.path) else { return [:] }
        guard let data = try? Data(contentsOf: file) else { return nil }
        return try? JSONSerialization.jsonObject(with: data) as? [String: Any]
    }

    /// Changes one entry in the file as it is now, everything else in it stays.
    private func change(_ name: String, _ edit: (inout [String: Any]) -> Void) {
        guard let file = historyFile, var history = loadHistory() else {
            errorMessage = "Die Leseliste konnte nicht gelesen werden und bleibt unverändert."
            return
        }
        var entries = history["books"] as? [[String: Any]] ?? []
        if let i = entries.firstIndex(where: { bookKey($0["name"] as? String ?? "") == bookKey(name) }) {
            edit(&entries[i])
        } else {
            var entry: [String: Any] = ["name": name]
            edit(&entry)
            entries.append(entry)
        }
        history["books"] = entries
        do {
            try JSONSerialization.data(withJSONObject: history, options: [.prettyPrinted, .withoutEscapingSlashes])
                .write(to: file, options: .atomic)
        } catch {
            errorMessage = "Speichern fehlgeschlagen: \(error.localizedDescription)"
        }
        reload()
    }

    /// `book` tells size and kind if the book isn't on the list yet.
    func setFinished(_ name: String, _ date: Date?, like book: ShelfBook? = nil) {
        change(name) { entry in
            entry["finished"] = date.map { ReadBook.iso.string(from: $0) as Any } ?? NSNull()
            entry["hidden"] = nil
            if let book, entry["article"] == nil {
                entry["article"] = book.article
                entry["bytes"] = book.bytes
            }
        }
    }

    /// Takes the book off the list. The entry stays, or the sync would add it again.
    func remove(_ name: String) {
        change(name) { $0["hidden"] = true }
    }

    // MARK: Covers

    private func loadCovers() {
        guard let coverFolder else { return }
        let files = (try? FileManager.default.contentsOfDirectory(
            at: coverFolder, includingPropertiesForKeys: [.contentModificationDateKey])) ?? []
        var found = Set<String>()
        for file in files where ["jpg", "png"].contains(file.pathExtension) {
            let key = file.deletingPathExtension().lastPathComponent
            let changed = (try? file.resourceValues(forKeys: [.contentModificationDateKey]).contentModificationDate) ?? .distantPast
            found.insert(key)
            guard loadedCovers[key] != changed, let image = Self.small(file) else { continue }
            loadedCovers[key] = changed
            covers[key] = image
        }
        for key in covers.keys where !found.contains(key) {
            covers[key] = nil
            loadedCovers[key] = nil
        }
    }

    private static func small(_ file: URL) -> NSImage? {
        guard let source = CGImageSourceCreateWithURL(file as CFURL, nil),
              let image = CGImageSourceCreateThumbnailAtIndex(source, 0, [
                kCGImageSourceCreateThumbnailFromImageAlways: true,
                kCGImageSourceCreateThumbnailWithTransform: true,
                kCGImageSourceThumbnailMaxPixelSize: 480
              ] as CFDictionary) else { return nil }
        return NSImage(cgImage: image, size: .zero)
    }

    private func store(_ data: Data, for key: String) throws {
        guard let coverFolder, NSImage(data: data) != nil else { throw CocoaError(.fileReadCorruptFile) }
        try FileManager.default.createDirectory(at: coverFolder, withIntermediateDirectories: true)
        deleteCoverFiles(key)
        try data.write(to: coverFolder.appendingPathComponent("\(key).jpg"), options: .atomic)
        loadedCovers[key] = nil
        loadCovers()
    }

    private func deleteCoverFiles(_ key: String) {
        for ext in ["jpg", "png", "none"] {
            if let file = coverFolder?.appendingPathComponent("\(key).\(ext)") { try? FileManager.default.removeItem(at: file) }
        }
    }

    func chooseCover(_ name: String) {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [.image]
        panel.prompt = "Als Titelbild"
        guard panel.runModal() == .OK, let url = panel.url else { return }
        do {
            guard let image = NSImage(contentsOf: url), let tiff = image.tiffRepresentation,
                  let jpeg = NSBitmapImageRep(data: tiff)?.representation(using: .jpeg, properties: [.compressionFactor: 0.9])
            else { throw CocoaError(.fileReadCorruptFile) }
            try store(jpeg, for: bookKey(name))
        } catch {
            errorMessage = "Das Bild konnte nicht übernommen werden."
        }
    }

    /// The drawn cover again. An empty file keeps the search from bringing the picture back.
    func removeCover(_ name: String) {
        let key = bookKey(name)
        deleteCoverFiles(key)
        if let coverFolder { try? Data().write(to: coverFolder.appendingPathComponent("\(key).none")) }
        loadCovers()
    }

    /// Looks for covers of these books that have none. Articles don't belong here.
    func wantCovers(_ names: [String]) {
        for name in names { wanted[bookKey(name)] = SyncModel.prettyName(name) }
        findCovers()
    }

    private func findCovers() {
        guard searchCovers, !searching, let folder, let coverFolder else { return }
        searching = true
        Task { @MainActor [weak self] in
            while let self, self.searchCovers, self.folder == folder, let (key, title) = self.nextWanted(coverFolder) {
                self.wanted[key] = nil
                do {
                    if let data = try await CoverSearch.find(title) {
                        if self.folder == folder { try self.store(data, for: key) }
                    } else {
                        self.searched(key)
                    }
                } catch {
                    // No internet or the like: again when the app is opened the next time
                }
                try? await Task.sleep(nanoseconds: 3_500_000_000)   // Apple allows about 20 searches a minute
            }
            self?.searching = false
        }
    }

    private func nextWanted(_ coverFolder: URL) -> (String, String)? {
        let tried = UserDefaults.standard.dictionary(forKey: "coversSearched") as? [String: Date] ?? [:]
        return wanted.first { key, _ in
            !key.isEmpty && covers[key] == nil
                && (tried[key].map { Date().timeIntervalSince($0) > 30 * 86400 } ?? true)
                && !FileManager.default.fileExists(atPath: coverFolder.appendingPathComponent("\(key).none").path)
        }.map { ($0.key, $0.value) }
    }

    /// Nothing found: not again for a month.
    private func searched(_ key: String) {
        var tried = UserDefaults.standard.dictionary(forKey: "coversSearched") as? [String: Date] ?? [:]
        tried[key] = Date()
        UserDefaults.standard.set(tried, forKey: "coversSearched")
    }
}

/// Looks for the cover of a book by its title: in the German Apple Books store, then
/// at Open Library. Only the title is sent. A wrong cover is worse than none, so the
/// title has to be the same.
enum CoverSearch {
    static func find(_ title: String) async throws -> Data? {
        var url = URLComponents(string: "https://itunes.apple.com/search")!
        url.queryItems = [.init(name: "term", value: title), .init(name: "media", value: "ebook"),
                          .init(name: "country", value: "de"), .init(name: "limit", value: "15")]
        let apple = try await json(url.url!)["results"] as? [[String: Any]] ?? []
        for book in apple where matches(title, book["trackName"] as? String, [book["artistName"] as? String ?? ""]) {
            if let small = book["artworkUrl100"] as? String,
               let data = try await picture(small.replacingOccurrences(of: "100x100", with: "600x600")) { return data }
        }
        url = URLComponents(string: "https://openlibrary.org/search.json")!
        url.queryItems = [.init(name: "q", value: title), .init(name: "limit", value: "15"),
                          .init(name: "fields", value: "title,author_name,cover_i")]
        let open = try await json(url.url!)["docs"] as? [[String: Any]] ?? []
        for book in open where matches(title, book["title"] as? String, book["author_name"] as? [String] ?? []) {
            if let id = book["cover_i"] as? Int,
               let data = try await picture("https://covers.openlibrary.org/b/id/\(id)-L.jpg") { return data }
        }
        return nil
    }

    /// The file name may have the author before or after the title, or lack the subtitle.
    static func matches(_ wanted: String, _ found: String?, _ authors: [String]) -> Bool {
        guard let found else { return false }
        let main = found.components(separatedBy: CharacterSet(charactersIn: ":(")).first ?? found
        let titles = Set([plain(found), plain(main), plain(main.components(separatedBy: " - ").first ?? main)]).filter { !$0.isEmpty }
        let query = plain(wanted)
        if titles.contains(query) { return true }
        return titles.contains { t in authors.map(plain).contains { !$0.isEmpty && (query == $0 + t || query == t + $0) } }
    }

    private static func plain(_ s: String) -> String {
        s.replacingOccurrences(of: "ß", with: "ss")
            .folding(options: [.diacriticInsensitive, .caseInsensitive, .widthInsensitive], locale: Locale(identifier: "de_DE"))
            .filter { $0.isLetter || $0.isNumber }
    }

    private static func get(_ url: URL) async throws -> Data {
        let (data, response) = try await URLSession.shared.data(from: url)
        guard (response as? HTTPURLResponse)?.statusCode == 200 else { throw URLError(.badServerResponse) }
        return data
    }

    private static func json(_ url: URL) async throws -> [String: Any] {
        try JSONSerialization.jsonObject(with: try await get(url)) as? [String: Any] ?? [:]
    }

    /// nil for the tiny placeholder that stands for a missing picture
    private static func picture(_ url: String) async throws -> Data? {
        guard let url = URL(string: url), url.scheme == "https" else { return nil }
        let data = try await get(url)
        guard let image = NSImage(data: data), image.size.width > 60 else { return nil }
        return data
    }
}
