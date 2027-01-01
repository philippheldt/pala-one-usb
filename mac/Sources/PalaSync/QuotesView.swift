import SwiftUI
import AppKit

struct QuotesView: View {
    @EnvironmentObject var store: QuoteStore
    @EnvironmentObject var model: SyncModel
    @EnvironmentObject var library: Library
    @Binding var selection: String?
    @Binding var search: String

    private var sections: LibrarySections {
        LibrarySections(notes: store.books, read: library.read, shelf: model.books)
    }

    var body: some View {
        let sections = self.sections
        HStack(spacing: 0) {
            sidebar(sections)
                .frame(width: 224)
            detail(sections)
                .frame(maxWidth: .infinity, maxHeight: .infinity)
        }
        .frame(minHeight: 280)
        .alert("Hinweis", isPresented: Binding(
            get: { store.errorMessage != nil },
            set: { if !$0 { store.errorMessage = nil } }
        )) {
            Button("OK") { store.errorMessage = nil }
        } message: {
            Text(store.errorMessage ?? "")
        }
        .background {
            Color.clear.alert("Hinweis", isPresented: Binding(
                get: { library.errorMessage != nil },
                set: { if !$0 { library.errorMessage = nil } }
            )) {
                Button("OK") { library.errorMessage = nil }
            } message: {
                Text(library.errorMessage ?? "")
            }
        }
    }

    private func sidebar(_ sections: LibrarySections) -> some View {
        VStack(spacing: 0) {
            HStack(spacing: 8) {
                Image(systemName: "magnifyingglass").font(.system(size: 11)).foregroundStyle(Look.quiet)
                TextField("Bücher und Zitate suchen", text: $search)
                    .textFieldStyle(.plain)
                    .font(Look.font(11.5, .regular))
                if !search.isEmpty {
                    Button { search = "" } label: { Image(systemName: "xmark.circle.fill") }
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
                    if !sections.onPala.isEmpty {
                        heading("Auf dem Pala")
                        ForEach(sections.onPala) { row($0, sections) }
                    }
                    ForEach(sections.years, id: \.year) { year in
                        yearRow(year, sections)
                        ForEach(year.items) { row($0, sections) }
                    }
                    if !sections.undated.isEmpty {
                        heading("Ohne Lesedatum")
                        ForEach(sections.undated) { row($0, sections) }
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

    /// Opens the statistics of the year.
    private func yearRow(_ year: LibrarySections.Year, _ sections: LibrarySections) -> some View {
        line("Gelesen \(String(year.year))", image: "chart.bar.fill", count: year.items.count,
             selected: isSelected(year.id, sections)) { selection = year.id }
            .padding(.top, 10)
            .help("Statistik \(String(year.year)) zeigen")
    }

    private func row(_ item: LibraryItem, _ sections: LibrarySections) -> some View {
        line(item.title, count: item.notes?.quotes.count ?? 0, selected: isSelected(item.id, sections)) { selection = item.id }
            .contextMenu {
                if let notes = item.notes { Button("Im Finder zeigen") { store.revealInFinder(notes) } }
                if !item.article { CoverMenu(name: item.name) }
            }
    }

    private func isSelected(_ id: String, _ sections: LibrarySections) -> Bool {
        search.isEmpty && id == sections.valid(selection)
    }

    private func line(_ title: String, image: String? = nil, count: Int, selected: Bool, open: @escaping () -> Void) -> some View {
        Button {
            search = ""
            open()
        } label: {
            HStack(spacing: 6) {
                if let image { Image(systemName: image).font(.system(size: 9)).foregroundStyle(Look.leaf) }
                Text(title)
                    .font(Look.font(image == nil ? 11.5 : 11, selected || image != nil ? .semibold : .regular))
                    .foregroundStyle(selected || image != nil ? Look.leaf : Look.text)
                    .multilineTextAlignment(.leading)
                    .lineLimit(2)
                Spacer(minLength: 0)
                if count > 0 {
                    Text("\(count)").font(Look.font(11)).foregroundStyle(selected ? Look.leaf : Look.quiet)
                }
            }
            .padding(.horizontal, 8)
            .padding(.vertical, 5)
            .background(RoundedRectangle(cornerRadius: 6).fill(selected ? Look.mint : .clear))
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityLabel(image == nil ? "\(title), \(count) Zitate" : "\(title), \(count) Texte")
        .accessibilityAddTraits(selected ? .isSelected : [])
    }

    @ViewBuilder
    private func detail(_ sections: LibrarySections) -> some View {
        let query = search.trimmingCharacters(in: .whitespaces)
        if !query.isEmpty {
            SearchResultsView(query: query)
        } else if let id = sections.valid(selection) {
            if let year = sections.years.first(where: { $0.id == id }) {
                YearView(year: year) { selection = $0 }.id(id)
            } else if let item = sections.item(id) {
                BookQuotesView(item: item).id(id)
            }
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

struct BookQuotesView: View {
    @EnvironmentObject var library: Library
    let item: LibraryItem

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 12) {
                HStack(alignment: .bottom, spacing: 16) {
                    if let image = library.covers[bookKey(item.name)], !item.article {
                        BookFace(file: item.name, article: false, quotes: 0, image: image)
                            .fixedSize()
                    }
                    VStack(alignment: .leading, spacing: 2) {
                        Text(item.title)
                            .font(Look.font(19, .semibold))
                            .textSelection(.enabled)
                        Text(subtitle)
                            .font(Look.font(11.5, .regular))
                            .foregroundStyle(Look.quiet)
                        ReadDateButton(item: item).padding(.leading, -10)
                    }
                }
                .padding(.bottom, 4)

                if let notes = item.notes {
                    ForEach(notes.sortedQuotes) { quote in
                        QuoteCard(book: notes, quote: quote)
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

    private var subtitle: String {
        let quotes = item.notes?.quotes ?? []
        var parts = [quotes.isEmpty ? "Keine Zitate" : quotes.count == 1 ? "1 Zitat" : "\(quotes.count) Zitate"]
        let withNotes = quotes.filter { !$0.note.isEmpty }.count
        if withNotes > 0 { parts.append("\(withNotes) mit Notiz") }
        if let pages = item.read?.pages, pages > 0 { parts.append("etwa \(pages) Seiten") }
        return parts.joined(separator: " · ")
    }
}

/// Says when the book was read, a click changes it.
struct ReadDateButton: View {
    @EnvironmentObject var library: Library
    let item: LibraryItem
    @State private var open = false
    @State private var date = Date()

    var body: some View {
        Button(item.read.map { $0.dateText.map { "Gelesen am \($0)" } ?? "Lesedatum eintragen …" } ?? "Als gelesen eintragen …") {
            date = item.read?.date ?? Date()
            open = true
        }
        .buttonStyle(LookButton())
        .popover(isPresented: $open, arrowEdge: .bottom) {
            VStack(alignment: .leading, spacing: 10) {
                DatePicker("Gelesen am", selection: $date, in: ...Date(), displayedComponents: .date)
                    .datePickerStyle(.graphical)
                    .labelsHidden()
                HStack {
                    if item.read != nil {
                        Button("Aus der Leseliste nehmen") {
                            open = false
                            library.remove(item.name)
                        }
                        .buttonStyle(LookButton())
                    }
                    Spacer()
                    Button("Sichern") {
                        open = false
                        library.setFinished(item.name, date, like: item.shelf)
                    }
                    .buttonStyle(LookButton(main: true))
                }
            }
            .environment(\.locale, Locale(identifier: "de_DE"))
            .padding(14)
        }
    }
}

struct SearchResultsView: View {
    @EnvironmentObject var store: QuoteStore
    let query: String

    private var results: [(BookNotes, [Quote])] {
        store.books.compactMap { book in
            let hits = book.sortedQuotes.filter {
                book.title.localizedCaseInsensitiveContains(query) ||
                $0.text.localizedCaseInsensitiveContains(query) ||
                $0.note.localizedCaseInsensitiveContains(query)
            }
            return hits.isEmpty ? nil : (book, hits)
        }
    }

    var body: some View {
        let res = results
        if res.isEmpty {
            EmptyStateView(title: "Nichts gefunden", message: "Kein Buch mit Zitaten, kein Zitat und keine Notiz enthält „\(query)“.")
        } else {
            ScrollView {
                VStack(alignment: .leading, spacing: 12) {
                    ForEach(res, id: \.0.url) { book, quotes in
                        Text(book.title)
                            .font(Look.font(15, .semibold))
                            .padding(.top, 8)
                        ForEach(quotes) { quote in
                            QuoteCard(book: book, quote: quote)
                        }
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
    let book: BookNotes
    let quote: Quote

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
            Button("Löschen", role: .destructive) { store.delete(book, quote) }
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
        Button("Zitat kopieren") { store.copy(quote, from: book) }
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
