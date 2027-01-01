import Foundation

/// A book from the file that goodreads.com makes under "My Books > Import and export".
/// Other apps use the same format, not always with all columns.
struct GoodreadsBook: Equatable {
    let title, author: String
    var isbn: String?
    var pages: Int?
    /// yyyy-MM-dd
    var finished: String?

    /// The books on the shelf "read". nil if this isn't such a file.
    static func parse(_ text: String) -> [GoodreadsBook]? {
        let rows = csv(text)
        guard let header = rows.first, let title = header.firstIndex(of: "Title"),
              let author = header.firstIndex(of: "Author") else { return nil }
        func column(_ name: String) -> Int? { header.firstIndex(of: name) }
        let shelf = column("Exclusive Shelf"), shelves = column("Bookshelves"), isbn13 = column("ISBN13"), isbn = column("ISBN")
        let pages = column("Number of Pages"), date = column("Date Read")
        return rows.dropFirst().compactMap { row in
            func field(_ i: Int?) -> String {
                guard let i, i < row.count else { return "" }
                return row[i].trimmingCharacters(in: .whitespacesAndNewlines)
            }
            let finished = day(field(date))
            let on = field(shelf).isEmpty ? field(shelves) : field(shelf)
            let names = on.lowercased().split(separator: ",").map { $0.trimmingCharacters(in: .whitespaces) }
            guard names.isEmpty ? finished != nil : names.contains("read"), !field(title).isEmpty else { return nil }
            let number = [isbn13, isbn].map { field($0).filter { $0.isNumber || $0 == "X" } }.first { !$0.isEmpty }
            return GoodreadsBook(title: withoutSeries(field(title)),
                          author: field(author).split(separator: " ").joined(separator: " "),
                          isbn: number,
                          pages: Int(field(pages)).flatMap { $0 > 0 ? $0 : nil },
                          finished: finished)
        }
    }

    /// "Mort (Discworld, #4)" is "Mort"
    private static func withoutSeries(_ title: String) -> String {
        title.replacingOccurrences(of: #"\s*\([^()]*#[^()]*\)$"#, with: "", options: .regularExpression)
    }

    private static func day(_ text: String) -> String? {
        // 2026/03/21, 2026-03-21 or the American 03/21/2026
        var parts = text.prefix(10).split { $0 == "/" || $0 == "-" }.compactMap { Int($0) }
        if parts.count == 3, parts[2] > 1000 { parts = [parts[2], parts[0], parts[1]] }
        guard parts.count == 3, parts[0] > 1000, (1...12).contains(parts[1]), (1...31).contains(parts[2]) else { return nil }
        return String(format: "%04d-%02d-%02d", parts[0], parts[1], parts[2])
    }

    /// Fields may be in quotes, with commas, line breaks and doubled quotes inside.
    static func csv(_ text: String) -> [[String]] {
        var rows: [[String]] = [], row: [String] = [], field = "", quoted = false
        // By code points: for a Character, "\r\n" is one
        var it = Array(text.unicodeScalars)[...]
        if it.first == "\u{FEFF}" { it.removeFirst() }
        var out = String.UnicodeScalarView()
        func end() { field = String(out); out = String.UnicodeScalarView(); row.append(field) }
        while let c = it.popFirst() {
            if quoted {
                if c != "\"" { out.append(c) }
                else if it.first == "\"" { out.append(c); it.removeFirst() }
                else { quoted = false }
            } else if c == "\"" {
                quoted = true
            } else if c == "," {
                end()
            } else if c == "\n" {
                end()
                rows.append(row)
                row = []
            } else if c != "\r" {
                out.append(c)
            }
        }
        if !out.isEmpty || !row.isEmpty { end(); rows.append(row) }
        return rows
    }
}
