import SwiftUI

/// A book with everything the app knows about it: quotes, when it was read, and its
/// place on the Pala.
struct LibraryItem: Identifiable {
    let id: String
    var notes: BookNotes?
    var read: ReadBook?
    var shelf: ShelfBook?

    var name: String { read?.name ?? shelf?.file ?? notes.map { $0.source ?? QuoteStore.fileTitle($0.url) } ?? id }
    var title: String { notes?.title ?? SyncModel.prettyName(name) }
    var article: Bool { read?.article ?? shelf?.article ?? false }
}

/// The books in the order of the list on the left.
struct LibrarySections {
    struct Year {
        let year: Int
        let items: [LibraryItem]
        var id: String { "year:\(year)" }
    }

    /// Being read, with quotes
    private(set) var onPala: [LibraryItem] = []
    private(set) var years: [Year] = []
    private(set) var undated: [LibraryItem] = []

    init(notes: [BookNotes], read: [ReadBook], shelf: [ShelfBook], now: Date = Date()) {
        var items: [String: LibraryItem] = [:]
        var order: [String] = []
        func item(_ key: String, _ change: (inout LibraryItem) -> Void) {
            if items[key] == nil { order.append(key) }
            change(&items[key, default: LibraryItem(id: key)])
        }
        for r in read { item(r.key) { $0.read = r } }   // the latest first
        for n in notes {
            // Two notes of the same book both stay in the list
            item(items[n.key]?.notes == nil ? n.key : "\(n.key)#\(n.url.lastPathComponent)") { $0.notes = n }
        }
        for s in shelf { item(bookKey(s.file)) { $0.shelf = s } }

        let all = order.compactMap { items[$0] }
        let current = Calendar(identifier: .gregorian).component(.year, from: now)
        for year in Set(all.compactMap { $0.read?.year } + [current]).sorted(by: >) {
            years.append(Year(year: year, items: all.filter { $0.read?.year == year }))
        }
        let rest = all.filter { $0.read?.year == nil }
        onPala = rest.filter { $0.read == nil && $0.shelf != nil && $0.notes != nil }
        undated = rest.filter { $0.read != nil || $0.shelf == nil }
            .sorted { $0.title.localizedCaseInsensitiveCompare($1.title) == .orderedAscending }
    }

    func item(_ id: String) -> LibraryItem? {
        (onPala + years.flatMap(\.items) + undated).first { $0.id == id }
    }

    /// What is selected, or the first book if that isn't there any more.
    func valid(_ selection: String?) -> String? {
        if let selection, years.contains(where: { $0.id == selection }) || item(selection) != nil { return selection }
        return (onPala + years.flatMap(\.items) + undated).first { $0.notes != nil }?.id
            ?? years.first { !$0.items.isEmpty }?.id
    }
}

/// What was read in a year: numbers, books per month and their covers.
struct YearView: View {
    @EnvironmentObject var library: Library
    let year: LibrarySections.Year
    let open: (String) -> Void

    private var books: [LibraryItem] { year.items.filter { !$0.article } }

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 14) {
                Text("Gelesen \(String(year.year))").font(Look.font(19, .semibold))
                if year.items.isEmpty {
                    Text("Sobald du auf dem Pala etwas zu Ende gelesen hast, steht es nach dem nächsten Sync hier.")
                        .font(Look.font(12, .regular)).foregroundStyle(Look.quiet)
                } else {
                    HStack(spacing: 32) {
                        number(books.count, books.count == 1 ? "Buch" : "Bücher")
                        number(year.items.count - books.count, "Artikel")
                        number(year.items.reduce(0) { $0 + ($1.read?.pages ?? 0) }, "Seiten, etwa")
                        number(year.items.reduce(0) { $0 + ($1.notes?.quotes.count ?? 0) }, "Zitate")
                    }
                    MonthChart(books: books)
                    LazyVGrid(columns: [GridItem(.adaptive(minimum: 96), spacing: 8, alignment: .bottom)], alignment: .leading, spacing: 14) {
                        ForEach(year.items) { item in
                            Button { open(item.id) } label: { face(item) }
                                .buttonStyle(.plain)
                                .contextMenu { if !item.article { CoverMenu(name: item.name) } }
                                .help(item.title)
                        }
                    }
                }
            }
            .padding(.horizontal, 32)
            .padding(.vertical, 22)
            .frame(maxWidth: 760, alignment: .leading)
            .frame(maxWidth: .infinity)
        }
        .background(Look.page)
    }

    private func number(_ value: Int, _ label: String) -> some View {
        VStack(alignment: .leading, spacing: 0) {
            Text(value.formatted(.number.locale(Locale(identifier: "de_DE")))).font(Look.font(20, .semibold)).foregroundStyle(Look.leaf)
            Text(label).font(Look.font(11, .regular)).foregroundStyle(Look.quiet)
        }
        .accessibilityElement(children: .combine)
    }

    private func face(_ item: LibraryItem) -> some View {
        VStack(spacing: 4) {
            BookFace(file: item.name, article: item.article, quotes: item.notes?.quotes.count ?? 0,
                     image: library.covers[bookKey(item.name)])
            Text(item.read?.date.map { $0.formatted(.dateTime.day().month(.abbreviated).locale(Locale(identifier: "de_DE"))) } ?? "")
                .font(Look.font(10, .regular)).foregroundStyle(Look.quiet)
        }
        .contentShape(Rectangle())
        .accessibilityElement(children: .ignore)
        .accessibilityLabel("\(item.title), gelesen am \(item.read?.dateText ?? "")")
    }
}

/// Books finished per month, without the articles.
private struct MonthChart: View {
    private static let names = ["Jan", "Feb", "Mär", "Apr", "Mai", "Jun", "Jul", "Aug", "Sep", "Okt", "Nov", "Dez"]
    let books: [LibraryItem]

    var body: some View {
        let months = (1...12).map { m in books.filter { $0.read?.month == m } }
        let most = max(months.map(\.count).max() ?? 0, 3)
        VStack(alignment: .leading, spacing: 8) {
            Text("Bücher pro Monat").font(Look.font(11, .semibold)).foregroundStyle(Look.quiet)
            HStack(alignment: .bottom, spacing: 0) {
                ForEach(0..<12, id: \.self) { m in
                    let count = months[m].count
                    VStack(spacing: 3) {
                        if count > 0 {
                            Text("\(count)").font(Look.font(10)).foregroundStyle(Look.text)
                            UnevenRoundedRectangle(topLeadingRadius: 4, topTrailingRadius: 4)
                                .fill(Look.ground)
                                .frame(width: 20, height: 60 * CGFloat(count) / CGFloat(most))
                        }
                    }
                    .frame(maxWidth: .infinity, minHeight: 78, alignment: .bottom)
                    .contentShape(Rectangle())
                    .help(months[m].map(\.title).joined(separator: "\n"))
                    .accessibilityElement(children: .ignore)
                    .accessibilityLabel("\(Self.names[m]): \(count) Bücher")
                }
            }
            .overlay(alignment: .bottom) { Look.quiet.opacity(0.3).frame(height: 1) }
            HStack(spacing: 0) {
                ForEach(Self.names, id: \.self) { Text($0).frame(maxWidth: .infinity) }
            }
            .font(Look.font(10, .regular)).foregroundStyle(Look.quiet)
            .accessibilityHidden(true)
        }
        .padding(16)
        .background(RoundedRectangle(cornerRadius: Look.radius).fill(.white))
    }
}
