import SwiftUI

/// What was read: by year with statistics, or by author.
struct ReadView: View {
    enum Period: Hashable { case all, year(Int), undated }

    @EnvironmentObject var library: Library
    @EnvironmentObject var desk: Desk
    let books: Bookcase
    @State var period: Period?
    @State var byAuthor = false

    private var shown: Period {
        switch period {
        case .year(let year)? where !books.years.contains(year): return .all
        case let period?: return period
        case nil: return books.years.first.map { .year($0) } ?? .all
        }
    }

    var body: some View {
        let read = books.read
        let items = read.filter { item in
            switch shown {
            case .all: return true
            case .year(let year): return item.year == year
            case .undated: return item.year == nil
            }
        }
        ScrollView {
            VStack(alignment: .leading, spacing: 18) {
                tools(read)
                if items.isEmpty {
                    Text("Sobald du auf dem Pala etwas zu Ende gelesen hast, steht es nach dem nächsten Sync hier.")
                        .font(Look.font(12, .regular)).foregroundStyle(Look.quiet)
                } else if byAuthor {
                    Flow(spacing: 32, lineSpacing: 24, alignment: .top) {
                        ForEach(Bookcase.byAuthor(items)) { group($0) }
                    }
                } else {
                    HStack(alignment: .top, spacing: 14) {
                        Numbers(items: items)
                        chart(items)
                    }
                    .fixedSize(horizontal: false, vertical: true)
                    shelf(items)
                }
            }
            .padding(.horizontal, 32)
            .padding(.vertical, 20)
            .frame(maxWidth: .infinity, alignment: .leading)
        }
        .background(Look.page)
    }

    private func tools(_ read: [LibraryItem]) -> some View {
        // The latest years next to each other, the earlier ones in a menu
        var periods: [(id: Period, title: String)] = [(.all, "Alle")]
        periods += books.years.prefix(3).map { (id: Period.year($0), title: String($0)) }
        let earlier = Array(books.years.dropFirst(3))
        if case .year(let year) = shown, earlier.contains(year) { periods.append((.year(year), String(year))) }
        if read.contains(where: { $0.year == nil }) { periods.append((.undated, "Ohne Datum")) }
        return HStack(spacing: 12) {
            LookSegments(items: periods, selection: Binding(get: { shown }, set: { period = $0 }))
            if !earlier.isEmpty {
                Menu("Früher") {
                    ForEach(earlier, id: \.self) { year in Button(String(year)) { period = .year(year) } }
                }
                .menuStyle(.borderlessButton)
                .font(Look.font(11.5))
                .fixedSize()
            }
            LookSegments(items: [(false, "Nach Datum"), (true, "Nach Autor")], selection: $byAuthor)
            Spacer(minLength: 0)
            HStack(spacing: 0) {
                Button("Buch hinzufügen …") { desk.sheet = .add }
                Button("Liste importieren …") { desk.sheet = .importList }
            }
            .buttonStyle(LookButton())
            .padding(.trailing, -10)
        }
    }

    private func group(_ group: Bookcase.Group) -> some View {
        VStack(alignment: .leading, spacing: 9) {
            HStack(alignment: .firstTextBaseline, spacing: 7) {
                Text(group.title).font(Look.font(12.5, .semibold)).lineLimit(1)
                if group.items.count > 1 {
                    Text("\(group.items.count)").font(Look.font(11, .regular)).foregroundStyle(Look.quiet)
                }
            }
            shelf(group.items)
        }
    }

    private func shelf(_ items: [LibraryItem]) -> some View {
        Flow(spacing: 12, lineSpacing: 14) {
            ForEach(items) { item in
                Button { desk.open(item) } label: { face(item) }
                    .buttonStyle(.plain)
                    .contextMenu { BookMenu(item: item) }
                    .help(item.title + (item.author.isEmpty ? "" : " – " + item.author))
            }
        }
    }

    private func face(_ item: LibraryItem) -> some View {
        VStack(spacing: 4) {
            BookFace(title: item.title, key: item.id, article: item.article, quotes: item.quoteCount, image: library.cover(item))
            Text(caption(item)).font(Look.font(10, .regular)).foregroundStyle(Look.quiet).lineLimit(1).fixedSize()
        }
        .frame(width: BookFace.width + 6)
        .contentShape(Rectangle())
        .accessibilityElement(children: .ignore)
        .accessibilityLabel("\(item.title), \(item.author), gelesen \(caption(item))")
    }

    private func caption(_ item: LibraryItem) -> String {
        guard let date = item.date else { return "ohne Datum" }
        var style = Date.FormatStyle.dateTime.day().month(.abbreviated).locale(Locale(identifier: "de_DE"))
        if case .year = shown {} else { style = style.year() }
        return date.formatted(style)
    }

    @ViewBuilder
    private func chart(_ items: [LibraryItem]) -> some View {
        let real = items.filter { !$0.article }
        switch shown {
        case .year:
            BarChart(title: "Bücher pro Monat", bars: BarChart.months.enumerated().map { m, name in
                BarChart.Bar(id: m, label: name, books: real.filter { $0.month == m + 1 }.map(\.title))
            })
        case .all:
            if let last = books.years.first, let first = books.years.last {
                // Not more than fit next to each other
                BarChart(title: "Bücher pro Jahr", bars: (max(first, last - 11)...last).map { year in
                    BarChart.Bar(id: year, label: String(year), books: real.filter { $0.year == year }.map(\.title))
                })
            }
        case .undated:
            EmptyView()
        }
    }
}

private struct Numbers: View {
    let items: [LibraryItem]

    var body: some View {
        let books = items.filter { !$0.article }.count
        let quotes = items.reduce(0) { $0 + $1.quoteCount }
        Grid(alignment: .leading, horizontalSpacing: 28, verticalSpacing: 12) {
            GridRow {
                number(books, books == 1 ? "Buch" : "Bücher")
                number(items.count - books, "Artikel")
            }
            GridRow {
                number(items.reduce(0) { $0 + $1.pages }, "Seiten, etwa")
                number(quotes, quotes == 1 ? "Zitat" : "Zitate")
            }
        }
        .padding(16)
        .frame(maxHeight: .infinity)
        .background(RoundedRectangle(cornerRadius: Look.radius).fill(.white))
    }

    private func number(_ value: Int, _ label: String) -> some View {
        VStack(alignment: .leading, spacing: 0) {
            Text(value.formatted(.number.locale(Locale(identifier: "de_DE")))).font(Look.font(20, .semibold)).foregroundStyle(Look.leaf)
            Text(label).font(Look.font(11, .regular)).foregroundStyle(Look.quiet)
        }
        .fixedSize()
        .accessibilityElement(children: .combine)
    }
}

/// Books finished per month or year, without the articles.
private struct BarChart: View {
    static let months = ["Jan", "Feb", "Mär", "Apr", "Mai", "Jun", "Jul", "Aug", "Sep", "Okt", "Nov", "Dez"]

    struct Bar: Identifiable {
        let id: Int
        let label: String
        let books: [String]
    }

    let title: String
    let bars: [Bar]

    var body: some View {
        let most = max(bars.map(\.books.count).max() ?? 0, 3)
        VStack(alignment: .leading, spacing: 8) {
            Text(title).font(Look.font(11, .semibold)).foregroundStyle(Look.quiet)
            HStack(alignment: .bottom, spacing: 0) {
                ForEach(bars) { bar in column(bar, most) }
            }
            .overlay(alignment: .bottom) { Look.quiet.opacity(0.3).frame(height: 1) }
            HStack(spacing: 0) {
                ForEach(bars) { Text($0.label).frame(maxWidth: .infinity) }
            }
            .font(Look.font(10, .regular)).foregroundStyle(Look.quiet)
            .accessibilityHidden(true)
        }
        .padding(16)
        .frame(maxHeight: .infinity, alignment: .top)
        .background(RoundedRectangle(cornerRadius: Look.radius).fill(.white))
    }

    private func column(_ bar: Bar, _ most: Int) -> some View {
        let count = bar.books.count
        return VStack(spacing: 3) {
            if count > 0 {
                Text("\(count)").font(Look.font(10)).foregroundStyle(Look.text)
                UnevenRoundedRectangle(topLeadingRadius: 4, topTrailingRadius: 4)
                    .fill(Look.ground)
                    .frame(width: 20, height: 60 * CGFloat(count) / CGFloat(most))
            }
        }
        .frame(maxWidth: .infinity, minHeight: 78, alignment: .bottom)
        .contentShape(Rectangle())
        .help(bar.books.prefix(20).joined(separator: "\n"))
        .accessibilityElement(children: .ignore)
        .accessibilityLabel("\(bar.label): \(count) Bücher")
    }
}
