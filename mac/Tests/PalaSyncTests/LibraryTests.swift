import XCTest
@testable import PalaSync

final class LibraryTests: XCTestCase {
    func testKeys() {
        XCTAssertEqual(bookKey("Ordner/Die Gründe-für.EPUB"), "diegrndefr")
        XCTAssertEqual(bookKey("Die_Gründe für.txt"), "diegrndefr")
        XCTAssertEqual(bookKey("Kapitel.1.txt"), "kapitel1")
    }

    /// A library in a folder of its own, with this list
    private func library(_ json: String) throws -> (Library, URL) {
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        addTeardownBlock { try? FileManager.default.removeItem(at: folder) }
        let file = folder.appendingPathComponent(".pala_history.json")
        try json.write(to: file, atomically: true, encoding: .utf8)
        let library = Library()
        library.searchCovers = false
        library.folder = folder
        return (library, file)
    }

    private func books(_ library: Library, _ notes: [BookNotes] = [], _ shelf: [ShelfBook] = []) -> Bookcase {
        Bookcase(notes: notes, read: library.read, shelf: shelf, info: library.info)
    }

    private func note(_ name: String, _ quotes: [(String, String, String)] = []) -> BookNotes {
        BookNotes(url: URL(fileURLWithPath: "/Note_\(name).md"), title: name, source: "\(name).txt",
                  quotes: quotes.enumerated().map { Quote(id: "\($0)", index: $0, text: $1.0, pageLabel: $1.1, note: $1.2) },
                  modified: Date())
    }

    func testEditing() throws {
        let (library, file) = try library(#"{"neu": 5, "info": {"alt": {"author": "Auto", "neu": 2}}, "books": [{"name": "Alt.txt", "finished": null, "article": false, "bytes": 1800, "neu": 1}]}"#)
        var item = try XCTUnwrap(books(library).item("alt"))
        XCTAssertEqual([item.title, item.author], ["Alt", "Auto"])
        XCTAssertEqual(item.pages, 1)
        XCTAssertTrue(item.isRead)
        XCTAssertNil(item.date)

        var edit = Library.Edit(read: true, finished: ReadBook.iso.date(from: "2025-03-09"))
        edit.own.title = "Ganz neu"
        edit.own.author = ""
        edit.own.pages = 300
        XCTAssertTrue(library.save(edit, keys: item.keys, name: item.name, article: false, bytes: nil))
        item = try XCTUnwrap(books(library).item("alt"))
        XCTAssertEqual([item.title, item.author, item.autoAuthor, item.finished], ["Ganz neu", "", "Auto", "2025-03-09"])
        XCTAssertEqual(item.pages, 300)

        // Back to the automatic values, and not read after all
        XCTAssertTrue(library.save(Library.Edit(), keys: item.keys, name: item.name, article: false, bytes: nil))
        XCTAssertNil(books(library).item("alt"))
        let saved = try XCTUnwrap(JSONSerialization.jsonObject(with: Data(contentsOf: file)) as? [String: Any])
        XCTAssertEqual(saved["neu"] as? Int, 5)
        let entry = try XCTUnwrap((saved["books"] as? [[String: Any]])?.first)
        XCTAssertEqual(entry["neu"] as? Int, 1)
        XCTAssertEqual(entry["hidden"] as? Bool, true)
        let info = try XCTUnwrap((saved["info"] as? [String: [String: Any]])?["alt"])
        XCTAssertEqual(info["neu"] as? Int, 2)
        XCTAssertNil(info["own"])

        try "{kaputt".write(to: file, atomically: true, encoding: .utf8)
        XCTAssertFalse(library.save(Library.Edit(), keys: ["x"], name: "x", article: false, bytes: nil))
        XCTAssertNotNil(library.errorMessage)
        XCTAssertEqual(try String(contentsOf: file, encoding: .utf8), "{kaputt")
    }

    func testMerging() throws {
        let (library, _) = try library(#"{"books": [{"name": "Faust.txt", "finished": "2026-03-02"}, {"name": "Faust Goethe.txt", "finished": "2025-01-01"}]}"#)
        let notes = [note("Faust", [("Gleich", "Seite 3", ""), ("Eins", "Seite 9", "a")]),
                     note("Faust Goethe", [("Gleich", "Seite 3", "Notiz"), ("Zwei", "Seite 5", "")])]
        XCTAssertEqual(books(library, notes).items.count, 2)
        let faust = try XCTUnwrap(books(library, notes).item("faust"))
        XCTAssertEqual(books(library, notes).similar(to: faust).similar.map(\.id), ["faustgoethe"])

        library.merge("faustgoethe", into: "faust")
        let merged = books(library, notes)
        XCTAssertEqual(merged.items.count, 1)
        let item = try XCTUnwrap(merged.item("faustgoethe"))
        XCTAssertEqual(item.keys, ["faust", "faustgoethe"])
        XCTAssertEqual(item.title, "Faust")
        XCTAssertEqual(item.finished, "2025-01-01")
        XCTAssertEqual(item.quotes.map(\.quote.text), ["Gleich", "Zwei", "Eins"])
        XCTAssertEqual(item.quotes[0].quote.note, "Notiz")
        XCTAssertEqual(item.quotes[0].copies.count, 1)
        XCTAssertEqual(item.quoteCount, 3)

        library.separate("faustgoethe")
        XCTAssertEqual(books(library, notes).items.count, 2)
    }

    func testGroups() throws {
        let (library, _) = try library(#"{"info": {"gelesen": {"author": "Hermann Hesse"}, "zweites": {"author": "Ali Abdaal"}}, "books": [{"name": "Gelesen.epub", "finished": "2026-05-01"}, {"name": "Zweites", "finished": "2024-05-01"}, {"name": "Undatiert.txt", "finished": null}]}"#)
        let quote = [("Text", "Seite 1", "")]
        let all = books(library, [note("Liest", quote), note("Alt", quote), note("Gelesen", quote), note("Leer")],
                        [ShelfBook(id: 0, file: "Liest.txt", permille: 5, article: false), ShelfBook(id: 1, file: "Still.txt", permille: 5, article: false)])
        XCTAssertEqual(all.quoted.map(\.title), ["Auf dem Pala", "2026 gelesen", "Weitere"])
        XCTAssertEqual(all.quoted.map { $0.items.map(\.title) }, [["Liest"], ["Gelesen"], ["Alt"]])
        XCTAssertEqual(all.years, [2026, 2024])
        XCTAssertEqual(all.read.map(\.title), ["Gelesen", "Zweites", "Undatiert"])
        XCTAssertEqual(Bookcase.byAuthor(all.read).map(\.title), ["Ali Abdaal", "Hermann Hesse", "Ohne Autor"])
    }

    func testImport() throws {
        let csv = "\u{FEFF}Book Id,Title,Author,ISBN,ISBN13,My Rating,Number of Pages,Date Read,Date Added,Bookshelves,Exclusive Shelf,My Review\r\n"
            + "1,\"Mort (Discworld, #4)\",Terry  Pratchett,\"=\"\"0061020680\"\"\",\"=\"\"9780061020681\"\"\",5,243,2021/03/09,2021/01/01,,read,\"Gut, \"\"sehr\"\"\r\ngut\"\r\n"
            + "2,Wunschbuch,Wer,,,0,100,,2021/01/01,to-read,to-read,\r\n"
            + "3,Faust,Johann Wolfgang von Goethe,\"=\"\"\"\"\",\"=\"\"\"\"\",0,,,2021/01/01,,read,\r\n"
            + "4,Faust,Jemand Anderes,,,0,,2020/01/02,2021/01/01,,read,"
        let list = try XCTUnwrap(GoodreadsBook.parse(csv))
        XCTAssertEqual(list, [
            GoodreadsBook(title: "Mort", author: "Terry Pratchett", isbn: "9780061020681", pages: 243, finished: "2021-03-09"),
            GoodreadsBook(title: "Faust", author: "Johann Wolfgang von Goethe"),
            GoodreadsBook(title: "Faust", author: "Jemand Anderes", finished: "2020-01-02")])
        XCTAssertNil(GoodreadsBook.parse("a,b\n1,2"))
        XCTAssertEqual(GoodreadsBook.parse("Title,Author,Date Read\nA,B,03/21/2024\nC,D,")?.map(\.finished), ["2024-03-21"])

        let (library, _) = try library(#"{"books": [{"name": "Faust.txt", "finished": "2026-03-02", "bytes": 5}]}"#)
        XCTAssertEqual(library.countNew(list), 2)
        XCTAssertEqual(library.importBooks(list), 2)
        XCTAssertEqual(library.importBooks(list), 0)
        let all = books(library)
        XCTAssertEqual(all.items.map(\.title), ["Faust", "Mort", "Faust"])
        XCTAssertEqual(all.items.map(\.author), ["Johann Wolfgang von Goethe", "Terry Pratchett", "Jemand Anderes"])
        XCTAssertEqual(all.items.map(\.finished), ["2026-03-02", "2021-03-09", "2020-01-02"])
        XCTAssertEqual(all.items[1].pages, 243)
        XCTAssertFalse(bookKey(Library.name(for: "Преступление")).isEmpty)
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
