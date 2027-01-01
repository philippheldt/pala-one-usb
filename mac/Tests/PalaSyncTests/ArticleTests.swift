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
    }

    func testAddresses() {
        XCTAssertEqual(ArticleBrowser.url(" www.zeit.de\n")?.absoluteString, "https://www.zeit.de")
        XCTAssertEqual(ArticleBrowser.url("http://example.com/a")?.absoluteString, "https://example.com/a")
        for bad in ["", "zwei Wörter", "zeit", "file:///etc/hosts", "javascript:alert(1)"] { XCTAssertNil(ArticleBrowser.url(bad), bad) }
    }
}
