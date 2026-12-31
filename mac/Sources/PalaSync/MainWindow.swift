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
            Divider()
            settings
        }
        .frame(minWidth: 860, minHeight: 600)
    }

    private var header: some View {
        HStack(spacing: 12) {
            Circle()
                .fill(model.lastFailed ? Color.orange : model.deviceConnected ? Color.green : Color.secondary.opacity(0.4))
                .frame(width: 9, height: 9)
            VStack(alignment: .leading, spacing: 2) {
                Text(model.statusLine).font(.headline).lineLimit(1)
                if model.isSyncing {
                    ProgressView(value: model.progress ?? 0).frame(width: 260)
                } else if let summary = model.lastSummary {
                    Text(summary).font(.subheadline).foregroundStyle(.secondary).lineLimit(1)
                }
            }
            Spacer()
            Button("Protokoll") { LogWindow.show(model: model) }
            Button("Leseplanet") {
                PlanetWindow.shared.show(model: model, automatic: false)
                model.fetchPlanet()
            }
            Button("Synchronisieren") { model.startSync() }
                .buttonStyle(.borderedProminent)
                .disabled(model.isSyncing)
        }
        .padding(.horizontal, 20)
        .padding(.vertical, 14)
    }

    private var settings: some View {
        HStack(spacing: 18) {
            Toggle("Automatisch beim Anstecken", isOn: $model.autoSync)
            Toggle("Planet beim Anstecken", isOn: $model.showPlanetOnConnect)
            Toggle("Beim Anmelden starten", isOn: Binding(
                get: { model.launchAtLogin },
                set: { model.setLaunchAtLogin($0) }
            ))
            Spacer()
            Button { model.chooseFolder() } label: {
                Label(model.sourceFolder?.lastPathComponent ?? "Ordner wählen …", systemImage: "folder")
            }
            .help(model.sourceFolder?.path ?? "Sync-Ordner wählen")
        }
        .font(.callout)
        .lineLimit(1)
        .padding(.horizontal, 20)
        .padding(.vertical, 10)
    }
}

/// The books on the Pala, standing on a board, and the articles as sheets next to them.
struct ShelfView: View {
    let books: [ShelfBook]
    let notes: [BookNotes]
    let open: (BookNotes) -> Void

    private var firstArticle: Int? { books.first { $0.article }?.id }

    var body: some View {
        Group {
            if books.isEmpty {
                Text("Deine Bücher erscheinen hier, sobald der Pala angesteckt ist.")
                    .foregroundStyle(.secondary)
                    .frame(maxWidth: .infinity)
                    .frame(height: 130)
            } else {
                ScrollView(.horizontal) {
                    HStack(alignment: .bottom, spacing: 18) {
                        ForEach(books) { book in
                            let note = notes.first { $0.source == book.file }
                            Button { if let note { open(note) } } label: {
                                BookCover(book: book, quotes: note?.quotes.count ?? 0)
                            }
                            .buttonStyle(.plain)
                            .help((book.article ? "Artikel: " : "") + book.title + (note == nil ? "" : " – Zitate zeigen"))
                            // A gap between the books and the articles
                            .padding(.leading, book.id == firstArticle && books.first?.article == false ? 26 : 0)
                        }
                    }
                    .padding(.horizontal, 24)
                    .padding(.top, 14)
                }
            }
        }
        .background(alignment: .bottom) {
            // The board, with the line for the percentages below it
            Rectangle()
                .fill(Color(red: 0.72, green: 0.56, blue: 0.42))
                .frame(height: 7)
                .shadow(color: .black.opacity(0.18), radius: 3, y: 2)
                .padding(.bottom, books.isEmpty ? 0 : BookCover.captionHeight - 7)
        }
        .background(Color.primary.opacity(0.03))
    }
}

struct BookCover: View {
    static let captionHeight: CGFloat = 36
    let book: ShelfBook
    let quotes: Int

    /// Calm tones that go with the planet
    private static let colors: [Color] = [
        Color(red: 0.29, green: 0.58, blue: 0.46), Color(red: 0.35, green: 0.50, blue: 0.62),
        Color(red: 0.70, green: 0.42, blue: 0.36), Color(red: 0.62, green: 0.52, blue: 0.33),
        Color(red: 0.47, green: 0.42, blue: 0.58), Color(red: 0.31, green: 0.45, blue: 0.40)
    ]

    /// The same book always gets the same colour.
    private var color: Color {
        let sum = book.file.utf8.reduce(0) { ($0 &* 31 &+ Int($1)) & 0xFFFF }
        return Self.colors[sum % Self.colors.count]
    }

    var body: some View {
        VStack(spacing: 0) {
            if book.article { sheet } else { cover }
            ZStack { caption }   // keeps its height when there's nothing to say
                .padding(.top, 9)
                .frame(width: 92, height: Self.captionHeight)
        }
        .contentShape(Rectangle())
        .accessibilityElement(children: .ignore)
        .accessibilityLabel((book.article ? "Artikel: " : "") + book.title + (book.percent.map { ", \($0) Prozent gelesen" } ?? ""))
    }

    private var cover: some View {
        Text(book.title)
            .font(.system(size: 11, weight: .medium, design: .serif))
            .foregroundStyle(.white)
            .multilineTextAlignment(.leading)
            .lineLimit(6)
            .padding(.leading, 14)
            .padding(.trailing, 4)
            .padding(.top, 8)
            .frame(width: 92, height: 124, alignment: .topLeading)
            .background(color)
            .overlay(alignment: .leading) { Color.black.opacity(0.14).frame(width: 6) }
            .overlay(alignment: .bottomTrailing) {
                if quotes > 0 {
                    count.foregroundStyle(.white.opacity(0.85))
                }
            }
            .clipShape(RoundedRectangle(cornerRadius: 3))
            .shadow(color: .black.opacity(0.2), radius: 2, x: 1)
    }

    private var sheet: some View {
        Text(book.title)
            .font(.system(size: 10.5, design: .serif))
            .foregroundStyle(Color(white: 0.2))
            .multilineTextAlignment(.leading)
            .lineLimit(5)
            .padding(.leading, 8)
            .padding(.trailing, 4)
            .padding(.top, 16)
            .frame(width: 80, height: 104, alignment: .topLeading)
            .background(Color(white: 0.99))
            .overlay(alignment: .bottomLeading) {
                VStack(alignment: .leading, spacing: 4) {
                    ForEach([38, 26], id: \.self) { Color(white: 0.8).frame(width: $0, height: 1.5) }
                }
                .padding(8)
            }
            .overlay(alignment: .bottomTrailing) {
                if quotes > 0 { count.foregroundStyle(Color(white: 0.45)) }
            }
            .clipShape(Sheet())
            .overlay(alignment: .topTrailing) {
                // The corner that is folded over
                Path { $0.addLines([.zero, CGPoint(x: 0, y: Sheet.fold), CGPoint(x: Sheet.fold, y: Sheet.fold)]) }
                    .fill(Color(white: 0.82))
                    .frame(width: Sheet.fold, height: Sheet.fold)
            }
            .shadow(color: .black.opacity(0.25), radius: 2, x: 1)
    }

    private var count: some View {
        Label("\(quotes)", systemImage: "quote.opening")
            .font(.system(size: 10, weight: .semibold))
            .padding(6)
    }

    @ViewBuilder
    private var caption: some View {
        if book.finished {
            Label("Gelesen", systemImage: "checkmark").font(.caption).foregroundStyle(.secondary)
        } else if let percent = book.percent {
            HStack(spacing: 6) {
                Capsule().fill(Color.primary.opacity(0.12))
                    .overlay(alignment: .leading) {
                        Capsule().fill(Color(red: 0.29, green: 0.58, blue: 0.46)).frame(width: 52 * CGFloat(percent) / 100)
                    }
                    .frame(width: 52, height: 4)
                Text("\(percent) %").font(.caption).monospacedDigit().foregroundStyle(.secondary).fixedSize()
            }
        }
    }
}

/// A sheet of paper with the top right corner missing.
private struct Sheet: Shape {
    static let fold: CGFloat = 14

    func path(in r: CGRect) -> Path {
        Path {
            $0.addLines([r.origin, CGPoint(x: r.maxX - Self.fold, y: r.minY), CGPoint(x: r.maxX, y: r.minY + Self.fold),
                         CGPoint(x: r.maxX, y: r.maxY), CGPoint(x: r.minX, y: r.maxY)])
            $0.closeSubpath()
        }
    }
}
