import AppKit
import XCTest
@testable import PalaSync

final class PhoneWidgetTests: XCTestCase {
    private let planet = """
    {"worlds": [0], "last": 0, "finds": 0, "sites": [
     {"title": "Walden", "permille": 1000, "building": 0, "stage": 5, "green": [3, 5, 0, 1], "damage": 2, "finds": [0]},
     {"title": "Momo", "permille": 420, "building": 22, "stage": 3, "green": [5, 0, 2, 0], "damage": 0, "finds": [7]}]}
    """

    @MainActor
    func testWritesPlanetAndBooks() async throws {
        try XCTSkipIf(PlanetView.pageFolder() == nil, "needs PALA_PLANET_DIR")
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: folder) }
        let name = UUID().uuidString
        let defaults = try XCTUnwrap(UserDefaults(suiteName: name))
        defer { defaults.removePersistentDomain(forName: name) }

        let phone = PhoneWidget(defaults: defaults)
        phone.use(folder)
        let books = [PhoneWidget.Book(title: "Momo", percent: 42)]
        let first = await phone.update(planet: planet, books: books)
        XCTAssertNil(first)
        let file = try XCTUnwrap(phone.file)
        let state = try JSONDecoder().decode(PhoneWidget.State.self, from: Data(contentsOf: file))
        XCTAssertEqual(state.books, books)

        // Planet in the middle, nothing behind it
        let bitmap = try XCTUnwrap(NSBitmapImageRep(data: state.picture))
        print("WIDGET \(bitmap.pixelsWide) x \(bitmap.pixelsHigh), \(state.picture.count) Bytes")
        XCTAssertGreaterThan(bitmap.pixelsWide, 200)
        XCTAssertEqual(try XCTUnwrap(bitmap.colorAt(x: 1, y: bitmap.pixelsHigh - 2)).alphaComponent, 0, accuracy: 0.1)
        XCTAssertEqual(try XCTUnwrap(bitmap.colorAt(x: bitmap.pixelsWide / 2, y: bitmap.pixelsHigh / 2)).alphaComponent, 1, accuracy: 0.05)
        if let pictures = ProcessInfo.processInfo.environment["PALA_PICTURES"] {
            // .jpg only so that the workflow prints it; it is a PNG
            try state.picture.write(to: URL(fileURLWithPath: "\(pictures)/10-planet-iphone.jpg"))
        }

        // Nothing new: not written, so pCloud has nothing to upload
        try Data("x".utf8).write(to: file)
        let second = await phone.update(planet: planet, books: books)
        XCTAssertNil(second)
        XCTAssertEqual(try Data(contentsOf: file), Data("x".utf8))
        let third = await phone.update(planet: planet, books: [])
        XCTAssertNil(third)
        XCTAssertGreaterThan(try Data(contentsOf: file).count, 1000)

        phone.use(folder.appendingPathComponent("weg"))
        let missing = await phone.update(planet: planet, books: books)
        XCTAssertNotNil(missing)
    }

    func testScript() throws {
        XCTAssertNil(PhoneWidget.url("filedn.eu/x"))
        XCTAssertNil(PhoneWidget.url("http://example.com/x"))
        for link in [" https://example.com/a/leseplanet.json\n", "https://example.com/a/", "https://example.com/a"] {
            XCTAssertEqual(PhoneWidget.url(link)?.absoluteString, "https://example.com/a/leseplanet.json")
        }
        XCTAssertEqual(PhoneWidget.url("https://example.com/show?code=1")?.absoluteString, "https://example.com/show?code=1")
        try XCTSkipIf(PlanetView.pageFolder() == nil, "needs PALA_PLANET_DIR")
        let script = try XCTUnwrap(PhoneWidget.script(link: "https://example.com/leseplanet.json"))
        XCTAssertTrue(script.contains("const LINK = \"https://example.com/leseplanet.json\""))
        XCTAssertFalse(script.contains("__LINK__"))
    }
}
