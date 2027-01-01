import XCTest
@testable import PalaSync

final class LibraryTests: XCTestCase {
    func testKeys() {
        XCTAssertEqual(bookKey("Ordner/Die Gründe-für.EPUB"), "diegrndefr")
        XCTAssertEqual(bookKey("Die_Gründe für.txt"), "diegrndefr")
        XCTAssertEqual(bookKey("Kapitel.1.txt"), "kapitel1")
    }

    func testEditingTheList() throws {
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: folder) }
        let file = folder.appendingPathComponent(".pala_history.json")
        try #"{"seen": {"a": 5}, "books": [{"name": "Alt.txt", "finished": null, "article": false, "bytes": 1800, "neu": 1}]}"#
            .write(to: file, atomically: true, encoding: .utf8)
        let library = Library()
        library.folder = folder
        XCTAssertEqual(library.read, [ReadBook(name: "Alt.txt", finished: nil, article: false, bytes: 1800)])
        let day = try XCTUnwrap(ReadBook.iso.date(from: "2025-03-09"))
        library.setFinished("Alt.epub", day)
        library.setFinished("Neu.txt", day, like: ShelfBook(id: 0, file: "Neu.txt", permille: 1000, article: true, bytes: 3600))
        XCTAssertEqual(library.read.map(\.finished), ["2025-03-09", "2025-03-09"])
        XCTAssertEqual(library.read.first { $0.name == "Neu.txt" }?.pages, 2)
        XCTAssertEqual(library.read.first?.dateText, "9. März 2025")
        library.remove("Alt.txt")
        XCTAssertEqual(library.read.map(\.name), ["Neu.txt"])
        let saved = try XCTUnwrap(JSONSerialization.jsonObject(with: Data(contentsOf: file)) as? [String: Any])
        XCTAssertEqual((saved["seen"] as? [String: Int])?["a"], 5)
        XCTAssertEqual((saved["books"] as? [[String: Any]])?.first?["neu"] as? Int, 1)

        try "{kaputt".write(to: file, atomically: true, encoding: .utf8)
        library.remove("Neu.txt")
        XCTAssertNotNil(library.errorMessage)
        XCTAssertEqual(try String(contentsOf: file, encoding: .utf8), "{kaputt")
    }

    func testSections() {
        func note(_ n: String) -> BookNotes {
            BookNotes(url: URL(fileURLWithPath: "/Note_\(n).md"), title: n, source: "\(n).txt", quotes: [], modified: Date())
        }
        let now = ReadBook.iso.date(from: "2027-01-01")!
        let s = LibrarySections(
            notes: [note("Liest"), note("Alt"), note("Gelesen")],
            read: [ReadBook(name: "Gelesen.epub", finished: "2026-05-01"), ReadBook(name: "Undatiert.txt")],
            shelf: [ShelfBook(id: 0, file: "Liest.txt", permille: 5, article: false), ShelfBook(id: 1, file: "Still.txt", permille: 5, article: false)],
            now: now)
        XCTAssertEqual(s.onPala.map(\.title), ["Liest"])
        XCTAssertEqual(s.years.map(\.year), [2027, 2026])
        XCTAssertEqual(s.years[1].items.map(\.title), ["Gelesen"])
        XCTAssertNotNil(s.years[1].items[0].notes)
        XCTAssertEqual(s.undated.map(\.title), ["Alt", "Undatiert"])
        XCTAssertEqual(s.valid("weg"), "liest")
        XCTAssertEqual(s.valid("year:2027"), "year:2027")
    }

    func testCoverTitles() {
        func same(_ a: String, _ b: String, _ author: String = "Hermann Hesse") -> Bool { CoverSearch.matches(a, b, [author]) }
        XCTAssertTrue(same("Der Steppenwolf", "Der Steppenwolf: Roman"))
        XCTAssertTrue(same("Der Steppenwolf", "Der Steppenwolf (Suhrkamp)"))
        XCTAssertTrue(same("Hermann Hesse - Der Steppenwolf", "Der Steppenwolf"))
        XCTAssertTrue(same("Uber Groesse", "Über Groesse"))
        XCTAssertFalse(same("Der Steppenwolf", "Lektürehilfe Der Steppenwolf"))
        XCTAssertFalse(same("Walden", "Waldenburg"))
        XCTAssertFalse(same("", ""))
    }
}
