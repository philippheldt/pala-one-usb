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

    var title: String { SyncModel.prettyName(file) }
    var percent: Int? { permille.map { $0 / 10 } }
    var finished: Bool { (permille ?? 0) >= 1000 }

    /// Books being read first, then unread ones, finished ones at the end.
    static func parse(_ json: String?) -> [ShelfBook] {
        guard let data = json?.data(using: .utf8),
              let list = try? JSONSerialization.jsonObject(with: data) as? [[String: Any]] else { return [] }
        let books = list.enumerated().compactMap { index, item -> ShelfBook? in
            guard let name = item["name"] as? String else { return nil }
            return ShelfBook(id: index, file: name, permille: item["permille"] as? Int)
        }
        func rank(_ b: ShelfBook) -> Int { b.finished ? -1 : (b.permille ?? 0) }
        return books.sorted {
            rank($0) != rank($1) ? rank($0) > rank($1)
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

/// The books on the Pala, standing on a board.
struct ShelfView: View {
    let books: [ShelfBook]
    let notes: [BookNotes]
    let open: (BookNotes) -> Void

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
                            .help(note == nil ? book.title : "\(book.title) – Zitate zeigen")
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
                        Label("\(quotes)", systemImage: "quote.opening")
                            .font(.system(size: 10, weight: .semibold))
                            .foregroundStyle(.white.opacity(0.85))
                            .padding(6)
                    }
                }
                .clipShape(RoundedRectangle(cornerRadius: 3))
                .shadow(color: .black.opacity(0.2), radius: 2, x: 1)
            ZStack { caption }   // keeps its height when there's nothing to say
                .padding(.top, 9)
                .frame(width: 92, height: Self.captionHeight)
        }
        .contentShape(Rectangle())
        .accessibilityElement(children: .ignore)
        .accessibilityLabel(book.percent.map { "\(book.title), \($0) Prozent gelesen" } ?? book.title)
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
