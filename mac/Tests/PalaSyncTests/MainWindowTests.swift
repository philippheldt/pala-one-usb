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
        XCTAssertEqual(ShelfBook.parse(nil), [])
    }

    /// Draws the window with example books. PALA_PICTURE: where to keep the picture.
    func testWindowDraws() throws {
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
            XCTAssertNotNil(NSFont(name: "LuckiestGuy-Regular", size: 12))
        }
        let model = SyncModel()
        model.books = ShelfBook.parse(json)
        model.lastSummary = "Zuletzt 31.12. 16:56: 4 neue Zitate"
        model.sourceFolder = URL(fileURLWithPath: "/tmp/books-articles")
        model.quoteStore.notesFolder = folder
        XCTAssertEqual(model.quoteStore.books.count, 1)

        let view = NSHostingView(rootView: MainView().environmentObject(model).environmentObject(model.quoteStore))
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 1000, height: 760),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.isReleasedWhenClosed = false
        window.appearance = NSAppearance(named: .aqua)
        window.contentView = view
        window.orderFrontRegardless()
        RunLoop.main.run(until: Date().addingTimeInterval(2))
        let bitmap = try XCTUnwrap(view.bitmapImageRepForCachingDisplay(in: view.bounds))
        view.cacheDisplay(in: view.bounds, to: bitmap)
        window.close()
        let picture = try XCTUnwrap(bitmap.representation(using: .jpeg, properties: [.compressionFactor: 0.7]))
        if let path = ProcessInfo.processInfo.environment["PALA_PICTURE"] {
            try picture.write(to: URL(fileURLWithPath: path))
        }
    }

    /// The planet in front of a window with text. Only a picture of the screen shows the
    /// blur, so this one is for looking at: PALA_PLANET_PICTURE says where to keep it.
    func testPlanetPicture() throws {
        guard let path = ProcessInfo.processInfo.environment["PALA_PLANET_PICTURE"] else {
            throw XCTSkip("PALA_PLANET_PICTURE not set")
        }
        let screen = try XCTUnwrap(NSScreen.main)
        let text = Text(String(repeating: "Text hinter dem Leseplaneten, der ihn nicht stören soll. ", count: 60))
            .padding().frame(width: 560, height: 420, alignment: .topLeading).background(Color.white)
        let behind = NSWindow(contentRect: NSRect(x: screen.visibleFrame.maxX - 570, y: screen.visibleFrame.maxY - 430,
                                                  width: 560, height: 420),
                              styleMask: [.borderless], backing: .buffered, defer: false)
        behind.isReleasedWhenClosed = false
        behind.contentView = NSHostingView(rootView: text)
        behind.orderFrontRegardless()

        let model = SyncModel()
        model.planetJSON = """
        {"worlds": [0], "last": 0, "finds": 0, "sites": [
         {"title": "Der kleine Prinz", "permille": 1000, "building": 0, "stage": 5, "green": [3, 5, 0, 1], "damage": 0, "finds": [0]},
         {"title": "Momo", "permille": 1000, "building": 22, "stage": 5, "green": [5, 0, 2, 0], "damage": 0, "finds": [7]},
         {"title": "Faust", "permille": 640, "building": 4, "stage": 3, "green": [0, 2, null, 2], "damage": 0, "finds": []}]}
        """
        PlanetWindow.shared.show(model: model, automatic: false)
        RunLoop.main.run(until: Date().addingTimeInterval(5))

        let capture = Process()
        capture.executableURL = URL(fileURLWithPath: "/usr/sbin/screencapture")
        capture.arguments = ["-x", "-t", "jpg", path]
        try capture.run()
        capture.waitUntilExit()
        behind.close()
    }
}
