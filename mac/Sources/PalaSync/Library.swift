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

    static let iso: DateFormatter = {
        let f = DateFormatter()
        f.locale = Locale(identifier: "en_US_POSIX")
        f.calendar = Calendar(identifier: .gregorian)
        f.dateFormat = "yyyy-MM-dd"
        return f
    }()

    static let german: DateFormatter = {
        let f = DateFormatter()
        f.locale = Locale(identifier: "de_DE")
        f.dateFormat = "d. MMMM yyyy"
        return f
    }()
}

/// What is known about a book besides its file.
struct BookInfo: Equatable {
    struct Values: Equatable {
        var title: String?
        var author: String?
        var pages: Int?
        var article: Bool?

        init() {}

        init(_ d: [String: Any]) {
            title = d["title"] as? String
            author = d["author"] as? String
            pages = d["pages"] as? Int
            article = d["article"] as? Bool
        }

        var saved: [String: Any] {
            var d: [String: Any] = [:]
            d["title"] = title
            d["author"] = author
            d["pages"] = pages
            d["article"] = article
            return d
        }
    }

    /// From an EPUB, an imported list or the search for covers
    var auto = Values()
    /// Entered by the user. Wins, and nothing automatic touches it.
    var own = Values()
    var isbn: String?
    /// Key of the book this one was merged into
    var into: String?

    init() {}

    init(_ d: [String: Any]) {
        auto = Values(d)
        own = Values(d["own"] as? [String: Any] ?? [:])
        isbn = d["isbn"] as? String
        into = d["into"] as? String
    }
}

/// A book for which a cover or the author is missing.
struct WantedBook: Equatable {
    let key, title: String
    var author: String?
    var isbn: String?
}

/// The books that were read and the covers. Both are in the sync folder
/// (.pala_history.json and .pala_covers), where the sync adds to them as well.
final class Library: ObservableObject {
    @Published private(set) var read: [ReadBook] = []
    @Published private(set) var info: [String: BookInfo] = [:]
    @Published private(set) var covers: [String: NSImage] = [:]
    /// Books for which the user wants the drawn cover
    @Published private(set) var drawn: Set<String> = []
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
    private var wanted: [WantedBook] = []
    private var searching = false

    private var historyFile: URL? { folder?.appendingPathComponent(".pala_history.json") }
    private var coverFolder: URL? { folder?.appendingPathComponent(".pala_covers") }

    init() {
        UserDefaults.standard.register(defaults: ["searchCovers": true])
        searchCovers = UserDefaults.standard.bool(forKey: "searchCovers")
    }

    func reload() {
        let history = loadHistory() ?? [:]
        let list = (history["books"] as? [[String: Any]] ?? []).compactMap { e -> ReadBook? in
            guard let name = e["name"] as? String, e["hidden"] as? Bool != true else { return nil }
            return ReadBook(name: name, finished: e["finished"] as? String,
                            article: e["article"] as? Bool ?? false, bytes: e["bytes"] as? Int)
        }
        if list != read { read = list }
        let details = (history["info"] as? [String: [String: Any]] ?? [:]).mapValues(BookInfo.init)
        if details != info { info = details }
        loadCovers()
    }

    // MARK: Reading list

    /// Empty if there's no list yet, nil if the file can't be read.
    private func loadHistory() -> [String: Any]? {
        guard let file = historyFile, FileManager.default.fileExists(atPath: file.path) else { return [:] }
        guard let data = try? Data(contentsOf: file) else { return nil }
        return try? JSONSerialization.jsonObject(with: data) as? [String: Any]
    }

    /// Changes the file as it is now: entries by key, details by key. Everything else
    /// in it stays.
    @discardableResult
    private func change(_ edit: (inout [[String: Any]], inout [String: [String: Any]]) -> Void) -> Bool {
        guard let file = historyFile, var history = loadHistory() else {
            errorMessage = "Die Leseliste konnte nicht gelesen werden und bleibt unverändert."
            return false
        }
        var entries = history["books"] as? [[String: Any]] ?? []
        var details = history["info"] as? [String: [String: Any]] ?? [:]
        edit(&entries, &details)
        history["books"] = entries
        history["info"] = details.filter { !$0.value.isEmpty }
        do {
            try JSONSerialization.data(withJSONObject: history, options: [.prettyPrinted, .withoutEscapingSlashes])
                .write(to: file, options: .atomic)
        } catch {
            errorMessage = "Speichern fehlgeschlagen: \(error.localizedDescription)"
            return false
        }
        reload()
        return true
    }

    /// What the user can change. nil in `own` means: as it is known automatically.
    struct Edit {
        var own = BookInfo.Values()
        var read = false
        /// nil if unknown
        var finished: Date?
    }

    /// `keys`: the book and its copies. All get the same date, so that the earlier one of
    /// another copy doesn't come back.
    @discardableResult
    func save(_ edit: Edit, keys: [String], name: String, article: Bool, bytes: Int?) -> Bool {
        guard let key = keys.first else { return false }
        return change { entries, details in
            let own = edit.own.saved
            details[key, default: [:]]["own"] = own.isEmpty ? nil : own
            let date: Any = edit.finished.map { ReadBook.iso.string(from: $0) as Any } ?? NSNull()
            var known = false
            for i in entries.indices where keys.contains(bookKey(entries[i]["name"] as? String ?? "")) {
                known = true
                // Hidden instead of deleted, or the sync would add it again
                entries[i]["hidden"] = edit.read ? nil : true
                if edit.read { entries[i]["finished"] = date }
            }
            if edit.read && !known {
                entries.append(["name": name, "finished": date, "article": article, "bytes": bytes.map { $0 as Any } ?? NSNull()])
            }
        }
    }

    /// A name for a book without a file. Its key is never empty.
    static func name(for title: String) -> String {
        let name = title.replacingOccurrences(of: "/", with: " ")
        return bookKey(name).isEmpty ? "buch" + title.utf8.prefix(40).map { String(format: "%02x", $0) }.joined() : name
    }

    /// Both are shown as one book from now on. The files with the quotes stay as they are.
    func merge(_ key: String, into target: String) {
        guard key != target else { return }
        change { _, details in
            details[key, default: [:]]["into"] = target
            details[target]?["into"] = nil
        }
    }

    func separate(_ key: String) {
        change { _, details in details[key]?["into"] = nil }
    }

    /// The book that is shown for this one.
    static func root(_ key: String, _ info: [String: BookInfo]) -> String {
        var k = key
        for _ in 0..<20 {
            guard let next = info[k]?.into, next != key else { break }
            k = next
        }
        return k
    }

    /// Adds the books that were read. What is known already is only completed.
    /// Returns the number of new ones, nil if nothing could be saved.
    func importBooks(_ books: [GoodreadsBook]) -> Int? {
        var added = 0
        let saved = change { entries, details in added = Self.add(books, &entries, &details) }
        return saved ? added : nil
    }

    /// How many of them would be new.
    func countNew(_ books: [GoodreadsBook]) -> Int {
        let history = loadHistory() ?? [:]
        var entries = history["books"] as? [[String: Any]] ?? []
        var details = history["info"] as? [String: [String: Any]] ?? [:]
        return Self.add(books, &entries, &details)
    }

    private static func add(_ books: [GoodreadsBook], _ entries: inout [[String: Any]], _ details: inout [String: [String: Any]]) -> Int {
        var added = 0
        var index: [String: Int] = [:]
        for (i, e) in entries.enumerated() { index[bookKey(e["name"] as? String ?? "")] = i }
        for book in books {
            let name = place(book, details), key = bookKey(name)
            var d = details[key] ?? [:]
            if let i = index[key] {
                if entries[i]["finished"] as? String == nil, let date = book.finished { entries[i]["finished"] = date }
            } else {
                index[key] = entries.count
                entries.append(["name": name, "finished": book.finished.map { $0 as Any } ?? NSNull(), "article": false, "bytes": NSNull()])
                added += 1
            }
            if d["title"] == nil { d["title"] = book.title }
            if d["author"] == nil, !book.author.isEmpty { d["author"] = book.author }
            if d["pages"] == nil, let pages = book.pages { d["pages"] = pages }
            if d["isbn"] == nil, let isbn = book.isbn { d["isbn"] = isbn }
            details[key] = d
        }
        return added
    }

    /// Its name in the list. Same title but another author: another book.
    private static func place(_ book: GoodreadsBook, _ details: [String: [String: Any]]) -> String {
        let name = Library.name(for: book.title)
        let author = details[bookKey(name)]?["author"] as? String ?? ""
        return author.isEmpty || CoverSearch.sameAuthor(author, [book.author]) ? name : Library.name(for: book.title + " " + book.author)
    }

    // MARK: Covers

    private func loadCovers() {
        guard let coverFolder else { return }
        let files = (try? FileManager.default.contentsOfDirectory(
            at: coverFolder, includingPropertiesForKeys: [.contentModificationDateKey])) ?? []
        var found = Set<String>(), new: [(String, URL)] = []
        let refused = Set(files.filter { $0.pathExtension == "none" }.map { $0.deletingPathExtension().lastPathComponent })
        if refused != drawn { drawn = refused }
        for file in files where ["jpg", "png"].contains(file.pathExtension) {
            let key = file.deletingPathExtension().lastPathComponent
            let changed = (try? file.resourceValues(forKeys: [.contentModificationDateKey]).contentModificationDate) ?? .distantPast
            found.insert(key)
            guard loadedCovers[key] != changed else { continue }
            loadedCovers[key] = changed
            new.append((key, file))
        }
        for key in Array(covers.keys) where !found.contains(key) {
            covers[key] = nil
            loadedCovers[key] = nil
        }
        if new.count < 20 {
            for (key, file) in new { covers[key] = Self.small(file) }
        } else {
            DispatchQueue.global(qos: .userInitiated).async { [weak self] in
                let images = new.compactMap { key, file in Self.small(file).map { (key, $0) } }
                DispatchQueue.main.async {
                    guard let self, self.coverFolder == coverFolder else { return }
                    self.covers.merge(images) { _, newer in newer }
                }
            }
        }
    }

    private static func small(_ file: URL) -> NSImage? {
        guard let source = CGImageSourceCreateWithURL(file as CFURL, nil),
              let image = CGImageSourceCreateThumbnailAtIndex(source, 0, [
                kCGImageSourceCreateThumbnailFromImageAlways: true,
                kCGImageSourceCreateThumbnailWithTransform: true,
                kCGImageSourceThumbnailMaxPixelSize: 260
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

    /// The cover of a book or of one of its copies, nil for the drawn one.
    func cover(_ item: LibraryItem) -> NSImage? {
        if item.article || drawn.contains(item.id) { return nil }
        return item.keys.lazy.compactMap { self.covers[$0] }.first
    }

    func setCover(_ data: Data, for key: String) {
        do {
            guard let image = NSBitmapImageRep(data: data),
                  let jpeg = image.representation(using: .jpeg, properties: [.compressionFactor: 0.9])
            else { throw CocoaError(.fileReadCorruptFile) }
            try store(jpeg, for: key)
        } catch {
            errorMessage = "Das Bild konnte nicht übernommen werden."
        }
    }

    /// The drawn cover again. An empty file keeps the search from bringing the picture back.
    func removeCover(_ key: String) {
        deleteCoverFiles(key)
        if let coverFolder {
            try? FileManager.default.createDirectory(at: coverFolder, withIntermediateDirectories: true)
            try? Data().write(to: coverFolder.appendingPathComponent("\(key).none"))
        }
        loadCovers()
    }

    /// Looks for what these books lack: cover or author. Articles don't belong here.
    func want(_ books: [WantedBook]) {
        wanted = books
        findCovers()
    }

    private func findCovers() {
        guard searchCovers, !searching, let folder else { return }
        searching = true
        Task { @MainActor [weak self] in
            while let self, self.searchCovers, self.folder == folder, let book = self.nextWanted() {
                self.wanted.removeAll { $0.key == book.key }
                do {
                    let found = try await CoverSearch.find(book)
                    self.searched(book.key)
                    if self.folder == folder {
                        if let cover = found?.cover, self.covers[book.key] == nil, !self.drawn.contains(book.key) {
                            try self.store(cover, for: book.key)
                        }
                        if let author = found?.author, self.info[book.key]?.auto.author == nil {
                            self.change { _, details in
                                if details[book.key]?["author"] == nil { details[book.key, default: [:]]["author"] = author }
                            }
                        }
                    }
                } catch {
                    // No internet or the like: again when the app is opened the next time
                }
                try? await Task.sleep(nanoseconds: 3_500_000_000)   // Apple allows about 20 searches a minute
            }
            self?.searching = false
        }
    }

    private func nextWanted() -> WantedBook? {
        let tried = UserDefaults.standard.dictionary(forKey: "coversSearched") as? [String: Date] ?? [:]
        return wanted.first { book in
            !book.key.isEmpty
                && (tried[book.key].map { Date().timeIntervalSince($0) > 30 * 86400 } ?? true)
                && ((covers[book.key] == nil && !drawn.contains(book.key)) || (book.author ?? "").isEmpty)
        }
    }

    /// Not again for a month, whatever was found.
    private func searched(_ key: String) {
        var tried = UserDefaults.standard.dictionary(forKey: "coversSearched") as? [String: Date] ?? [:]
        tried[key] = Date()
        UserDefaults.standard.set(tried, forKey: "coversSearched")
    }
}

/// Looks for the cover and the author of a book: in the German Apple Books store, then
/// at Open Library. Only title, author and ISBN are sent. A wrong cover is worse than
/// none, so the title has to be the same.
enum CoverSearch {
    struct Found { var cover: Data?; var author: String? }

    /// One edition to choose from
    struct Edition: Identifiable {
        let title, author, small, large: String
        var id: String { large }
    }

    static func find(_ book: WantedBook) async throws -> Found? {
        var result = Found()
        if let isbn = book.isbn, !isbn.isEmpty {
            result.cover = try? await picture("https://covers.openlibrary.org/b/isbn/\(isbn)-L.jpg?default=false")
            if result.cover != nil && book.author != nil { return result }
        }
        for source in [apple, openLibrary] {
            for e in try await source(book.title) where matches(book.title, e.title, [e.author]) {
                if let author = book.author, !author.isEmpty, !sameAuthor(author, [e.author]) { continue }
                if result.author == nil, !e.author.isEmpty { result.author = e.author }
                if result.cover == nil { result.cover = try? await picture(e.large) }
                if result.cover != nil { return result }
            }
        }
        return result.author == nil && result.cover == nil ? nil : result
    }

    /// Everything that is found, for choosing by hand.
    static func editions(_ text: String) async -> [Edition] {
        async let a = try? apple(text)
        async let o = try? openLibrary(text)
        let all = (await a ?? []).prefix(8) + (await o ?? []).prefix(8)
        var seen = Set<String>()
        return all.filter { seen.insert($0.large).inserted }
    }

    private static func apple(_ text: String) async throws -> [Edition] {
        var url = URLComponents(string: "https://itunes.apple.com/search")!
        url.queryItems = [.init(name: "term", value: text), .init(name: "media", value: "ebook"),
                          .init(name: "country", value: "de"), .init(name: "limit", value: "15")]
        let books = try await json(url.url!)["results"] as? [[String: Any]] ?? []
        return books.compactMap { b in
            guard let title = b["trackName"] as? String, let art = b["artworkUrl100"] as? String else { return nil }
            return Edition(title: title, author: b["artistName"] as? String ?? "",
                           small: art.replacingOccurrences(of: "100x100", with: "200x200"),
                           large: art.replacingOccurrences(of: "100x100", with: "600x600"))
        }
    }

    private static func openLibrary(_ text: String) async throws -> [Edition] {
        var url = URLComponents(string: "https://openlibrary.org/search.json")!
        url.queryItems = [.init(name: "q", value: text), .init(name: "limit", value: "15"),
                          .init(name: "fields", value: "title,author_name,cover_i")]
        let books = try await json(url.url!)["docs"] as? [[String: Any]] ?? []
        return books.compactMap { b in
            guard let title = b["title"] as? String, let id = b["cover_i"] as? Int else { return nil }
            return Edition(title: title, author: (b["author_name"] as? [String])?.first ?? "",
                           small: "https://covers.openlibrary.org/b/id/\(id)-M.jpg",
                           large: "https://covers.openlibrary.org/b/id/\(id)-L.jpg")
        }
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

    /// By the last name: "J. R. R. Tolkien" and "John Ronald Reuel Tolkien"
    static func sameAuthor(_ a: String, _ others: [String]) -> Bool {
        guard let last = a.split(separator: " ").last.map({ plain(String($0)) }), !last.isEmpty else { return true }
        return others.contains { plain($0).contains(last) }
    }

    static func plain(_ s: String) -> String {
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
    static func picture(_ url: String) async throws -> Data? {
        guard let url = URL(string: url), url.scheme == "https" else { return nil }
        let data = try await get(url)
        guard let image = NSImage(data: data), image.size.width > 60 else { return nil }
        return data
    }
}
