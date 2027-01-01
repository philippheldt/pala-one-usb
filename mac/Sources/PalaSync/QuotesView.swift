import SwiftUI
import AppKit

struct QuotesView: View {
    @EnvironmentObject var store: QuoteStore
    @EnvironmentObject var desk: Desk
    let books: Bookcase

    var body: some View {
        let groups = books.quoted
        let shown = books.item(desk.book) ?? (desk.book == "all" ? nil : groups.first?.items.first)
        HStack(spacing: 0) {
            sidebar(groups, shown)
                .frame(width: 224)
            detail(groups, shown)
                .frame(maxWidth: .infinity, maxHeight: .infinity)
        }
    }

    private func sidebar(_ groups: [Bookcase.Group], _ shown: LibraryItem?) -> some View {
        VStack(spacing: 0) {
            HStack(spacing: 8) {
                Image(systemName: "magnifyingglass").font(.system(size: 11)).foregroundStyle(Look.quiet)
                TextField("In allen Zitaten suchen", text: $desk.search)
                    .textFieldStyle(.plain)
                    .font(Look.font(11.5, .regular))
                if !desk.search.isEmpty {
                    Button { desk.search = "" } label: { Image(systemName: "xmark.circle.fill") }
                        .buttonStyle(.borderless)
                        .foregroundStyle(Look.leaf)
                }
            }
            .padding(.horizontal, 8)
            .padding(.vertical, 5)
            .background(RoundedRectangle(cornerRadius: 6).fill(Color.white))
            .padding(12)

            ScrollView {
                VStack(spacing: 2) {
                    if !groups.isEmpty {
                        line("Alle Zitate", count: groups.flatMap(\.items).reduce(0) { $0 + $1.quoteCount },
                             selected: desk.search.isEmpty && shown == nil) { desk.book = "all" }
                    }
                    ForEach(groups) { group in
                        heading(group.title)
                        ForEach(group.items) { item in
                            line(item.title, count: item.quoteCount, selected: desk.search.isEmpty && item.id == shown?.id) { desk.book = item.id }
                                .contextMenu { BookMenu(item: item) }
                        }
                    }
                }
                .padding(.horizontal, 12)
                .padding(.bottom, 12)
            }
        }
    }

    private func heading(_ text: String) -> some View {
        Text(text)
            .font(Look.font(11, .semibold))
            .foregroundStyle(Look.quiet)
            .padding(.horizontal, 8)
            .padding(.top, 10)
            .padding(.bottom, 2)
            .frame(maxWidth: .infinity, alignment: .leading)
    }

    private func line(_ title: String, count: Int, selected: Bool, open: @escaping () -> Void) -> some View {
        Button {
            desk.search = ""
            open()
        } label: {
            HStack(spacing: 6) {
                Text(title)
                    .font(Look.font(11.5, selected ? .semibold : .regular))
                    .foregroundStyle(selected ? Look.leaf : Look.text)
                    .multilineTextAlignment(.leading)
                    .lineLimit(2)
                Spacer(minLength: 0)
                Text("\(count)").font(Look.font(11)).foregroundStyle(selected ? Look.leaf : Look.quiet)
            }
            .padding(.horizontal, 8)
            .padding(.vertical, 5)
            .background(RoundedRectangle(cornerRadius: 6).fill(selected ? Look.mint : .clear))
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityLabel("\(title), \(count) Zitate")
        .accessibilityAddTraits(selected ? .isSelected : [])
    }

    @ViewBuilder
    private func detail(_ groups: [Bookcase.Group], _ shown: LibraryItem?) -> some View {
        let query = desk.search.trimmingCharacters(in: .whitespaces)
        if !query.isEmpty {
            QuoteListView(items: groups.flatMap(\.items), query: query)
        } else if let shown {
            BookQuotesView(item: shown).id(shown.id)
        } else if !groups.isEmpty {
            QuoteListView(items: groups.flatMap(\.items), query: "")
        } else {
            EmptyStateView(
                title: "Noch keine Zitate",
                message: store.notesFolder == nil
                    ? "Wähle zuerst einen Sync-Ordner."
                    : "Halte beim Lesen die Taste lange gedrückt, um eine Seite als Zitat zu speichern. Nach dem nächsten Sync erscheint sie hier."
            )
        }
    }
}

struct EmptyStateView: View {
    let title: String
    let message: String

    var body: some View {
        VStack(spacing: 10) {
            Image(systemName: "quote.opening").font(.system(size: 24, weight: .bold)).foregroundStyle(Look.green)
            Text(title).font(Look.font(15, .semibold)).foregroundStyle(Look.leaf)
            Text(message)
                .font(Look.font(12, .regular))
                .multilineTextAlignment(.center)
                .foregroundStyle(Look.quiet)
                .frame(maxWidth: 360)
        }
        .padding(40)
    }
}

/// A book with its quotes.
struct BookQuotesView: View {
    @EnvironmentObject var library: Library
    @EnvironmentObject var desk: Desk
    let item: LibraryItem

    var body: some View {
        ScrollView {
            LazyVStack(alignment: .leading, spacing: 12) {
                HStack(alignment: .bottom, spacing: 16) {
                    BookFace(title: item.title, key: item.id, article: item.article, quotes: 0, image: library.cover(item))
                        .fixedSize()
                    VStack(alignment: .leading, spacing: 2) {
                        Text(item.title)
                            .font(Look.font(19, .semibold))
                            .textSelection(.enabled)
                        Text(subtitle)
                            .font(Look.font(11.5, .regular))
                            .foregroundStyle(Look.quiet)
                        HStack(spacing: 0) {
                            Button("Bearbeiten …") { desk.sheet = .edit(item) }
                            Button("Zusammenführen …") { desk.sheet = .merge(item) }
                        }
                        .buttonStyle(LookButton())
                        .padding(.leading, -10)
                    }
                }
                .padding(.bottom, 4)

                ForEach(item.keys.dropFirst(), id: \.self) { key in
                    HStack {
                        Text("Enthält auch: ").font(Look.font(11.5, .regular)) + Text(item.title(of: key)).font(Look.font(11.5, .semibold))
                        Spacer()
                        Button("Wieder trennen") { library.separate(key) }.buttonStyle(LookButton())
                    }
                    .padding(.leading, 12)
                    .padding(.vertical, 3)
                    .background(RoundedRectangle(cornerRadius: Look.radius).fill(Look.mint.opacity(0.6)))
                }

                ForEach(item.quotes) { QuoteCard(title: item.title, entry: $0) }
            }
            .padding(.horizontal, 32)
            .padding(.vertical, 22)
            .frame(maxWidth: 760, alignment: .leading)
            .frame(maxWidth: .infinity)
        }
        .background(Look.page)
    }

    private var subtitle: String {
        let quotes = item.quotes
        var parts: [String] = item.author.isEmpty ? [] : [item.author]
        if item.isRead { parts.append(item.date.map { "gelesen am " + ReadBook.german.string(from: $0) } ?? "gelesen") }
        if item.pages > 0 { parts.append("etwa \(item.pages) Seiten") }
        parts.append(quotes.isEmpty ? "keine Zitate" : quotes.count == 1 ? "1 Zitat" : "\(quotes.count) Zitate")
        return parts.joined(separator: " · ")
    }
}

/// The quotes of all books, or those with the text that is searched for.
struct QuoteListView: View {
    @EnvironmentObject var desk: Desk
    let items: [LibraryItem]
    let query: String

    private var results: [(item: LibraryItem, quotes: [ItemQuote])] {
        items.compactMap { item in
            let whole = query.isEmpty || item.title.localizedCaseInsensitiveContains(query)
                || item.author.localizedCaseInsensitiveContains(query)
            let hits = item.quotes.filter {
                whole || $0.quote.text.localizedCaseInsensitiveContains(query)
                    || $0.quote.note.localizedCaseInsensitiveContains(query)
            }
            return hits.isEmpty ? nil : (item: item, quotes: hits)
        }
    }

    var body: some View {
        let results = self.results
        if results.isEmpty {
            EmptyStateView(title: "Nichts gefunden", message: "Kein Buch mit Zitaten, kein Zitat und keine Notiz enthält „\(query)“.")
        } else {
            ScrollView {
                LazyVStack(alignment: .leading, spacing: 12) {
                    ForEach(results, id: \.item.id) { item, quotes in
                        Button { desk.open(item) } label: {
                            HStack(alignment: .firstTextBaseline, spacing: 8) {
                                Text(item.title).font(Look.font(15, .semibold))
                                Text(item.author).font(Look.font(11.5, .regular)).foregroundStyle(Look.quiet)
                            }
                            .contentShape(Rectangle())
                        }
                        .buttonStyle(.plain)
                        .padding(.top, 8)
                        ForEach(quotes) { QuoteCard(title: item.title, entry: $0) }
                    }
                }
                .padding(.horizontal, 32)
                .padding(.vertical, 18)
                .frame(maxWidth: 760, alignment: .leading)
                .frame(maxWidth: .infinity)
            }
            .background(Look.page)
        }
    }
}

struct QuoteCard: View {
    @EnvironmentObject var store: QuoteStore
    /// Of the book
    let title: String
    let entry: ItemQuote

    private var book: BookNotes { entry.book }
    private var quote: Quote { entry.quote }

    @State private var editing = false
    @State private var draftText = ""
    @State private var draftNote = ""
    @State private var hovering = false
    @State private var confirmDelete = false

    var body: some View {
        Group {
            if editing { editor } else { display }
        }
        .padding(16)
        .background(
            RoundedRectangle(cornerRadius: Look.radius).fill(Color.white)
        )
        .overlay(
            RoundedRectangle(cornerRadius: Look.radius).strokeBorder(editing ? Look.green : .clear, lineWidth: 1.5)
        )
        .onHover { hovering = $0 }
        .confirmationDialog("Dieses Zitat löschen?", isPresented: $confirmDelete) {
            Button("Löschen", role: .destructive) {
                if store.delete(book, quote) {
                    for copy in entry.copies { store.delete(copy.book, copy.quote) }
                }
            }
            Button("Abbrechen", role: .cancel) {}
        } message: {
            Text("Das Zitat und seine Notiz werden aus der Datei entfernt.")
        }
    }

    // MARK: Display (no Markdown characters visible)

    private var display: some View {
        HStack(alignment: .top, spacing: 12) {
            Image(systemName: "quote.opening")
                .font(.system(size: 13, weight: .bold))
                .foregroundStyle(Look.green)
                .padding(.top, 3)
                .accessibilityHidden(true)

            VStack(alignment: .leading, spacing: 8) {
                Text(quote.text)
                    .font(Look.font(13, .regular))
                    .lineSpacing(3)
                    .textSelection(.enabled)
                    .fixedSize(horizontal: false, vertical: true)

                HStack(spacing: 10) {
                    if let page = quote.pageLabel {
                        Text(page)
                            .font(Look.font(11, .regular))
                            .foregroundStyle(Look.quiet)
                    }
                    Spacer()
                    actions
                        .opacity(hovering ? 1 : 0)
                }

                if !quote.note.isEmpty {
                    HStack(alignment: .top, spacing: 8) {
                        Image(systemName: "note.text")
                            .foregroundStyle(Color(hex: 0xf1990e))
                            .font(.system(size: 11))
                            .padding(.top, 2)
                        Text(Self.renderNote(quote.note))
                            .font(Look.font(12, .regular))
                            .lineSpacing(2)
                            .textSelection(.enabled)
                            .fixedSize(horizontal: false, vertical: true)
                    }
                    .padding(.horizontal, 10)
                    .padding(.vertical, 7)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .background(RoundedRectangle(cornerRadius: 6).fill(Look.sand))
                }
            }
        }
        .contentShape(Rectangle())
        .onTapGesture(count: 2) { startEditing() }
        .contextMenu { menuItems }
    }

    private var actions: some View {
        HStack(spacing: 12) {
            Button { startEditing() } label: {
                Label(quote.note.isEmpty ? "Notiz" : "Bearbeiten",
                      systemImage: quote.note.isEmpty ? "square.and.pencil" : "pencil")
            }
            .buttonStyle(.borderless)
            .help("Zitat und Notiz bearbeiten (Doppelklick)")

            Menu { menuItems } label: { Image(systemName: "ellipsis.circle") }
                .menuStyle(.borderlessButton)
                .menuIndicator(.hidden)
                .fixedSize()
        }
        .font(Look.font(11))
        .foregroundStyle(Look.leaf)
    }

    @ViewBuilder
    private var menuItems: some View {
        Button("Bearbeiten") { startEditing() }
        Button("Zitat kopieren") { store.copy(quote, title: title) }
        Divider()
        Button("Löschen …", role: .destructive) { confirmDelete = true }
    }

    static func renderNote(_ note: String) -> AttributedString {
        let options = AttributedString.MarkdownParsingOptions(interpretedSyntax: .inlineOnlyPreservingWhitespace)
        return (try? AttributedString(markdown: note, options: options)) ?? AttributedString(note)
    }

    // MARK: Editing (plain text, Markdown only here)

    private var editor: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack {
                Text("Zitat").font(Look.font(12, .semibold)).foregroundStyle(Look.leaf)
                Spacer()
                if let page = quote.pageLabel {
                    Text(page).font(Look.font(12, .regular)).foregroundStyle(Look.quiet)
                }
            }
            TextEditor(text: $draftText)
                .font(Look.font(14, .regular))
                .scrollContentBackground(.hidden)
                .padding(8)
                .frame(minHeight: 110)
                .background(RoundedRectangle(cornerRadius: 8).fill(Look.page))

            Text("Notiz").font(Look.font(12, .semibold)).foregroundStyle(Look.leaf)
                .padding(.top, 4)
            TextEditor(text: $draftNote)
                .font(Look.font(13, .regular))
                .scrollContentBackground(.hidden)
                .padding(8)
                .frame(minHeight: 70)
                .background(RoundedRectangle(cornerRadius: 8).fill(Look.page))
            Text("Tipp: **fett** und *kursiv* funktionieren in der Notiz.")
                .font(Look.font(11, .regular))
                .foregroundStyle(Look.quiet)

            HStack {
                Spacer()
                Button("Abbrechen") { editing = false }
                    .keyboardShortcut(.cancelAction)
                Button("Sichern") {
                    if store.update(book, quote, text: draftText, note: draftNote) {
                        for copy in entry.copies {   // or the old text would appear again
                            store.update(copy.book, copy.quote, text: draftText,
                                         note: copy.quote.note == quote.note ? draftNote : copy.quote.note)
                        }
                        editing = false
                    }
                }
                .buttonStyle(LookButton(main: true))
                .keyboardShortcut(.defaultAction)
            }
            .buttonStyle(LookButton())
            .padding(.top, 4)
        }
    }

    private func startEditing() {
        draftText = quote.text
        draftNote = quote.note
        editing = true
    }
}
