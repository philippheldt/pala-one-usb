import WebKit
import XCTest
@testable import PalaSync

final class ArticleTests: XCTestCase {
    private func page(_ paragraphs: Int, _ data: String, more: String = "") -> String {
        let text = (1...paragraphs).map {
            "<p>Absatz \($0): Der Fluss trägt an diesem Morgen Nebel, und die Fähre legt erst spät ab, weil nie&shy;mand am Steg wartet.</p><div>Anzeige</div>"
        }.joined()
        return """
        <html lang="de"><head><title>Die Fähre | Zeitung</title>
        <script type="application/ld+json">{"@type": "NewsArticle", "headline": "Die Fähre"\(data)}</script></head>
        <body><nav><a>Politik</a></nav><div class="cookie-banner"><p>Wir nutzen Cookies.</p></div>
        <article><h1>Die Fähre</h1><figure><figcaption>Foto: X</figcaption></figure><div>\(text)</div>\(more)</article>
        <footer><p>Impressum</p></footer></body></html>
        """
    }

    @MainActor
    private func read(_ html: String) async throws -> Article {
        let web = WKWebView(frame: CGRect(x: 0, y: 0, width: 800, height: 600))
        web.loadHTMLString(html, baseURL: URL(string: "https://www.example.com/a/faehre"))
        for _ in 0..<100 {
            try await Task.sleep(nanoseconds: 100_000_000)
            if !web.isLoading, web.url != nil { break }
        }
        return try await Article.read(web)
    }

    @MainActor
    func testReadsArticles() async throws {
        try XCTSkipIf(ProcessInfo.processInfo.environment["PALA_ARTICLES_DIR"] == nil, "needs PALA_ARTICLES_DIR")
        let whole = try await read(page(20, ", \"isAccessibleForFree\": \"False\""))
        XCTAssertEqual(whole.state, .ok)
        XCTAssertEqual(whole.title, "Die Fähre")
        XCTAssertTrue(whole.text.contains("weil niemand am Steg"))
        for dirt in ["Anzeige", "Cookies", "Impressum", "Foto", "Politik"] { XCTAssertFalse(whole.text.contains(dirt), dirt) }
        let locked = try await read(page(3, ", \"isAccessibleForFree\": false"))
        XCTAssertEqual(locked.state, .locked)
        let short = try await read(page(8, ", \"wordCount\": 1500"))
        XCTAssertEqual(short.state, .locked)
        let pages = try await read(page(8, "", more: "<a href=\"/a/faehre/komplettansicht\">Auf einer Seite</a>"))
        XCTAssertEqual(pages.whole?.absoluteString, "https://www.example.com/a/faehre/komplettansicht")
        let nothing = try await read("<html><body><a href=\"/x\">Start</a></body></html>")
        XCTAssertEqual(nothing.state, .none)
    }

    func testSaves() throws {
        XCTAssertEqual(Article.fileName("„Was nun?“: Ein/Aus"), "Was nun Ein Aus.txt")
        XCTAssertEqual(Article.fileName("..."), "Artikel.txt")
        XCTAssertLessThanOrEqual(Article.fileName(String(repeating: "Überlänge ", count: 20)).utf8.count, 64)
        XCTAssertLessThanOrEqual(Article.fileName(String(repeating: "ü", count: 90)).utf8.count, 64)

        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: folder) }
        let article = Article(state: .ok, title: "Die Fähre", text: "Die Fähre\n\nText\n", words: 3, whole: nil)
        XCTAssertEqual(try article.save(to: folder), .new)
        XCTAssertEqual(try String(contentsOf: folder.appendingPathComponent("Die Fähre.txt"), encoding: .utf8), article.text)
        XCTAssertEqual(try article.save(to: folder), .already)

        // Another article with the same title gets a name of its own, the same one never comes twice
        func kommentar(_ word: String) -> Article {
            let body = Array(repeating: word, count: 12).joined(separator: " ")
            return Article(state: .ok, title: "Kommentar", text: "Kommentar\n\nZeitung\n\n\(body)/ \(word).\n", words: 12, whole: nil)
        }
        XCTAssertEqual(try kommentar("Fußball").save(to: folder), .new)
        XCTAssertEqual(try kommentar("Regierung").save(to: folder), .new)
        XCTAssertTrue(FileManager.default.fileExists(atPath: folder.appendingPathComponent("Kommentar 2.txt").path))
        // Read already: put away by the sync
        let read = folder.appendingPathComponent("Gelesen")
        try FileManager.default.createDirectory(at: read, withIntermediateDirectories: true)
        try FileManager.default.moveItem(at: folder.appendingPathComponent("Kommentar 2.txt"), to: read.appendingPathComponent("Kommentar 2.txt"))
        XCTAssertEqual(try kommentar("Regierung").save(to: folder), .already)
        XCTAssertEqual(Article.files(in: folder).count, 3)
        XCTAssertEqual(Article.files(in: folder).filter { Article.wasRead($0, in: folder) }.count, 1)
        XCTAssertThrowsError(try article.save(to: folder.appendingPathComponent("weg")))
    }

    func testInstapaperList() throws {
        let rss = """
        <?xml version="1.0" encoding="UTF-8"?><rss version="2.0" xmlns:atom="http://www.w3.org/2005/Atom"><channel><title>Unread</title>
        <link>https://www.instapaper.com/u</link><atom:link href="https://example.com"/>
        <item><title>Eins &amp; zwei</title><link>https://www.zeit.de/a?utm_source=x&amp;b=1</link></item>
        <item><title><![CDATA[Drei]]></title><link>http://theverge.com/b/</link></item>
        <item><title>Nochmal</title><link>https://zeit.de/a/komplettansicht?b=1#c</link></item>
        <item><title>Notiz</title><link></link></item></channel></rss>
        """
        let entries = try XCTUnwrap(Instapaper.parse(Data(rss.utf8)))
        XCTAssertEqual(entries.map(\.title), ["Eins & zwei", "Drei"])
        XCTAssertEqual(entries.map(\.id), ["zeit.de/a?b=1", "theverge.com/b"])
        XCTAssertNil(Instapaper.parse(Data("<html><body>Login</body></html>".utf8)))
        XCTAssertNil(Instapaper.parse(Data("kein XML".utf8)))
    }

    func testRemembersWhatIsDone() throws {
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: folder) }
        let name = UUID().uuidString
        let defaults = try XCTUnwrap(UserDefaults(suiteName: name))
        defer { defaults.removePersistentDomain(forName: name) }
        let one = try XCTUnwrap(URL(string: "https://www.zeit.de/a")), two = try XCTUnwrap(URL(string: "https://www.zeit.de/b"))
        let list = Instapaper(defaults: defaults)
        list.entries = [.init(url: one, title: "A"), .init(url: two, title: "B")]
        XCTAssertEqual(list.open.count, 2)
        list.markDone(one, folder: folder)
        XCTAssertEqual(list.open.map(\.title), ["B"])

        // Another Mac with the same folder
        let other = Instapaper(defaults: defaults)
        other.entries = list.entries
        other.skipAll(folder: folder)
        XCTAssertTrue(other.open.isEmpty)
        XCTAssertEqual(try Instapaper.load(folder).done, ["zeit.de/a", "zeit.de/b"])

        // A broken file is not taken for an empty one, and stays
        let file = folder.appendingPathComponent(Instapaper.fileName)
        try Data("{".utf8).write(to: file)
        list.markDone(two, folder: folder)
        XCTAssertNotNil(list.message)
        XCTAssertEqual(try Data(contentsOf: file), Data("{".utf8))
    }

    func testAddresses() {
        XCTAssertEqual(ArticleBrowser.url(" www.zeit.de\n")?.absoluteString, "https://www.zeit.de")
        XCTAssertEqual(ArticleBrowser.url("http://example.com/a")?.absoluteString, "https://example.com/a")
        for bad in ["", "zwei Wörter", "zeit", "file:///etc/hosts", "javascript:alert(1)"] { XCTAssertNil(ArticleBrowser.url(bad), bad) }
    }
}
