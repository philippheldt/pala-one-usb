import SwiftUI
import AppKit

/// Everything in one window: what is on the Pala, what was read, the quotes, sync and settings.
/// Managed with AppKit so it stays closed when macOS starts the app at login.
enum MainWindow {
    private static var window: NSWindow?

    /// `activate: false` brings it up without taking the keyboard from the app in use.
    static func show(model: SyncModel, activate: Bool = true) {
        model.quoteStore.reload()
        model.refreshLibrary()
        if window == nil {
            let w = NSWindow(
                contentRect: NSRect(x: 0, y: 0, width: 1000, height: 760),
                styleMask: [.titled, .closable, .miniaturizable, .resizable],
                backing: .buffered,
                defer: false
            )
            w.title = "Pala Sync"
            w.isReleasedWhenClosed = false
            // Light like feedbackplanet, with the title bar as part of the header
            w.appearance = NSAppearance(named: .aqua)
            w.titlebarAppearsTransparent = true
            w.backgroundColor = .white
            w.contentView = NSHostingView(rootView: MainView().environmentObject(model)
                .environmentObject(model.quoteStore).environmentObject(model.library))
            w.setFrameAutosaveName("PalaHauptfenster")
            if !w.setFrameUsingName("PalaHauptfenster") { w.center() }
            window = w
            model.quoteStore.isShown = { [weak w] in w?.isVisible ?? false }
        }
        if activate {
            NSApp.activate(ignoringOtherApps: true)
            window?.makeKeyAndOrderFront(nil)
        } else {
            window?.orderFrontRegardless()
        }
    }
}

/// A book on the Pala, as sent by `sync_books.py`.
struct ShelfBook: Identifiable, Equatable {
    let id: Int
    let file: String
    /// Reading position in 1/1000, nil if the Pala's firmware can't tell.
    let permille: Int?
    /// A short text: no building on the reading planet.
    let article: Bool
    var bytes: Int?

    var title: String { SyncModel.prettyName(file) }
    var percent: Int? { permille.map { $0 / 10 } }
    var finished: Bool { (permille ?? 0) >= 1000 }

    /// Books before articles. In both, those being read first and finished ones at the end.
    static func parse(_ json: String?) -> [ShelfBook] {
        guard let data = json?.data(using: .utf8),
              let list = try? JSONSerialization.jsonObject(with: data) as? [[String: Any]] else { return [] }
        let books = list.enumerated().compactMap { index, item -> ShelfBook? in
            guard let name = item["name"] as? String else { return nil }
            return ShelfBook(id: index, file: name, permille: item["permille"] as? Int,
                              article: item["article"] as? Bool ?? false, bytes: item["bytes"] as? Int)
        }
        func rank(_ b: ShelfBook) -> Int { b.finished ? -1 : (b.permille ?? 0) }
        return books.sorted {
            $0.article != $1.article ? $1.article
                : rank($0) != rank($1) ? rank($0) > rank($1)
                : $0.title.localizedCaseInsensitiveCompare($1.title) == .orderedAscending
        }
    }
}

/// Where in the window the user is.
final class Desk: ObservableObject {
    enum Area: Hashable { case pala, read, quotes }

    enum Sheet: Identifiable {
        case add, edit(LibraryItem), merge(LibraryItem), importList, phone

        var id: String {
            switch self {
            case .add: return "add"
            case .edit(let item): return "edit " + item.id
            case .merge(let item): return "merge " + item.id
            case .importList: return "import"
            case .phone: return "phone"
            }
        }
    }

    @Published var area = Area.pala
    /// Key of the book whose quotes are shown, "all" for those of all books
    @Published var book: String?
    @Published var search = ""
    @Published var sheet: Sheet?

    func open(_ item: LibraryItem) {
        search = ""
        book = item.id
        area = .quotes
    }
}

struct MainView: View {
    @EnvironmentObject var model: SyncModel
    @EnvironmentObject var store: QuoteStore
    @EnvironmentObject var library: Library
    @StateObject var desk = Desk()

    var body: some View {
        let books = Bookcase(notes: store.books, read: library.read, shelf: model.books, info: library.info)
        VStack(spacing: 0) {
            header
            line
            ArticleStrip(list: model.instapaper)
            Group {
                switch desk.area {
                case .pala: PalaView(books: books)
                case .read: ReadView(books: books)
                case .quotes: QuotesView(books: books)
                }
            }
            .frame(maxWidth: .infinity, maxHeight: .infinity)
            line
            settings
        }
        .frame(minWidth: 940, minHeight: 540)
        .background(Look.page)
        .foregroundStyle(Look.text)
        .tint(Look.ground)
        .sheet(item: $desk.sheet) { sheet in
            Group {
                switch sheet {
                case .add: EditBookView(item: nil, books: books)
                case .edit(let item): EditBookView(item: item, books: books)
                case .merge(let item): MergeView(item: item, books: books)
                case .importList: ImportView()
                case .phone: PhoneView(phone: model.phone)
                }
            }
            .foregroundStyle(Look.text)
            .tint(Look.ground)
            .background(Color.white)
        }
        .alert("Hinweis", isPresented: Binding(
            get: { desk.sheet == nil && (store.errorMessage ?? library.errorMessage) != nil },
            set: { if !$0 { store.errorMessage = nil; library.errorMessage = nil } }
        )) {
            Button("OK") { store.errorMessage = nil; library.errorMessage = nil }
        } message: {
            Text(store.errorMessage ?? library.errorMessage ?? "")
        }
        .environmentObject(desk)
    }

    private var line: some View { Color(hex: 0xe6eae8).frame(height: 1) }

    private var header: some View {
        HStack(spacing: 10) {
            status.frame(maxWidth: .infinity, alignment: .leading)
            LookSegments(items: [(.pala, "Auf dem Pala"), (.read, "Gelesen"), (.quotes, "Zitate")], selection: $desk.area)
            HStack(spacing: 10) {
                Button("Artikel holen") { ArticleWindow.show(model: model) }
                    .help("Artikel aus dem Internet in den Sync-Ordner legen, auch hinter einer Anmeldung")
                Button("Protokoll") { LogWindow.show(model: model) }
                Button("Synchronisieren") { model.startSync() }
                    .buttonStyle(LookButton(main: true))
                    .disabled(model.isSyncing)
            }
            .frame(maxWidth: .infinity, alignment: .trailing)
        }
        .buttonStyle(LookButton())
        .padding(.horizontal, 20)
        .padding(.vertical, 8)
        .background(Color.white)
    }

    private var status: some View {
        HStack(spacing: 10) {
            Circle()
                .fill(model.lastFailed ? Look.red : model.deviceConnected ? Look.green : Color(hex: 0xcfd8d4))
                .frame(width: 8, height: 8)
            VStack(alignment: .leading, spacing: 1) {
                Text(model.statusLine).font(Look.font(13, .semibold)).lineLimit(1)
                if model.isSyncing {
                    LookBar(value: model.progress ?? 0).frame(width: 220, height: 5).padding(.vertical, 5)
                } else if let summary = model.lastSummary {
                    Text(summary).font(Look.font(11, .regular)).foregroundStyle(Look.quiet).lineLimit(1)
                }
            }
        }
    }

    private var settings: some View {
        HStack(spacing: 18) {
            Toggle("Automatisch beim Anstecken", isOn: $model.autoSync)
            Toggle("Fenster beim Anstecken öffnen", isOn: $model.showOnConnect)
            Toggle("Beim Anmelden starten", isOn: Binding(
                get: { model.launchAtLogin },
                set: { model.setLaunchAtLogin($0) }
            ))
            Toggle("Titelbilder suchen", isOn: $library.searchCovers)
                .help("Sucht fehlende Titelbilder und Autoren bei Apple Books und Open Library. Gesendet werden nur Titel, Autor und ISBN.")
            Spacer()
            Button { model.chooseFolder() } label: {
                Label(model.sourceFolder?.lastPathComponent ?? "Ordner wählen …", systemImage: "folder")
            }
            .buttonStyle(LookButton())
            .help(model.sourceFolder?.path ?? "Sync-Ordner wählen")
        }
        .toggleStyle(.checkbox)
        .controlSize(.small)
        .font(Look.font(11, .regular))
        .lineLimit(1)
        .padding(.horizontal, 20)
        .padding(.vertical, 6)
        .background(Color.white)
    }
}

/// Says that articles of the list need the user. Otherwise there is nothing to see.
struct ArticleStrip: View {
    @EnvironmentObject var model: SyncModel
    @ObservedObject var list: Instapaper

    var body: some View {
        if list.connected, !list.later, !model.isSyncing, !list.stuck.isEmpty {
            let locked = list.stuck.filter { list.state.trouble[$0.id] == .locked }
            let hosts = Set(locked.compactMap { $0.url.host?.replacingOccurrences(of: "www.", with: "") }).sorted()
            HStack(spacing: 8) {
                VStack(alignment: .leading, spacing: 1) {
                    Text(list.stuck.count == 1 ? "1 Artikel fehlt noch" : "\(list.stuck.count) Artikel fehlen noch")
                        .font(Look.font(13, .semibold))
                    Text(hosts.isEmpty ? "Sie ließen sich nicht von selbst holen." : "Anmeldung nötig: " + hosts.joined(separator: ", "))
                        .font(Look.font(11, .regular)).foregroundStyle(Look.quiet).lineLimit(1)
                }
                Spacer()
                Button("Später") { list.later = true }
                Button("Ansehen") { ArticleWindow.show(model: model) }.buttonStyle(LookButton(main: true))
            }
            .buttonStyle(LookButton())
            .padding(.horizontal, 20).padding(.vertical, 9)
            .background(Color(hex: 0xeef5f1))
        }
    }
}

/// What is on the Pala, and the reading planet next to it.
struct PalaView: View {
    @EnvironmentObject var model: SyncModel
    @EnvironmentObject var library: Library
    @EnvironmentObject var desk: Desk
    let books: Bookcase

    var body: some View {
        HStack(spacing: 0) {
            ScrollView {
                VStack(alignment: .leading, spacing: 28) {
                    if model.books.isEmpty {
                        Text("Deine Bücher erscheinen hier, sobald der Pala angesteckt ist.")
                            .font(Look.font(12.5, .regular))
                            .foregroundStyle(Look.quiet)
                    }
                    shelf("Bücher", model.books.filter { !isArticle($0) })
                    shelf("Artikel", model.books.filter(isArticle))
                }
                .padding(.leading, 32)
                .padding(.vertical, 24)
                .frame(maxWidth: .infinity, alignment: .leading)
            }
            VStack(spacing: 6) {
                PlanetView(planet: model.planetJSON)
                    .frame(width: PlanetView.size.width, height: PlanetView.size.height)
                    .accessibilityLabel("Leseplanet")
                Button { desk.sheet = .phone } label: { Label("Aufs iPhone", systemImage: "iphone") }
                    .buttonStyle(LookButton())
                    .help("Den Planeten als Widget auf dem iPhone zeigen")
            }
            .padding(.horizontal, 24)
        }
        .background(Color.white)
    }

    private func isArticle(_ book: ShelfBook) -> Bool { books.item(bookKey(book.file))?.article ?? book.article }

    @ViewBuilder
    private func shelf(_ title: String, _ list: [ShelfBook]) -> some View {
        if !list.isEmpty {
            VStack(alignment: .leading, spacing: 12) {
                HStack(alignment: .firstTextBaseline, spacing: 8) {
                    Text(title).font(Look.font(14, .semibold))
                    Text("\(list.count)").font(Look.font(11, .regular)).foregroundStyle(Look.quiet)
                }
                Flow(spacing: 14, lineSpacing: 14) {
                    ForEach(list) { book in
                        if let item = books.item(bookKey(book.file)) {
                            Button { desk.open(item) } label: {
                                BookCover(book: book, item: item, image: library.cover(item))
                            }
                            .buttonStyle(.plain)
                            .contextMenu { BookMenu(item: item) }
                            .help(item.title + (item.author.isEmpty ? "" : " – " + item.author))
                        }
                    }
                }
            }
        }
    }
}

/// A book on the shelf with its progress below.
struct BookCover: View {
    let book: ShelfBook
    let item: LibraryItem
    let image: NSImage?

    var body: some View {
        VStack(spacing: 0) {
            BookFace(title: item.title, key: item.id, article: item.article, quotes: item.quoteCount, image: image)
            ZStack { caption }   // keeps its height when there's nothing to say
                .padding(.top, 3)
                .frame(width: BookFace.width, height: 26)
        }
        .contentShape(Rectangle())
        .accessibilityElement(children: .ignore)
        .accessibilityLabel((item.article ? "Artikel: " : "") + item.title + (book.percent.map { ", \($0) Prozent gelesen" } ?? ""))
    }

    @ViewBuilder
    private var caption: some View {
        if book.finished {
            Image(systemName: "star.fill").font(.system(size: 10)).foregroundStyle(Color(hex: 0xf1990e))
        } else if let percent = book.percent {
            HStack(spacing: 5) {
                LookBar(value: Double(percent) / 100, track: Look.mint, fill: Look.ground).frame(width: 38, height: 4)
                Text("\(percent) %").font(Look.font(9.5)).foregroundStyle(Look.quiet).fixedSize()
            }
        }
    }
}

/// The real cover if there is one. Otherwise drawn like the buildings on the planet:
/// plain colours with an outline in a darker tone of the same colour.
struct BookFace: View {
    static let width: CGFloat = 80
    static let height: CGFloat = 108
    let title: String
    /// Decides on the colour
    let key: String
    let article: Bool
    let quotes: Int
    let image: NSImage?

    private struct Paint { let line, fill, text: Color }

    private static let paints = [
        Paint(line: Color(hex: 0x2e7659), fill: Color(hex: 0x499475), text: .white),
        Paint(line: Color(hex: 0x9b1c22), fill: Color(hex: 0xd83845), text: .white),
        Paint(line: Color(hex: 0x936e55), fill: Color(hex: 0xf8b382), text: Color(hex: 0x4d392a)),
        Paint(line: Color(hex: 0x3d5966), fill: Color(hex: 0x5e7f8f), text: .white),
        Paint(line: Color(hex: 0x130d39), fill: Color(hex: 0x433e68), text: .white)
    ]

    /// The same book always gets the same colour.
    private var paint: Paint {
        let sum = key.utf8.reduce(0) { ($0 &* 31 &+ Int($1)) & 0xFFFF }
        return Self.paints[sum % Self.paints.count]
    }

    var body: some View {
        if article { sheet } else if let image { photo(image) } else { cover }
    }

    private func photo(_ image: NSImage) -> some View {
        Image(nsImage: image)
            .resizable()
            .interpolation(.high)
            .aspectRatio(contentMode: .fit)
            .clipShape(RoundedRectangle(cornerRadius: 3))
            .overlay(RoundedRectangle(cornerRadius: 3).strokeBorder(Color.black.opacity(0.15), lineWidth: 0.5))
            .overlay(alignment: .bottomTrailing) {
                if quotes > 0 { count(Look.leaf).background(Capsule().fill(.white)).padding(3) }
            }
            .frame(width: Self.width, height: Self.height, alignment: .bottom)
    }

    private var cover: some View {
        VStack(spacing: 1.5) {
            Text(title)
                .font(Look.font(9, .semibold))
                .foregroundStyle(paint.text)
                .multilineTextAlignment(.leading)
                .lineLimit(6)
                .padding(.leading, 10)
                .padding(.trailing, 2)
                .padding(.top, 6)
                .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
                .background(paint.fill)
                .overlay(alignment: .leading) { paint.line.opacity(0.45).frame(width: 5) }
                .overlay(alignment: .bottomTrailing) { count(paint.text) }
            // The pages below the cover
            Color(hex: 0xfaf3e2).frame(height: 4).padding(.leading, 4)
        }
        .clipShape(RoundedRectangle(cornerRadius: 3))
        .padding(1.5)
        .background(RoundedRectangle(cornerRadius: 4.5).fill(paint.line))
        .frame(width: Self.width, height: Self.height)
    }

    private var sheet: some View {
        Text(title)
            .font(Look.font(8.5, .semibold))
            .foregroundStyle(Color(hex: 0x394447))
            .multilineTextAlignment(.leading)
            .lineLimit(5)
            .padding(.leading, 8)
            .padding(.trailing, 4)
            .padding(.top, 16)
            .frame(width: 74, height: 96, alignment: .topLeading)
            .background {
                Sheet().fill(.white)
                Sheet().stroke(Color(hex: 0x5e7f8f), style: StrokeStyle(lineWidth: 1.5, lineJoin: .round))
                Sheet(corner: true).fill(Color(hex: 0xc6e3f1))
                Sheet(corner: true).stroke(Color(hex: 0x5e7f8f), style: StrokeStyle(lineWidth: 1.5, lineJoin: .round))
            }
            .overlay(alignment: .bottomTrailing) { count(Color(hex: 0x5e7f8f)) }
    }

    @ViewBuilder
    private func count(_ color: Color) -> some View {
        if quotes > 0 {
            HStack(alignment: .firstTextBaseline, spacing: 3) {
                Image(systemName: "quote.opening").font(.system(size: 7, weight: .bold))
                Text("\(quotes)").font(Look.font(9, .semibold))
            }
            .foregroundStyle(color)
            .padding(5)
        }
    }
}

/// For the right mouse button on a book.
struct BookMenu: View {
    @EnvironmentObject var desk: Desk
    @EnvironmentObject var store: QuoteStore
    let item: LibraryItem

    var body: some View {
        Button("Zitate zeigen") { desk.open(item) }
        Button("Bearbeiten …") { desk.sheet = .edit(item) }
        Button("Zusammenführen …") { desk.sheet = .merge(item) }
        if let notes = item.notes.first { Button("Notizen im Finder zeigen") { store.revealInFinder(notes) } }
    }
}

/// A sheet of paper with a folded corner, or just the corner.
private struct Sheet: Shape {
    var corner = false

    func path(in rect: CGRect) -> Path {
        let r = rect.insetBy(dx: 0.75, dy: 0.75), fold: CGFloat = 13
        return Path { p in
            if corner {
                p.addLines([CGPoint(x: r.maxX - fold, y: r.minY), CGPoint(x: r.maxX - fold, y: r.minY + fold), CGPoint(x: r.maxX, y: r.minY + fold)])
            } else {
                p.addLines([r.origin, CGPoint(x: r.maxX - fold, y: r.minY), CGPoint(x: r.maxX, y: r.minY + fold),
                            CGPoint(x: r.maxX, y: r.maxY), CGPoint(x: r.minX, y: r.maxY)])
            }
            p.closeSubpath()
        }
    }
}
