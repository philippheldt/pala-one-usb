import Foundation
import AppKit
import ServiceManagement
import UserNotifications

/// Runs the bundled `pala-sync` program (the existing Python sync, packaged
/// with PyInstaller) and watches /dev for the Pala's USB serial port.
/// All published state is changed on the main queue.
final class SyncModel: ObservableObject {
    static let shared = SyncModel()

    @Published var sourceFolder: URL?
    @Published var isSyncing = false
    @Published var deviceConnected = false
    @Published var currentStep = ""
    @Published var progress: Double?
    @Published var lastSummary: String?
    @Published var lastFailed = false
    @Published var logText = ""
    @Published var autoSync: Bool {
        didSet { UserDefaults.standard.set(autoSync, forKey: Keys.autoSync) }
    }
    @Published var launchAtLogin: Bool
    /// Reading planet as JSON, as last seen on the Pala.
    @Published var planetJSON: String?
    /// Books on the Pala, as last seen there.
    @Published var books: [ShelfBook]
    @Published var showOnConnect: Bool {
        didSet { UserDefaults.standard.set(showOnConnect, forKey: Keys.showOnConnect) }
    }
    /// Called when the Pala is plugged in.
    var onConnect: (() -> Void)?

    let quoteStore = QuoteStore()
    let library = Library()
    let phone = PhoneWidget()
    let instapaper = Instapaper()

    private enum Keys {
        static let folder = "sourceFolder"
        static let autoSync = "autoSync"
        static let summary = "lastSummary"
        static let failed = "lastFailed"
        static let planet = "planet"
        static let books = "books"
        static let showOnConnect = "showPlanetOnConnect"
    }

    private var monitorTimer: Timer?
    private var process: Process?
    /// Only the planet and the list of books are being fetched: no summary, no notification.
    private var planetOnly = false
    private var outputPipe: Pipe?
    private var lineBuffer = ""
    private var doneStats: [String: Int]?
    private var errorMessage: String?
    private var uploadedNames: [String] = []

    private static let defaultFolder = FileManager.default.homeDirectoryForCurrentUser
        .appendingPathComponent("pCloud Drive/books-articles")

    let logFileURL: URL = FileManager.default.homeDirectoryForCurrentUser
        .appendingPathComponent("Library/Logs/PalaSync.log")

    init() {
        let d = UserDefaults.standard
        d.register(defaults: [Keys.autoSync: true, Keys.showOnConnect: true])
        autoSync = d.bool(forKey: Keys.autoSync)
        launchAtLogin = (SMAppService.mainApp.status == .enabled)
        planetJSON = d.string(forKey: Keys.planet)
        books = ShelfBook.parse(d.string(forKey: Keys.books))
        showOnConnect = d.bool(forKey: Keys.showOnConnect)
        lastSummary = d.string(forKey: Keys.summary)
        lastFailed = d.bool(forKey: Keys.failed)

        if let path = d.string(forKey: Keys.folder) {
            sourceFolder = URL(fileURLWithPath: path)
        } else if FileManager.default.fileExists(atPath: Self.defaultFolder.path) {
            // Existing setup: use the folder the terminal script used.
            sourceFolder = Self.defaultFolder
            d.set(Self.defaultFolder.path, forKey: Keys.folder)
        }

        quoteStore.notesFolder = sourceFolder?.appendingPathComponent("Notes")

        library.folder = sourceFolder

        // Do not auto-sync just because the app was started while the Pala
        // is already plugged in; only react to plugging it in.
        deviceConnected = !Self.serialPorts().isEmpty
        startMonitoring()
    }

    // MARK: - Status

    var menuIcon: String {
        if isSyncing { return "arrow.triangle.2.circlepath" }
        if lastFailed { return "exclamationmark.triangle" }
        return deviceConnected ? "book.fill" : "book"
    }

    var statusLine: String {
        if isSyncing { return currentStep.isEmpty ? "Synchronisiere …" : "Synchronisiere: \(currentStep)" }
        if sourceFolder == nil { return "Kein Sync-Ordner gewählt" }
        return deviceConnected ? "Pala verbunden" : "Pala nicht verbunden"
    }

    var bookcase: Bookcase {
        Bookcase(notes: quoteStore.books, read: library.read, shelf: books, info: library.info)
    }

    /// The reading list as the sync left it, and covers and authors for all books in the window.
    func refreshLibrary() {
        library.reload()
        let items = bookcase.items.filter { item in
            !item.article && !item.id.contains("bibelfuerheute") && !item.id.contains("bibelleseplan") && (item.author.isEmpty || library.cover(item) == nil)
        }
        library.want(items.map { WantedBook(key: $0.id, title: $0.title, author: $0.author.isEmpty ? nil : $0.author, isbn: $0.isbn) })
    }

    /// Planet and current books for the widget on the iPhone, if it is set up.
    func updatePhone() {
        guard let planet = planetJSON, phone.folder != nil else { return }
        let bookcase = self.bookcase
        let current = books.compactMap { book -> PhoneWidget.Book? in
            guard let item = bookcase.item(bookKey(book.file)), !item.article, !book.finished,
                  let percent = book.percent, percent > 0 else { return nil }
            return PhoneWidget.Book(title: item.title, percent: percent)
        }
        Task { @MainActor in
            if let problem = await phone.update(planet: planet, books: Array(current.prefix(3))) { appendLog(problem) }
        }
    }

    // MARK: - USB monitoring

    static func serialPorts() -> [String] {
        let items = (try? FileManager.default.contentsOfDirectory(atPath: "/dev")) ?? []
        return items.filter { $0.hasPrefix("cu.usbserial") || $0.hasPrefix("cu.usbmodem") }.sorted()
    }

    private func startMonitoring() {
        monitorTimer = Timer.scheduledTimer(withTimeInterval: 2.0, repeats: true) { [weak self] _ in
            self?.checkDevice()
        }
    }

    private func checkDevice() {
        let connected = !Self.serialPorts().isEmpty
        guard connected != deviceConnected else { return }
        deviceConnected = connected
        if connected { onConnect?() }
        guard connected, !isSyncing else { return }
        // Give the USB serial driver a moment before talking to the Pala.
        DispatchQueue.main.asyncAfter(deadline: .now() + 2.5) { [weak self] in
            guard let self, self.deviceConnected else { return }
            if self.autoSync && self.sourceFolder != nil {
                self.startSync()   // brings the planet along
            } else {
                self.fetchPlanet()
            }
        }
    }

    // MARK: - Settings

    func chooseFolder() {
        NSApp.activate(ignoringOtherApps: true)
        let panel = NSOpenPanel()
        panel.title = "Sync-Ordner wählen"
        panel.message = "Ordner mit deinen TXT- und EPUB-Dateien (z. B. in pCloud Drive)"
        panel.prompt = "Auswählen"
        panel.canChooseDirectories = true
        panel.canChooseFiles = false
        panel.allowsMultipleSelection = false
        if let current = sourceFolder { panel.directoryURL = current }
        if panel.runModal() == .OK, let url = panel.url {
            sourceFolder = url
            UserDefaults.standard.set(url.path, forKey: Keys.folder)
            quoteStore.notesFolder = url.appendingPathComponent("Notes")
            library.folder = url
            refreshLibrary()
        }
    }

    func setLaunchAtLogin(_ enabled: Bool) {
        do {
            if enabled { try SMAppService.mainApp.register() }
            else { try SMAppService.mainApp.unregister() }
        } catch {
            appendLog("Anmeldeobjekt konnte nicht geändert werden: \(error.localizedDescription)")
        }
        launchAtLogin = (SMAppService.mainApp.status == .enabled)
    }

    func revealLogFile() {
        if FileManager.default.fileExists(atPath: logFileURL.path) {
            NSWorkspace.shared.activateFileViewerSelecting([logFileURL])
        }
    }

    // MARK: - Sync

    private func syncCommand() -> (URL, [String])? {
        if let res = Bundle.main.resourceURL {
            let bin = res.appendingPathComponent("pala-sync/pala-sync")
            if FileManager.default.isExecutableFile(atPath: bin.path) { return (bin, []) }
        }
        // Development fallback: PALA_SYNC_SCRIPT=/path/to/tools/sync_books.py
        if let script = ProcessInfo.processInfo.environment["PALA_SYNC_SCRIPT"] {
            return (URL(fileURLWithPath: "/usr/bin/env"), ["python3", "-u", script])
        }
        return nil
    }

    func startSync() {
        guard !isSyncing else { return }
        guard let folder = sourceFolder else { chooseFolder(); return }
        guard let command = syncCommand() else {
            finishWithError("Das Sync-Programm fehlt in der App.")
            return
        }
        planetOnly = false
        logText = ""
        appendLog("=== Sync gestartet \(Self.timestamp()) – \(folder.path) ===")
        withArticles(folder) { $0.run(command, arguments: ["--source", folder.path, "--events"]) }
    }

    /// Only the articles, without the Pala. Also those that didn't work before.
    func fetchArticles() {
        guard !isSyncing, let folder = sourceFolder else { return }
        withArticles(folder, again: true) {
            $0.isSyncing = false
            $0.currentStep = ""
            $0.progress = nil
        }
    }

    /// Fetches new articles from Instapaper first. Whatever happens there, the books are synced.
    private func withArticles(_ folder: URL, again: Bool = false, then next: @escaping (SyncModel) -> Void) {
        guard instapaper.connected else { return next(self) }
        isSyncing = true
        currentStep = "Schaue nach neuen Artikeln"
        progress = nil
        Task { @MainActor in
            let log = await instapaper.fetch(into: folder, again: again) { number, count in
                currentStep = "Hole Artikel \(number) von \(count)"
                progress = Double(number - 1) / Double(count)
            }
            log.forEach(appendLog)
            next(self)
        }
    }

    /// Reads just the planet and the list of books; nothing is synced or deleted.
    func fetchPlanet() {
        guard !isSyncing, deviceConnected, let command = syncCommand() else { return }
        planetOnly = true
        run(command, arguments: ["--planet", "--events"])
    }

    private func run(_ command: (URL, [String]), arguments: [String]) {
        let (exe, prefixArgs) = command

        isSyncing = true
        currentStep = "Verbinde mit dem Pala"
        progress = nil
        doneStats = nil
        errorMessage = nil
        uploadedNames = []
        lineBuffer = ""

        let p = Process()
        p.executableURL = exe
        p.arguments = prefixArgs + arguments
        var env = ProcessInfo.processInfo.environment
        env["PYTHONUNBUFFERED"] = "1"
        env["PYTHONIOENCODING"] = "utf-8"
        p.environment = env

        let pipe = Pipe()
        p.standardOutput = pipe
        p.standardError = pipe
        pipe.fileHandleForReading.readabilityHandler = { [weak self] handle in
            let data = handle.availableData
            guard !data.isEmpty else { return }
            let text = String(decoding: data, as: UTF8.self)
            DispatchQueue.main.async { self?.consume(text) }
        }
        p.terminationHandler = { [weak self] proc in
            let code = proc.terminationStatus
            DispatchQueue.main.async { self?.processEnded(code: code) }
        }

        do {
            try p.run()
            process = p
            outputPipe = pipe
        } catch {
            pipe.fileHandleForReading.readabilityHandler = nil
            isSyncing = false
            if planetOnly { return }
            finishWithError("Sync konnte nicht gestartet werden: \(error.localizedDescription)")
        }
    }

    private func consume(_ text: String) {
        lineBuffer += text
        while let nl = lineBuffer.firstIndex(of: "\n") {
            let line = String(lineBuffer[..<nl]).trimmingCharacters(in: CharacterSet(charactersIn: "\r"))
            lineBuffer = String(lineBuffer[lineBuffer.index(after: nl)...])
            handleLine(line)
        }
    }

    private func handleLine(_ line: String) {
        if line.hasPrefix("@@PALA ") {
            handleEvent(String(line.dropFirst(7)))
            return
        }
        appendLog(line)
        // pala_upload.py prints upload progress as "  45%  (1234/5678 bytes)"
        let trimmed = line.trimmingCharacters(in: .whitespaces)
        if let pctEnd = trimmed.firstIndex(of: "%"), let pct = Int(trimmed[..<pctEnd]) {
            progress = Double(min(max(pct, 0), 100)) / 100.0
        }
    }

    private func handleEvent(_ json: String) {
        guard let data = json.data(using: .utf8),
              let obj = try? JSONSerialization.jsonObject(with: data) as? [String: Any],
              let event = obj["event"] as? String else { return }
        let name = obj["name"] as? String ?? ""
        switch event {
        case "step":
            currentStep = name
            progress = nil
        case "uploading":
            currentStep = "Lade „\(Self.prettyName(name))“ hoch"
            progress = 0
        case "repaired":
            progress = nil
        case "uploaded":
            uploadedNames.append(Self.prettyName(name))
            progress = nil
        case "deleted_local":
            currentStep = "Gelesen: \(Self.prettyName(name))"
        case "deleted_pala":
            currentStep = "Vom Pala entfernt: \(Self.prettyName(name))"
        case "planet":
            guard let planet = obj["planet"],
                  let data = try? JSONSerialization.data(withJSONObject: planet, options: [.sortedKeys]) else { return }
            let text = String(decoding: data, as: UTF8.self)
            planetJSON = text
            UserDefaults.standard.set(text, forKey: Keys.planet)
        case "books":
            guard let list = obj["books"],
                  let data = try? JSONSerialization.data(withJSONObject: list) else { return }
            let text = String(decoding: data, as: UTF8.self)
            books = ShelfBook.parse(text)
            UserDefaults.standard.set(text, forKey: Keys.books)
        case "error":
            errorMessage = obj["message"] as? String ?? "Unbekannter Fehler"
        case "done":
            var stats: [String: Int] = [:]
            for (k, v) in obj where k != "event" { stats[k] = v as? Int ?? 0 }
            doneStats = stats
        default:
            break
        }
    }

    private func processEnded(code: Int32) {
        if let pipe = outputPipe {
            pipe.fileHandleForReading.readabilityHandler = nil
            let rest = pipe.fileHandleForReading.readDataToEndOfFile()
            if !rest.isEmpty { consume(String(decoding: rest, as: UTF8.self)) }
            if !lineBuffer.isEmpty { handleLine(lineBuffer); lineBuffer = "" }
        }
        process = nil
        outputPipe = nil
        isSyncing = false
        quoteStore.reload()
        refreshLibrary()
        updatePhone()
        currentStep = ""
        progress = nil
        if planetOnly { return }

        if let stats = doneStats, code == 0 {
            let summary = Self.summaryText(stats)
            setSummary("Zuletzt \(Self.shortTime()): \(summary)", failed: (stats["upload_failed"] ?? 0) > 0)
            appendLog("=== Fertig: \(summary) ===")
            notify(title: "Pala synchronisiert", body: summary)
        } else {
            finishWithError(errorMessage ?? "Sync abgebrochen (Code \(code)). Details im Protokoll.")
        }
    }

    private func finishWithError(_ message: String) {
        appendLog("=== Fehler: \(message) ===")
        setSummary("Zuletzt \(Self.shortTime()): Fehler – \(message)", failed: true)
        notify(title: "Pala-Sync fehlgeschlagen", body: message)
    }

    private func setSummary(_ text: String, failed: Bool) {
        lastSummary = text
        lastFailed = failed
        UserDefaults.standard.set(text, forKey: Keys.summary)
        UserDefaults.standard.set(failed, forKey: Keys.failed)
    }

    // MARK: - Helpers

    private func appendLog(_ line: String) {
        logText += line + "\n"
        let entry = line + "\n"
        if let data = entry.data(using: .utf8) {
            if let h = try? FileHandle(forWritingTo: logFileURL) {
                h.seekToEndOfFile()
                h.write(data)
                try? h.close()
            } else {
                try? data.write(to: logFileURL)
            }
        }
    }

    private func notify(title: String, body: String) {
        let content = UNMutableNotificationContent()
        content.title = title
        content.body = body
        let request = UNNotificationRequest(identifier: UUID().uuidString, content: content, trigger: nil)
        UNUserNotificationCenter.current().add(request) { _ in }
    }

    static func summaryText(_ s: [String: Int]) -> String {
        var parts: [String] = []
        let up = s["uploaded"] ?? 0, read = s["deleted_local"] ?? 0
        let removed = s["deleted_pala"] ?? 0, quotes = s["quotes"] ?? 0, failed = s["upload_failed"] ?? 0
        if up > 0 { parts.append(up == 1 ? "1 Buch hochgeladen" : "\(up) Bücher hochgeladen") }
        if read > 0 { parts.append(read == 1 ? "1 gelesenes abgelegt" : "\(read) gelesene abgelegt") }
        if removed > 0 { parts.append("\(removed) vom Pala gelöscht") }
        let repaired = s["repaired"] ?? 0
        if repaired > 0 { parts.append(repaired == 1 ? "1 Buch repariert" : "\(repaired) Bücher repariert") }
        if quotes > 0 { parts.append(quotes == 1 ? "1 neues Zitat" : "\(quotes) neue Zitate") }
        if failed > 0 { parts.append("\(failed) Upload(s) fehlgeschlagen") }
        return parts.isEmpty ? "alles aktuell" : parts.joined(separator: ", ")
    }

    static func prettyName(_ file: String) -> String {
        var n = (file as NSString).lastPathComponent
        for ext in [".txt", ".epub", ".md"] where n.lowercased().hasSuffix(ext) {
            n = String(n.dropLast(ext.count))
        }
        return prettyTitle(n)
    }

    /// "_" and "-" inside a name stand for spaces, as on the Pala. A dash that already
    /// has spaces around it separates title and subtitle and stays.
    static func prettyTitle(_ name: String) -> String {
        let c = Array(name)
        return String(c.indices.map { i -> Character in
            let joins = i > 0 && i + 1 < c.count && c[i - 1] != " " && c[i + 1] != " "
            return c[i] == "_" || (c[i] == "-" && joins) ? " " : c[i]
        })
    }

    static func timestamp() -> String {
        let f = DateFormatter()
        f.dateFormat = "dd.MM.yyyy HH:mm:ss"
        return f.string(from: Date())
    }

    static func shortTime() -> String {
        let f = DateFormatter()
        f.dateFormat = "dd.MM. HH:mm"
        return f.string(from: Date())
    }
}
