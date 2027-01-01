import SwiftUI

/// A quote of a book. `copies` are the same quote in the notes of another copy of the book.
struct ItemQuote: Identifiable {
    let book: BookNotes
    let quote: Quote
    var copies: [(book: BookNotes, quote: Quote)] = []
    var id: String { "\(book.url.lastPathComponent)#\(quote.index)" }
}

/// A book with everything the app knows about it. Several copies can be merged into one.
struct LibraryItem: Identifiable {
    /// The key of the book the others were merged into
    let id: String
    /// Keys of all copies, this one first
    var keys: [String]
    var notes: [BookNotes] = []
    var reads: [ReadBook] = []
    var shelf: [ShelfBook] = []
    var infos: [String: BookInfo] = [:]

    private var own: BookInfo.Values { infos[id]?.own ?? .init() }

    private func auto<T>(_ value: (BookInfo.Values) -> T?) -> T? {
        for key in keys { if let info = infos[key], let known = value(info.auto) { return known } }
        return nil
    }

    // What follows from files, EPUBs, imports and the search
    var autoTitle: String { keys.lazy.compactMap { knownTitle($0) }.first ?? id }
    var autoAuthor: String { auto(\.author) ?? "" }
    /// Standard pages of 1800 characters if nothing better is known
    var autoPages: Int { auto(\.pages) ?? (bytes ?? 0) / 1800 }
    var autoArticle: Bool { auto(\.article) ?? reads.first?.article ?? shelf.first?.article ?? false }

    // With what the user changed
    var title: String { own.title ?? autoTitle }
    var author: String { own.author ?? autoAuthor }
    var pages: Int { own.pages ?? autoPages }
    var article: Bool { own.article ?? autoArticle }
    var isbn: String? { keys.lazy.compactMap { infos[$0]?.isbn }.first }

    var bytes: Int? { (reads.compactMap(\.bytes) + shelf.compactMap(\.bytes)).max() }
    var isRead: Bool { !reads.isEmpty }
    /// yyyy-MM-dd of the first time
    var finished: String? { reads.compactMap(\.finished).min() }
    var date: Date? { finished.flatMap { ReadBook.iso.date(from: $0) } }
    var year: Int? { finished.flatMap { Int($0.prefix(4)) } }
    var month: Int? { finished.flatMap { Int($0.dropFirst(5).prefix(2)) } }

    /// Name for the reading list
    var name: String { fileName(of: id) ?? title }

    private func fileName(of key: String) -> String? {
        if let read = reads.first(where: { $0.key == key }) { return read.name }
        if let book = shelf.first(where: { bookKey($0.file) == key }) { return book.file }
        return notes.first(where: { $0.key == key }).map { $0.source ?? QuoteStore.fileTitle($0.url) }
    }

    /// The title of one of the copies
    func title(of key: String) -> String { infos[key]?.own.title ?? knownTitle(key) ?? key }

    private func knownTitle(_ key: String) -> String? {
        if let title = infos[key]?.auto.title { return title }
        if let note = notes.first(where: { $0.key == key }) { return note.title }
        return fileName(of: key).map { SyncModel.prettyName($0) }
    }

    var quoteCount: Int { notes.count == 1 ? notes[0].quotes.count : quotes.count }

    /// By page. What is in several copies appears once.
    var quotes: [ItemQuote] {
        var result: [ItemQuote] = []
        for book in notes {
            for quote in book.sortedQuotes {
                let same = result.firstIndex {
                    $0.book.url != book.url && $0.quote.text == quote.text
                        && ($0.quote.note == quote.note || $0.quote.note.isEmpty || quote.note.isEmpty)
                }
                guard let same else {
                    result.append(ItemQuote(book: book, quote: quote))
                    continue
                }
                let old = result[same]
                if old.quote.note.isEmpty && !quote.note.isEmpty {
                    result[same] = ItemQuote(book: book, quote: quote, copies: old.copies + [(book: old.book, quote: old.quote)])
                } else {
                    result[same].copies.append((book: book, quote: quote))
                }
            }
        }
        guard notes.count > 1 else { return result }
        return result.enumerated().sorted { a, b in
            let x = a.element.quote.firstPage ?? Int.max, y = b.element.quote.firstPage ?? Int.max
            return x != y ? x < y : a.offset < b.offset
        }.map(\.element)
    }
}

/// All books: on the Pala, read, or with quotes.
struct Bookcase {
    struct Group: Identifiable {
        let id: String
        let title: String
        var items: [LibraryItem]
    }

    /// Those with the latest date first
    let items: [LibraryItem]
    private let index: [String: Int]

    init(notes: [BookNotes], read: [ReadBook], shelf: [ShelfBook], info: [String: BookInfo]) {
        var found: [String: LibraryItem] = [:]
        var order: [String] = []
        func add(_ key: String, _ change: (inout LibraryItem) -> Void) {
            let root = Library.root(key, info)
            if found[root] == nil {
                order.append(root)
                found[root] = LibraryItem(id: root, keys: [root])
            }
            if !found[root]!.keys.contains(key) { found[root]!.keys.append(key) }
            change(&found[root]!)
        }
        for r in read { add(r.key) { $0.reads.append(r) } }
        for s in shelf { add(bookKey(s.file)) { $0.shelf.append(s) } }
        for n in notes { add(n.key) { $0.notes.append(n) } }
        for (key, value) in info where found[Library.root(key, info)]?.keys.contains(key) == true {
            add(key) { $0.infos[key] = value }
        }
        // The copies in the same order every time
        for root in order { found[root]!.keys = [root] + found[root]!.keys.filter { $0 != root }.sorted() }

        items = order.compactMap { found[$0] }.enumerated().sorted { a, b in
            let x = a.element.finished ?? "", y = b.element.finished ?? ""
            return x != y ? x > y : a.offset < b.offset
        }.map(\.element)
        var index: [String: Int] = [:]
        for (i, item) in items.enumerated() { for key in item.keys { index[key] = i } }
        self.index = index
    }

    /// Also for the key of a copy
    func item(_ key: String?) -> LibraryItem? { key.flatMap { index[$0] }.map { items[$0] } }

    var read: [LibraryItem] { items.filter(\.isRead) }
    var years: [Int] { Set(items.compactMap(\.year)).sorted(by: >) }

    /// Everything with quotes, for the list on the left
    var quoted: [Group] {
        let quoted = items.filter { $0.quoteCount > 0 }
        var groups = [Group(id: "pala", title: "Auf dem Pala", items: quoted.filter { !$0.isRead && !$0.shelf.isEmpty })]
        for year in years {
            groups.append(Group(id: "\(year)", title: "\(year) gelesen", items: quoted.filter { $0.year == year }))
        }
        groups.append(Group(id: "none", title: "Gelesen, ohne Datum", items: quoted.filter { $0.isRead && $0.year == nil }))
        groups.append(Group(id: "other", title: "Weitere", items: quoted.filter { !$0.isRead && $0.shelf.isEmpty }))
        return groups.filter { !$0.items.isEmpty }
    }

    /// By last name, books without an author at the end
    static func byAuthor(_ items: [LibraryItem]) -> [Group] {
        var groups: [String: Group] = [:]
        for item in items {
            let key = CoverSearch.plain(item.author)
            groups[key, default: Group(id: key, title: key.isEmpty ? "Ohne Autor" : item.author, items: [])].items.append(item)
        }
        func sortName(_ g: Group) -> String { (g.title.split(separator: " ").last.map(String.init) ?? "") + " " + g.title }
        return groups.values.sorted { a, b in
            if a.id.isEmpty != b.id.isEmpty { return b.id.isEmpty }
            return sortName(a).localizedCaseInsensitiveCompare(sortName(b)) == .orderedAscending
        }
    }

    /// For merging: those with a similar title first
    func similar(to item: LibraryItem) -> (similar: [LibraryItem], others: [LibraryItem]) {
        func words(_ i: LibraryItem) -> Set<String> {
            Set(i.title.split { !$0.isLetter && !$0.isNumber }.map { CoverSearch.plain(String($0)) }.filter { $0.count > 3 })
        }
        let wanted = words(item), title = CoverSearch.plain(item.title)
        let all = items.filter { $0.id != item.id }
            .sorted { $0.title.localizedCaseInsensitiveCompare($1.title) == .orderedAscending }
        func close(_ i: LibraryItem) -> Bool {
            let other = CoverSearch.plain(i.title)
            return !wanted.isDisjoint(with: words(i)) || (!other.isEmpty && (title.contains(other) || other.contains(title)))
        }
        return (all.filter(close), all.filter { !close($0) })
    }
}
