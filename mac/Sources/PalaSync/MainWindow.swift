import SwiftUI
import AppKit

/// Everything in one window: the shelf, the quotes, sync and settings.
/// Managed with AppKit so it stays closed when macOS starts the app at login.
enum MainWindow {
    private static var window: NSWindow?

    static func show(model: SyncModel) {
        model.quoteStore.reload()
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
            w.contentView = NSHostingView(rootView: MainView().environmentObject(model).environmentObject(model.quoteStore))
            w.setFrameAutosaveName("PalaHauptfenster")
            if !w.setFrameUsingName("PalaHauptfenster") { w.center() }
            window = w
            model.quoteStore.isShown = { [weak w] in w?.isVisible ?? false }
        }
        NSApp.activate(ignoringOtherApps: true)
        window?.makeKeyAndOrderFront(nil)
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
                              article: item["article"] as? Bool ?? false)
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
    @State private var selection: URL?
    @State private var search = ""

    var body: some View {
        VStack(spacing: 0) {
            header
            ShelfView(books: model.books, notes: store.books) { note in
                search = ""
                selection = note.url
            }
            QuotesView(selection: $selection, search: $search)
            settings
        }
        .frame(minWidth: 900, minHeight: 620)
        .background(Look.page)
        .foregroundStyle(Look.text)
        .tint(Look.ground)
    }

    private var header: some View {
        HStack(spacing: 10) {
            Circle()
                .fill(model.lastFailed ? Look.red : model.deviceConnected ? Look.green : Color(hex: 0xcfd8d4))
                .frame(width: 12, height: 12)
                .padding(.trailing, 4)
            VStack(alignment: .leading, spacing: 3) {
                Text(model.statusLine).font(Look.font(16, .bold)).foregroundStyle(Look.leaf).lineLimit(1)
                if model.isSyncing {
                    LookBar(value: model.progress ?? 0).frame(width: 280, height: 8).padding(.vertical, 4)
                } else if let summary = model.lastSummary {
                    Text(summary).font(Look.font(12, .regular)).foregroundStyle(Look.quiet).lineLimit(1)
                }
            }
            Spacer()
            Button("Protokoll") { LogWindow.show(model: model) }
            Button("Leseplanet") {
                PlanetWindow.shared.show(model: model, automatic: false)
                model.fetchPlanet()
            }
            Button("Synchronisieren") { model.startSync() }
                .buttonStyle(LookButton(main: true))
                .disabled(model.isSyncing)
        }
        .buttonStyle(LookButton())
        .padding(.horizontal, 24)
        .padding(.vertical, 14)
        .background(Color.white)
    }

    private var settings: some View {
        HStack(spacing: 20) {
            Toggle("Automatisch beim Anstecken", isOn: $model.autoSync)
            Toggle("Planet beim Anstecken", isOn: $model.showPlanetOnConnect)
            Toggle("Beim Anmelden starten", isOn: Binding(
                get: { model.launchAtLogin },
                set: { model.setLaunchAtLogin($0) }
            ))
            Spacer()
            Button { model.chooseFolder() } label: {
                Label(model.sourceFolder?.lastPathComponent ?? "Ordner wählen …", systemImage: "folder.fill")
            }
            .buttonStyle(LookButton())
            .help(model.sourceFolder?.path ?? "Sync-Ordner wählen")
        }
        .toggleStyle(LookSwitch())
        .lineLimit(1)
        .padding(.horizontal, 24)
        .padding(.vertical, 10)
        .background(Color.white)
    }
}

/// The books on the Pala, standing on the ground of a planet, and the articles as
/// sheets next to them.
struct ShelfView: View {
    let books: [ShelfBook]
    let notes: [BookNotes]
    let open: (BookNotes) -> Void

    var body: some View {
        Group {
            if books.isEmpty {
                HStack(alignment: .bottom, spacing: 14) {
                    Look.plant("pi2").frame(width: 64, height: 64)
                    Text("Deine Bücher erscheinen hier, sobald der Pala angesteckt ist.")
                        .font(Look.font(14))
                        .foregroundStyle(Look.leaf)
                        .padding(.bottom, 26)
                    Look.plant("ma4").frame(width: 64, height: 64)
                }
                .padding(.bottom, BookCover.captionHeight - 2)
                .frame(maxWidth: .infinity)
                .frame(height: 170, alignment: .bottom)
                .background(alignment: .bottom) { ground }
            } else {
                ScrollView(.horizontal) {
                    HStack(alignment: .bottom, spacing: 16) {
                        group(books.filter { !$0.article })
                        plants("ma4", "ro1")
                        if books.contains(where: \.article) {
                            group(books.filter(\.article))
                            plants("pi2", "bu1")
                        }
                    }
                    .padding(.horizontal, 24)
                    .padding(.top, 20)
                    // Scrolls along, so that a scroll bar lies below it. Wider than any window.
                    .background(alignment: .bottom) { ground.padding(.horizontal, -4000) }
                }
            }
        }
        .background(Look.sky)
    }

    private var ground: some View {
        VStack(spacing: 0) {
            Look.forest.frame(height: 5)
            Look.ground
        }
        .frame(height: BookCover.captionHeight)
    }

    private func group(_ books: [ShelfBook]) -> some View {
        ForEach(books) { book in
            let note = notes.first { $0.source == book.file }
            Button { if let note { open(note) } } label: {
                BookCover(book: book, quotes: note?.quotes.count ?? 0)
            }
            .buttonStyle(.plain)
            .help((book.article ? "Artikel: " : "") + book.title + (note == nil ? "" : " – Zitate zeigen"))
        }
    }

    private func plants(_ tree: String, _ bush: String) -> some View {
        HStack(alignment: .bottom, spacing: -22) {
            Look.plant(tree).frame(width: 74, height: 74)
            Look.plant(bush).frame(width: 42, height: 42)
        }
        // The pictures have some empty space below the plant
        .padding(.bottom, BookCover.captionHeight - 7)
    }
}

/// Drawn like the buildings on the planet: plain colours with a thick outline in a
/// darker tone of the same colour.
struct BookCover: View {
    static let captionHeight: CGFloat = 38
    let book: ShelfBook
    let quotes: Int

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
        let sum = book.file.utf8.reduce(0) { ($0 &* 31 &+ Int($1)) & 0xFFFF }
        return Self.paints[sum % Self.paints.count]
    }

    var body: some View {
        VStack(spacing: 0) {
            if book.article { sheet } else { cover }
            ZStack { caption }   // keeps its height when there's nothing to say
                .padding(.top, 5)
                .frame(width: 100, height: Self.captionHeight)
        }
        .contentShape(Rectangle())
        .accessibilityElement(children: .ignore)
        .accessibilityLabel((book.article ? "Artikel: " : "") + book.title + (book.percent.map { ", \($0) Prozent gelesen" } ?? ""))
    }

    private var cover: some View {
        VStack(spacing: 4) {
            Text(book.title)
                .font(Look.font(10.5, .semibold))
                .foregroundStyle(paint.text)
                .multilineTextAlignment(.leading)
                .lineLimit(6)
                .padding(.leading, 16)
                .padding(.trailing, 4)
                .padding(.top, 8)
                .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
                .background(paint.fill)
                .overlay(alignment: .leading) { paint.line.opacity(0.45).frame(width: 9) }
                .overlay(alignment: .bottomTrailing) { count(paint.text) }
            // The pages below the cover
            Color(hex: 0xfaf3e2).frame(height: 7).padding(.leading, 6)
        }
        .clipShape(RoundedRectangle(cornerRadius: 5))
        .padding(4)
        .background(RoundedRectangle(cornerRadius: 9).fill(paint.line))
        .frame(width: 100, height: 134)
    }

    private var sheet: some View {
        Text(book.title)
            .font(Look.font(10, .semibold))
            .foregroundStyle(Color(hex: 0x394447))
            .multilineTextAlignment(.leading)
            .lineLimit(5)
            .padding(.leading, 11)
            .padding(.trailing, 7)
            .padding(.top, 21)
            .frame(width: 88, height: 116, alignment: .topLeading)
            .background {
                Sheet().fill(.white)
                Sheet().stroke(Color(hex: 0x5e7f8f), style: StrokeStyle(lineWidth: 4, lineJoin: .round))
                Sheet(corner: true).fill(Color(hex: 0xc6e3f1))
                Sheet(corner: true).stroke(Color(hex: 0x5e7f8f), style: StrokeStyle(lineWidth: 4, lineJoin: .round))
            }
            .overlay(alignment: .bottomTrailing) { count(Color(hex: 0x5e7f8f)) }
    }

    @ViewBuilder
    private func count(_ color: Color) -> some View {
        if quotes > 0 {
            HStack(alignment: .firstTextBaseline, spacing: 3) {
                Image(systemName: "quote.opening").font(.system(size: 9, weight: .bold))
                Text("\(quotes)").font(Look.number(13))
            }
            .foregroundStyle(color)
            .padding(7)
        }
    }

    @ViewBuilder
    private var caption: some View {
        if book.finished {
            Image(systemName: "star.fill").font(.system(size: 14)).foregroundStyle(Look.yellow)
        } else if let percent = book.percent {
            HStack(spacing: 6) {
                LookBar(value: Double(percent) / 100, track: Look.forest, fill: Look.yellow).frame(width: 50, height: 8)
                Text("\(percent) %").font(Look.number(13)).foregroundStyle(.white).fixedSize().offset(y: 1)
            }
        }
    }
}

/// A sheet of paper with a folded corner, or just the corner.
private struct Sheet: Shape {
    var corner = false

    func path(in rect: CGRect) -> Path {
        let r = rect.insetBy(dx: 2, dy: 2), fold: CGFloat = 17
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
