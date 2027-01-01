import SwiftUI
import XCTest
@testable import PalaSync

final class MainWindowTests: XCTestCase {
    private let json = """
    [{"name": "Ausgelesen.txt", "permille": 1000}, {"name": "Alte_Firmware.txt", "permille": null},
     {"name": "Der_Steppenwolf.txt", "permille": 420}, {"name": "Feelgood Productivity.txt", "permille": 80},
     {"name": "Die Gründe für Freiburgs Erfolgsserie.txt", "permille": 550, "article": true},
     {"name": "Neu.txt", "permille": 0}, {"name": "Social-Media-Slang - Unsere verrottete, sloppifizierte Welt.txt", "permille": 0, "article": true}, {"name": "Walden.txt", "permille": 767}]
    """

    func testShelfOrder() {
        let books = ShelfBook.parse(json)
        XCTAssertEqual(books.map(\.percent), [76, 42, 8, nil, 0, 100, 55, 0])
        XCTAssertEqual(books.map(\.article), [false, false, false, false, false, false, true, true])
        XCTAssertEqual(books[1].title, "Der Steppenwolf")
        XCTAssertEqual(books[7].title, "Social Media Slang - Unsere verrottete, sloppifizierte Welt")
        XCTAssertEqual(ShelfBook.parse(nil), [])
    }

    func testTitlesHaveSpaces() {
        XCTAssertEqual(SyncModel.prettyName("Und-etliches-fiel-auf-den-Fels.txt"), "Und etliches fiel auf den Fels")
        XCTAssertEqual(SyncModel.prettyTitle("Tech-CEOs - Die_Tech-Bros-"), "Tech CEOs - Die Tech Bros-")
    }

    /// Draws the window with example books. PALA_PICTURES: folder for the pictures.
    @MainActor
    func testWindowDraws() async throws {
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: folder) }
        try """
        # 📝 Zitate: Der Steppenwolf
        **Quelle:** `Der_Steppenwolf.txt`

        > "Ein Beispielzitat, das zeigt, wie eine gespeicherte Seite im Fenster aussieht."
        *(Seite 12)*

        Meine Notiz dazu, **wichtig**.

        > "Ein zweites Zitat."
        *(Seiten 40–41)*
        """.write(to: folder.appendingPathComponent("Note_Der_Steppenwolf.md"), atomically: true, encoding: .utf8)
        try """
        # 📝 Zitate: Faust
        **Quelle:** `Faust.txt`

        > "Ein altes Zitat aus einem Buch, das nicht mehr auf dem Pala ist."
        *(Seite 4)*
        """.write(to: folder.appendingPathComponent("Note_Faust.md"), atomically: true, encoding: .utf8)
        try """
        # 📝 Zitate: Faust Goethe
        **Quelle:** `Faust Goethe.txt`

        > "Ein Zitat aus dem doppelten Exemplar."
        *(Seite 51)*
        """.write(to: folder.appendingPathComponent("Note_Faust Goethe.md"), atomically: true, encoding: .utf8)

        if ProcessInfo.processInfo.environment["PALA_FONTS_DIR"] != nil {
            XCTAssertTrue(Look.fontsRegistered)
            XCTAssertNotNil(NSFont(name: "Poppins-SemiBold", size: 12))
        }
        let model = SyncModel()
        model.books = ShelfBook.parse(json)
        model.planetJSON = """
        {"worlds": [0], "last": 0, "finds": 0, "sites": [
         {"title": "Der kleine Prinz", "permille": 1000, "building": 0, "stage": 5, "green": [3, 5, 0, 1], "damage": 0, "finds": [0]},
         {"title": "Momo", "permille": 1000, "building": 22, "stage": 5, "green": [5, 0, 2, 0], "damage": 0, "finds": [7]},
         {"title": "Der Steppenwolf", "permille": 420, "building": 4, "stage": 2, "green": [0, 2, null, 2], "damage": 0, "finds": []}]}
        """
        model.lastSummary = "Zuletzt 31.12. 16:56: 4 neue Zitate"
        model.sourceFolder = URL(fileURLWithPath: "/tmp/books-articles")
        model.quoteStore.notesFolder = folder
        XCTAssertEqual(model.quoteStore.books.count, 3)
        try Self.history.write(to: folder.appendingPathComponent(".pala_history.json"), atomically: true, encoding: .utf8)
        model.library.searchCovers = false
        model.library.folder = folder
        // Real covers if there is a network
        let covers = folder.appendingPathComponent(".pala_covers")
        try FileManager.default.createDirectory(at: covers, withIntermediateDirectories: true)
        if ProcessInfo.processInfo.environment["PALA_PICTURES"] != nil {
            for title in ["Der Steppenwolf", "Feelgood Productivity", "Walden", "Momo", "Faust", "Die Verwandlung", "Gibt es dieses Buch wirklich nicht"] {
                do {
                    let found = try await CoverSearch.find(WantedBook(key: bookKey(title), title: title))
                    print("COVER \(title): \(found?.cover?.count ?? 0) Bytes, \(found?.author ?? "-")")
                    try found?.cover?.write(to: covers.appendingPathComponent("\(bookKey(title)).jpg"))
                } catch { print("COVER \(title): \(error)") }
            }
        }
        model.library.reload()
        func desk(_ area: Desk.Area, _ book: String? = nil) -> Desk {
            let desk = Desk()
            desk.area = area
            desk.book = book
            return desk
        }
        let books = model.bookcase
        try await picture(MainView(desk: desk(.pala)), model, "1-pala", seconds: 6)
        try await picture(ReadView(books: books, period: .year(2026)), model, "2-gelesen")
        try await picture(ReadView(books: books, period: .all), model, "3-alle")
        try await picture(ReadView(books: books, period: .all, byAuthor: true), model, "4-autor")
        try await picture(MainView(desk: desk(.quotes, "faust")), model, "5-zitate")
        let faust = try XCTUnwrap(books.item("faust"))
        try await picture(EditBookView(item: faust, books: books), model, "6-bearbeiten")
        model.library.searchCovers = ProcessInfo.processInfo.environment["PALA_PICTURES"] != nil
        try await picture(EditBookView(item: faust, books: books, choosing: true), model, "7-titelbild", seconds: 12)
        model.library.searchCovers = false
        try await picture(MergeView(item: faust, books: books, selected: "faustgoethe"), model, "8-zusammen")
        try await picture(ImportView(), model, "9-import")
        let list = [GoodreadsBook(title: "Faust", author: "Johann Wolfgang von Goethe"), GoodreadsBook(title: "Siddhartha", author: "Hermann Hesse", finished: "2019-04-01")]
        try await picture(ImportView(found: list, fileName: "goodreads_library_export.csv"), model, "9-import2")
        let defaults = try XCTUnwrap(UserDefaults(suiteName: "PhoneViewTest"))
        defer { defaults.removePersistentDomain(forName: "PhoneViewTest") }
        let phone = PhoneWidget(defaults: defaults)
        phone.use(folder)
        phone.link = "https://example.com/leseplanet.json"
        try await picture(PhoneView(phone: phone), model, "11-iphone")
        let empty = Instapaper(defaults: defaults)
        try await picture(ArticleView(browser: ArticleBrowser(), list: empty), model, "12-artikel")
        defaults.set("https://example.com/rss", forKey: "instapaperLink")
        let joined = Instapaper(defaults: defaults)
        joined.entries = ["www.zeit.de/a", "www.theverge.com/b", "www.11freunde.de/c"].enumerated().map {
            Instapaper.Entry(url: URL(string: "https://" + $1)!, title: "Beispielartikel \($0 + 1)")
        }
        joined.state.trouble["theverge.com/b"] = .locked
        try await picture(ArticleView(browser: ArticleBrowser(), list: joined), model, "13-instapaper")
        try await picture(ArticleStrip(list: joined), model, "14-hinweis")
    }

    private static let history = """
    {"synced": true, "info": {"momo": {"author": "Michael Ende"}, "dieunendlichegeschichte": {"author": "Michael Ende", "pages": 480},
      "faust": {"author": "Johann Wolfgang von Goethe"}, "dieverwandlung": {"author": "Franz Kafka"}}, "books": [
     {"name": "Die unendliche Geschichte", "finished": "2019-07-04", "article": false, "bytes": null},
     {"name": "Momo.txt", "finished": "2026-01-18", "article": false, "bytes": 420000},
     {"name": "Faust.txt", "finished": "2026-03-02", "article": false, "bytes": 210000},
     {"name": "Die Verwandlung.epub", "finished": "2026-03-21", "article": false, "bytes": 130000},
     {"name": "Ein langer Artikel.txt", "finished": "2026-05-04", "article": true, "bytes": 12000},
     {"name": "Ausgelesen.txt", "finished": "2026-11-12", "article": false, "bytes": 380000},
     {"name": "Früher.txt", "finished": null, "article": false, "bytes": null},
     {"name": "Weg.txt", "finished": "2026-02-02", "article": false, "bytes": 1, "hidden": true}]}
    """

    @MainActor
    private func picture(_ content: some View, _ model: SyncModel, _ name: String, seconds: Double = 2.5) async throws {
        let view = NSHostingView(rootView: content.background(Color.white).foregroundStyle(Look.text).tint(Look.ground)
            .environmentObject(Desk()).environmentObject(model)
            .environmentObject(model.quoteStore).environmentObject(model.library))
        let small = view.fittingSize   // sheets have their own size
        let size = small.width > 0 && small.width < 600 ? small : NSSize(width: 1000, height: 760)
        let window = NSWindow(contentRect: NSRect(origin: .zero, size: size),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.isReleasedWhenClosed = false
        window.appearance = NSAppearance(named: .aqua)
        window.contentView = view
        window.orderFrontRegardless()
        // Not RunLoop.run: in an async test that keeps web pages and tasks from going on
        try await Task.sleep(nanoseconds: UInt64(seconds * 1_000_000_000))
        let bitmap = try XCTUnwrap(view.bitmapImageRepForCachingDisplay(in: view.bounds))
        view.cacheDisplay(in: view.bounds, to: bitmap)
        XCTAssertNotNil(bitmap.representation(using: .jpeg, properties: [:]))
        if let folder = ProcessInfo.processInfo.environment["PALA_PICTURES"] {
            // The planet is a web page: only a picture of the screen shows it
            let capture = Process()
            capture.executableURL = URL(fileURLWithPath: "/usr/sbin/screencapture")
            capture.arguments = ["-x", "-o", "-t", "jpg", "-l", "\(window.windowNumber)", "\(folder)/\(name).jpg"]
            try capture.run()
            capture.waitUntilExit()
        }
        window.close()
    }
}
