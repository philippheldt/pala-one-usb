import AppKit
import SwiftUI
import UniformTypeIdentifiers

/// Title and hint of a sheet, its content, and the buttons below.
private struct SheetFrame<Content: View, Buttons: View>: View {
    let title: String
    let hint: String
    var width: CGFloat = 460
    @ViewBuilder let content: Content
    @ViewBuilder let buttons: Buttons

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            VStack(alignment: .leading, spacing: 2) {
                Text(title).font(Look.font(14, .semibold))
                Text(hint).font(Look.font(11, .regular)).foregroundStyle(Look.quiet)
                    .fixedSize(horizontal: false, vertical: true)
            }
            content
            HStack(spacing: 4) { buttons }.buttonStyle(LookButton())
        }
        .padding(20)
        .frame(width: width)
    }
}

/// Everything about a book can be changed here. Without a book: adds one that was read.
struct EditBookView: View {
    private enum NewCover { case same, drawn, picture(Data) }

    @EnvironmentObject var library: Library
    @EnvironmentObject var desk: Desk
    let item: LibraryItem?
    let books: Bookcase

    @State private var title: String
    @State private var author: String
    @State private var pages: String
    @State private var article: Bool
    @State private var read: Bool
    @State private var dated: Bool
    @State private var date: Date
    @State private var newCover = NewCover.same
    @State private var choosing: Bool

    init(item: LibraryItem?, books: Bookcase, choosing: Bool = false) {
        self.item = item
        self.books = books
        _title = State(initialValue: item?.title ?? "")
        _author = State(initialValue: item?.author ?? "")
        _pages = State(initialValue: item.map { $0.pages > 0 ? String($0.pages) : "" } ?? "")
        _article = State(initialValue: item?.article ?? false)
        _read = State(initialValue: item?.isRead ?? true)
        // A book that is entered as read only now: today is a good guess
        _dated = State(initialValue: item.map { !$0.isRead || $0.date != nil } ?? true)
        _date = State(initialValue: item?.date ?? Date())
        _choosing = State(initialValue: choosing)
    }

    private var newTitle: String { title.trimmingCharacters(in: .whitespacesAndNewlines) }
    private var newAuthor: String { author.trimmingCharacters(in: .whitespacesAndNewlines) }

    /// For a new book: one with this title that is there already
    private var twin: LibraryItem? { item == nil ? books.item(bookKey(Library.name(for: newTitle))) : nil }

    private var image: NSImage? {
        switch newCover {
        case .same: return item.flatMap { library.cover($0) }
        case .drawn: return nil
        case .picture(let data): return NSImage(data: data)
        }
    }

    var body: some View {
        if choosing {
            CoverChooser(title: newTitle, author: newAuthor, key: item?.id ?? bookKey(newTitle)) { data in
                if let data { newCover = .picture(data) } else { newCover = .drawn }
                choosing = false
            } cancel: {
                choosing = false
            }
        } else {
            form
        }
    }

    private var form: some View {
        SheetFrame(title: item == nil ? "Buch hinzufügen" : "Buch bearbeiten",
                   hint: item == nil ? "Für alles, was du nicht auf dem Pala gelesen hast." : "Was du hier änderst, überschreibt kein Sync und keine Suche.") {
            HStack(alignment: .top, spacing: 16) {
                VStack(spacing: 4) {
                    BookFace(title: newTitle, key: item?.id ?? bookKey(newTitle), article: article, quotes: 0, image: image)
                        .frame(width: BookFace.width, height: BookFace.height)
                    if !article {
                        Button("Titelbild ändern") { choosing = true }
                            .buttonStyle(LookButton())
                            .disabled(newTitle.isEmpty)
                    }
                }
                .frame(width: 120)
                Grid(alignment: .leadingFirstTextBaseline, horizontalSpacing: 12, verticalSpacing: 9) {
                    row("Titel") { TextField("", text: $title, prompt: item.map { Text($0.autoTitle) }).modifier(LookField()) }
                    row("Autor") { TextField("", text: $author).modifier(LookField()) }
                    row("Seiten") { TextField("", text: $pages).modifier(LookField()).frame(width: 70) }
                    row("Art") { LookSegments(items: [(false, "Buch"), (true, "Artikel")], selection: $article) }
                    row("Gelesen") { finished }
                }
            }
            if let twin {
                Text("„\(twin.title)“ gibt es schon\(twin.isRead ? " in deiner Leseliste" : ""). Du kannst es dort bearbeiten.")
                    .font(Look.font(11, .regular)).foregroundStyle(Look.red)
            }
        } buttons: {
            if let item {
                Button("Automatische Werte") {
                    title = item.autoTitle
                    author = item.autoAuthor
                    pages = item.autoPages > 0 ? String(item.autoPages) : ""
                    article = item.autoArticle
                }
                .help("Titel, Autor, Seiten und Art so, wie sie ohne deine Änderungen wären")
                .padding(.leading, -10)
            }
            Spacer()
            Button("Abbrechen") { desk.sheet = nil }.keyboardShortcut(.cancelAction)
            Button(item == nil ? "Hinzufügen" : "Sichern") { save() }
                .buttonStyle(LookButton(main: true))
                .keyboardShortcut(.defaultAction)
                .disabled(item == nil && (newTitle.isEmpty || twin != nil))
        }
    }

    private func row<Content: View>(_ label: String, @ViewBuilder _ content: () -> Content) -> some View {
        GridRow {
            Text(label).font(Look.font(11.5, .regular)).foregroundStyle(Look.quiet).gridColumnAlignment(.trailing)
            content()
        }
    }

    private var finished: some View {
        VStack(alignment: .leading, spacing: 6) {
            HStack(spacing: 8) {
                if item != nil { Toggle("Gelesen", isOn: $read).labelsHidden() }
                if read && dated {
                    DatePicker("Gelesen am", selection: $date, in: ...Date(), displayedComponents: .date)
                        .labelsHidden()
                        .environment(\.locale, Locale(identifier: "de_DE"))
                }
            }
            if read {
                Toggle("Datum unbekannt", isOn: Binding(get: { !dated }, set: { dated = !$0 }))
                    .font(Look.font(11, .regular))
            }
        }
        .toggleStyle(.checkbox)
        .controlSize(.small)
    }

    private func save() {
        var edit = Library.Edit()
        let count = Int(pages.filter(\.isNumber))
        if let item {
            // Only what differs, so that the rest can still get better by itself
            if !newTitle.isEmpty && newTitle != item.autoTitle { edit.own.title = newTitle }
            if newAuthor != item.autoAuthor { edit.own.author = newAuthor }
            if let count, count != item.autoPages { edit.own.pages = count }
            if article != item.autoArticle { edit.own.article = article }
        } else {
            edit.own.title = newTitle
            edit.own.author = newAuthor.isEmpty ? nil : newAuthor
            edit.own.pages = count
            edit.own.article = article ? true : nil
        }
        edit.read = read
        edit.finished = read && dated ? date : nil
        let name = item?.name ?? Library.name(for: newTitle)
        let keys = item?.keys ?? [bookKey(name)]
        guard library.save(edit, keys: keys, name: name, article: article, bytes: item?.bytes) else {
            desk.sheet = nil
            return
        }
        switch newCover {
        case .same: break
        case .drawn: library.removeCover(keys[0])
        case .picture(let data): library.setCover(data, for: keys[0])
        }
        SyncModel.shared.refreshLibrary()
        desk.sheet = nil
    }
}

/// Editions from the internet, a picture from the Mac, or the drawn cover.
struct CoverChooser: View {
    @EnvironmentObject var library: Library
    let title, author, key: String
    /// nil: the drawn cover
    let done: (Data?) -> Void
    let cancel: () -> Void

    @State private var editions: [CoverSearch.Edition] = []
    @State private var searching = false
    @State private var searched = false
    /// An edition, "own" or "drawn"
    @State private var selected: String?
    @State private var own: Data?
    @State private var loading = false
    @State private var problem: String?

    var body: some View {
        SheetFrame(title: "Titelbild ändern", hint: "Ausgaben mit diesem oder ähnlichem Titel von Apple Books und Open Library", width: 520) {
            ScrollView {
                Flow(spacing: 6, lineSpacing: 6) {
                    if let own, let image = NSImage(data: own) {
                        choice("own", "Eigenes Bild") { face(image) }
                    }
                    choice("drawn", "Gezeichnetes Titelbild") { face(nil) }
                    ForEach(editions) { edition in
                        choice(edition.id, "\(edition.title) – \(edition.author)") {
                            AsyncImage(url: URL(string: edition.small)) { image in
                                image.resizable().aspectRatio(contentMode: .fit).clipShape(RoundedRectangle(cornerRadius: 3))
                            } placeholder: {
                                RoundedRectangle(cornerRadius: 3).fill(Look.page)
                            }
                        }
                    }
                }
                .frame(maxWidth: .infinity, alignment: .leading)
            }
            .frame(height: 250)
            if searching {
                Text("Suche …").font(Look.font(11, .regular)).foregroundStyle(Look.quiet)
            } else if let problem {
                Text(problem).font(Look.font(11, .regular)).foregroundStyle(Look.red)
            } else if searched && editions.isEmpty {
                Text("Keine Ausgaben gefunden.").font(Look.font(11, .regular)).foregroundStyle(Look.quiet)
            }
        } buttons: {
            Button("Eigenes Bild …") { choosePicture() }.padding(.leading, -10)
            if !searched && !searching {
                Button("Im Internet suchen") { Task { await search() } }
            } else {
                Text("oder ein Bild hierher ziehen").font(Look.font(11, .regular)).foregroundStyle(Look.quiet)
            }
            Spacer()
            Button("Abbrechen") { cancel() }.keyboardShortcut(.cancelAction)
            Button("Übernehmen") { Task { await apply() } }
                .buttonStyle(LookButton(main: true))
                .keyboardShortcut(.defaultAction)
                .disabled(selected == nil || loading)
        }
        .onDrop(of: [.fileURL, .image], isTargeted: nil, perform: drop)
        .task { if library.searchCovers { await search() } }
    }

    private func face(_ image: NSImage?) -> some View {
        BookFace(title: title, key: key, article: false, quotes: 0, image: image)
    }

    private func choice<Content: View>(_ id: String, _ help: String, @ViewBuilder _ content: () -> Content) -> some View {
        let on = selected == id
        return Button { selected = id } label: {
            content()
                .frame(width: BookFace.width, height: BookFace.height)
                .padding(5)
                .background(RoundedRectangle(cornerRadius: 8).fill(on ? Look.mint : .clear))
                .overlay(RoundedRectangle(cornerRadius: 8).strokeBorder(on ? Look.ground : .clear, lineWidth: 2))
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .help(help)
        .accessibilityLabel(help)
        .accessibilityAddTraits(on ? .isSelected : [])
    }

    @MainActor
    private func search() async {
        guard !searching else { return }
        searching = true
        editions = await CoverSearch.editions(author.isEmpty ? title : "\(title) \(author)")
        if editions.isEmpty && !author.isEmpty { editions = await CoverSearch.editions(title) }
        searching = false
        searched = true
    }

    private func take(_ data: Data?) {
        guard let data, NSImage(data: data) != nil else {
            problem = "Das ist kein Bild, das die App lesen kann."
            return
        }
        problem = nil
        own = data
        selected = "own"
    }

    private func choosePicture() {
        let panel = NSOpenPanel()
        panel.message = "Titelbild für „\(title)“"
        panel.prompt = "Auswählen"
        panel.allowedContentTypes = [.image]
        if panel.runModal() == .OK, let url = panel.url { take(try? Data(contentsOf: url)) }
    }

    private func drop(_ providers: [NSItemProvider]) -> Bool {
        guard let provider = providers.first else { return false }
        let isFile = provider.hasItemConformingToTypeIdentifier(UTType.fileURL.identifier)
        _ = provider.loadDataRepresentation(forTypeIdentifier: (isFile ? UTType.fileURL : UTType.image).identifier) { data, _ in
            var picture = data
            if isFile { picture = data.flatMap { URL(dataRepresentation: $0, relativeTo: nil) }.flatMap { try? Data(contentsOf: $0) } }
            let result = picture
            DispatchQueue.main.async { take(result) }
        }
        return true
    }

    @MainActor
    private func apply() async {
        switch selected {
        case "drawn"?: done(nil)
        case "own"?: if let own { done(own) }
        default:
            guard let edition = editions.first(where: { $0.id == selected }) else { return }
            loading = true
            let data = try? await CoverSearch.picture(edition.large)
            loading = false
            if let data { done(data) } else { problem = "Das Bild konnte nicht geladen werden." }
        }
    }
}

/// Makes one book out of two copies.
struct MergeView: View {
    @EnvironmentObject var library: Library
    @EnvironmentObject var desk: Desk
    let item: LibraryItem
    let books: Bookcase
    @State var selected: String?
    @State private var search = ""

    var body: some View {
        let found = books.similar(to: item)
        SheetFrame(title: "Mit welchem Buch zusammenführen?", hint: "Beide erscheinen danach als „\(item.title)“.", width: 420) {
            TextField("Buch suchen", text: $search).modifier(LookField())
            ScrollView {
                LazyVStack(alignment: .leading, spacing: 2) {
                    section("Ähnlicher Titel", found.similar)
                    section(found.similar.isEmpty ? "Alle Bücher" : "Alle anderen", found.others)
                }
            }
            .frame(height: 260)
        } buttons: {
            Text("Lässt sich wieder trennen").font(Look.font(11, .regular)).foregroundStyle(Look.quiet)
            Spacer()
            Button("Abbrechen") { desk.sheet = nil }.keyboardShortcut(.cancelAction)
            Button("Zusammenführen") {
                if let selected { library.merge(selected, into: item.id) }
                desk.sheet = nil
                desk.open(item)
            }
            .buttonStyle(LookButton(main: true))
            .keyboardShortcut(.defaultAction)
            .disabled(selected == nil)
        }
    }

    @ViewBuilder
    private func section(_ title: String, _ items: [LibraryItem]) -> some View {
        let shown = items.filter { search.isEmpty || $0.title.localizedCaseInsensitiveContains(search) || $0.author.localizedCaseInsensitiveContains(search) }
        if !shown.isEmpty {
            Text(title).font(Look.font(11, .semibold)).foregroundStyle(Look.quiet).padding(.horizontal, 8).padding(.top, 6)
            ForEach(shown) { row($0) }
        }
    }

    private func row(_ other: LibraryItem) -> some View {
        let on = other.id == selected
        return Button { selected = other.id } label: {
            HStack(spacing: 8) {
                Image(systemName: on ? "largecircle.fill.circle" : "circle").foregroundStyle(on ? Look.ground : Color(hex: 0xb8c4be))
                Text(other.title).font(Look.font(12, .regular)).lineLimit(1)
                Spacer(minLength: 8)
                Text(detail(other)).font(Look.font(11, .regular)).foregroundStyle(Look.quiet).fixedSize()
            }
            .padding(.horizontal, 8)
            .padding(.vertical, 5)
            .background(RoundedRectangle(cornerRadius: 6).fill(on ? Look.mint : .clear))
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityAddTraits(on ? .isSelected : [])
    }

    private func detail(_ other: LibraryItem) -> String {
        other.quoteCount == 1 ? "1 Zitat" : other.quoteCount > 1 ? "\(other.quoteCount) Zitate" : other.author
    }
}

/// Books from Goodreads, or from an app that writes the same kind of file.
struct ImportView: View {
    @EnvironmentObject var library: Library
    @EnvironmentObject var desk: Desk
    @State var found: [GoodreadsBook]?
    @State var fileName = ""
    @State private var problem: String?

    var body: some View {
        if let found { preview(found, new: library.countNew(found)) } else { start }
    }

    private var start: some View {
        SheetFrame(title: "Bücherliste importieren", hint: "Aus Goodreads oder einer App, die im selben Format exportiert (CSV)") {
            Text("Bei Goodreads am Computer: **My Books**, links unten **Import and export**, dann **Export Library**. Die Datei, die du dort lädst, wählst du hier aus.")
                .font(Look.font(12, .regular))
                .fixedSize(horizontal: false, vertical: true)
            if let problem { Text(problem).font(Look.font(11, .regular)).foregroundStyle(Look.red) }
        } buttons: {
            Button("Goodreads öffnen") { NSWorkspace.shared.open(URL(string: "https://www.goodreads.com/review/import")!) }
                .padding(.leading, -10)
            Spacer()
            Button("Abbrechen") { desk.sheet = nil }.keyboardShortcut(.cancelAction)
            Button("Datei wählen …") { choose() }
                .buttonStyle(LookButton(main: true))
                .keyboardShortcut(.defaultAction)
        }
    }

    private func preview(_ found: [GoodreadsBook], new: Int) -> some View {
        SheetFrame(title: "Bücherliste importieren", hint: fileName) {
            HStack(spacing: 28) {
                number(found.count, "gelesene Bücher")
                number(found.count - new, "schon vorhanden")
                number(found.filter { $0.finished == nil }.count, "ohne Lesedatum")
            }
            Text("Übernommen werden Titel, Autor, Seiten und Lesedatum. Vorhandene Bücher werden nur ergänzt, nichts wird überschrieben.")
                .font(Look.font(12, .regular))
                .fixedSize(horizontal: false, vertical: true)
        } buttons: {
            if library.searchCovers {
                Text("Titelbilder kommen nach und nach").font(Look.font(11, .regular)).foregroundStyle(Look.quiet)
            }
            Spacer()
            Button("Abbrechen") { desk.sheet = nil }.keyboardShortcut(.cancelAction)
            Button(new == 0 ? "Ergänzen" : "\(new) hinzufügen") {
                if library.importBooks(found) != nil {
                    desk.area = .read
                    SyncModel.shared.refreshLibrary()
                }
                desk.sheet = nil
            }
            .buttonStyle(LookButton(main: true))
            .keyboardShortcut(.defaultAction)
        }
    }

    private func number(_ value: Int, _ label: String) -> some View {
        VStack(alignment: .leading, spacing: 0) {
            Text("\(value)").font(Look.font(20, .semibold)).foregroundStyle(Look.leaf)
            Text(label).font(Look.font(11, .regular)).foregroundStyle(Look.quiet)
        }
    }

    private func choose() {
        let panel = NSOpenPanel()
        panel.message = "Exportierte Bücherliste (CSV)"
        panel.prompt = "Auswählen"
        panel.allowedContentTypes = [.commaSeparatedText, .plainText]
        guard panel.runModal() == .OK, let url = panel.url else { return }
        guard let data = try? Data(contentsOf: url), let books = GoodreadsBook.parse(String(decoding: data, as: UTF8.self)) else {
            problem = "In dieser Datei ist keine Bücherliste im Goodreads-Format."
            return
        }
        guard !books.isEmpty else {
            problem = "In dieser Liste ist kein Buch als gelesen markiert."
            return
        }
        fileName = url.lastPathComponent
        found = books
    }
}
