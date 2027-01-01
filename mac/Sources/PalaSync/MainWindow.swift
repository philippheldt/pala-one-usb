import SwiftUI
import AppKit

/// Everything in one window: the shelf, the reading planet, the quotes, sync and settings.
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

struct MainView: View {
    @EnvironmentObject var model: SyncModel
    @EnvironmentObject var store: QuoteStore
    @EnvironmentObject var library: Library
    /// Key of a book, or "year:2026"
    @State var selection: String?
    @State private var search = ""

    var body: some View {
        VStack(spacing: 0) {
            header
            HStack(alignment: .bottom, spacing: 0) {
                ShelfView(books: model.books, notes: store.books) { note in
                    search = ""
                    selection = note.key
                }
                PlanetView(planet: model.planetJSON)
                    .frame(width: PlanetView.size.width, height: PlanetView.size.height)
                    .padding(.trailing, 8)
                    .accessibilityLabel("Leseplanet")
            }
            .background(Color.white)
            QuotesView(selection: $selection, search: $search)
            settings
        }
        .frame(minWidth: 820, minHeight: 540)
        .background(Look.page)
        .foregroundStyle(Look.text)
        .tint(Look.ground)
    }

    private var header: some View {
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
            Spacer()
            Button("Protokoll") { LogWindow.show(model: model) }
            Button("Synchronisieren") { model.startSync() }
                .buttonStyle(LookButton(main: true))
                .disabled(model.isSyncing)
        }
        .buttonStyle(LookButton())
        .padding(.horizontal, 20)
        .padding(.vertical, 8)
        .background(Color.white)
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
                .help("Sucht fehlende Titelbilder bei Apple Books und Open Library. Dafür wird nur der Buchtitel gesendet.")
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

/// The books on the Pala, and the articles as sheets next to them.
struct ShelfView: View {
    @EnvironmentObject var library: Library
    let books: [ShelfBook]
    let notes: [BookNotes]
    let open: (BookNotes) -> Void

    var body: some View {
        Group {
            if books.isEmpty {
                Text("Deine Bücher erscheinen hier, sobald der Pala angesteckt ist.")
                    .font(Look.font(12.5, .regular))
                    .foregroundStyle(Look.quiet)
                    .frame(maxWidth: .infinity)
                    .frame(height: PlanetView.size.height)
            } else {
                ScrollView(.horizontal) {
                    HStack(alignment: .bottom, spacing: 12) {
                        group(books.filter { !$0.article })
                        if books.contains(where: \.article) && books.contains(where: { !$0.article }) {
                            Spacer().frame(width: 12)
                        }
                        group(books.filter(\.article))
                    }
                    .padding(.horizontal, 20)
                    .padding(.top, 14)
                    .padding(.bottom, 8)
                }
            }
        }
        .frame(maxWidth: .infinity)
    }

    private func group(_ books: [ShelfBook]) -> some View {
        ForEach(books) { book in
            let note = notes.first { $0.key == bookKey(book.file) }
            Button { if let note { open(note) } } label: {
                BookCover(book: book, quotes: note?.quotes.count ?? 0, image: library.covers[bookKey(book.file)])
            }
            .buttonStyle(.plain)
            .contextMenu { if !book.article { CoverMenu(name: book.file) } }
            .help((book.article ? "Artikel: " : "") + book.title + (note == nil ? "" : " – Zitate zeigen"))
        }
    }
}

/// A book on the shelf with its progress below.
struct BookCover: View {
    let book: ShelfBook
    let quotes: Int
    let image: NSImage?

    var body: some View {
        VStack(spacing: 0) {
            BookFace(file: book.file, article: book.article, quotes: quotes, image: image)
            ZStack { caption }   // keeps its height when there's nothing to say
                .padding(.top, 3)
                .frame(width: BookFace.width, height: 26)
        }
        .contentShape(Rectangle())
        .accessibilityElement(children: .ignore)
        .accessibilityLabel((book.article ? "Artikel: " : "") + book.title + (book.percent.map { ", \($0) Prozent gelesen" } ?? ""))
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
    let file: String
    let article: Bool
    let quotes: Int
    let image: NSImage?

    private var title: String { SyncModel.prettyName(file) }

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
        let sum = file.utf8.reduce(0) { ($0 &* 31 &+ Int($1)) & 0xFFFF }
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
struct CoverMenu: View {
    @EnvironmentObject var library: Library
    let name: String

    var body: some View {
        Button("Titelbild wählen …") { library.chooseCover(name) }
        if library.covers[bookKey(name)] != nil {
            Button("Titelbild entfernen") { library.removeCover(name) }
        }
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
