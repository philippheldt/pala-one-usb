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

    /// Draws the window with example books. PALA_PICTURE: where to keep the picture.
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
        XCTAssertEqual(model.quoteStore.books.count, 1)
        try Self.history.write(to: folder.appendingPathComponent(".pala_history.json"), atomically: true, encoding: .utf8)
        model.library.searchCovers = false
        model.library.folder = folder
        // Real covers if there is a network
        let covers = folder.appendingPathComponent(".pala_covers")
        try FileManager.default.createDirectory(at: covers, withIntermediateDirectories: true)
        if ProcessInfo.processInfo.environment["PALA_PICTURE"] != nil {
            for title in ["Der Steppenwolf", "Feelgood Productivity", "Walden", "Momo", "Faust", "Die Verwandlung", "Gibt es dieses Buch wirklich nicht"] {
                do {
                    let data = try await CoverSearch.find(title)
                    print("COVER \(title): \(data?.count ?? 0) Bytes")
                    try data?.write(to: covers.appendingPathComponent("\(bookKey(title)).jpg"))
                } catch { print("COVER \(title): \(error)") }
            }
        }
        model.library.reload()
        try picture(MainView(), model, "PALA_PICTURE")
        try picture(MainView(selection: "year:2026"), model, "PALA_YEAR_PICTURE")
    }

    private static let history = """
    {"seen": {"x": 1}, "books": [
     {"name": "Momo.txt", "finished": "2026-01-18", "article": false, "bytes": 420000},
     {"name": "Faust.txt", "finished": "2026-03-02", "article": false, "bytes": 210000},
     {"name": "Die Verwandlung.epub", "finished": "2026-03-21", "article": false, "bytes": 130000},
     {"name": "Ein langer Artikel.txt", "finished": "2026-05-04", "article": true, "bytes": 12000},
     {"name": "Ausgelesen.txt", "finished": "2026-11-12", "article": false, "bytes": 380000},
     {"name": "Früher.txt", "finished": null, "article": false, "bytes": null},
     {"name": "Weg.txt", "finished": "2026-02-02", "article": false, "bytes": 1, "hidden": true}]}
    """

    @MainActor
    private func picture(_ main: MainView, _ model: SyncModel, _ variable: String) throws {
        let view = NSHostingView(rootView: main.environmentObject(model)
            .environmentObject(model.quoteStore).environmentObject(model.library))
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 1000, height: 760),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.isReleasedWhenClosed = false
        window.appearance = NSAppearance(named: .aqua)
        window.contentView = view
        window.orderFrontRegardless()
        RunLoop.main.run(until: Date().addingTimeInterval(4))
        let bitmap = try XCTUnwrap(view.bitmapImageRepForCachingDisplay(in: view.bounds))
        view.cacheDisplay(in: view.bounds, to: bitmap)
        XCTAssertNotNil(bitmap.representation(using: .jpeg, properties: [:]))
        if let path = ProcessInfo.processInfo.environment[variable] {
            // The planet is a web page: only a picture of the screen shows it
            let capture = Process()
            capture.executableURL = URL(fileURLWithPath: "/usr/sbin/screencapture")
            capture.arguments = ["-x", "-o", "-t", "jpg", "-l", "\(window.windowNumber)", path]
            try capture.run()
            capture.waitUntilExit()
        }
        window.close()
    }
}
