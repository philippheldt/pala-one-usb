import SwiftUI
import AppKit
import UserNotifications

@main
struct PalaSyncApp: App {
    @NSApplicationDelegateAdaptor(AppDelegate.self) private var delegate
    @ObservedObject private var model = SyncModel.shared

    var body: some Scene {
        MenuBarExtra {
            MenuContent()
                .environmentObject(model)
        } label: {
            Image(systemName: model.menuIcon)
        }
        .menuBarExtraStyle(.menu)
        .commands {
            // The same menu again: next to a notch the symbol above may not be visible
            CommandMenu("Pala") {
                MenuContent(showsQuit: false)
                    .environmentObject(model)
            }
        }
    }
}

/// Opens the window, and shows the planet while the Pala is plugged in.
final class AppDelegate: NSObject, NSApplicationDelegate {
    func applicationDidFinishLaunching(_ notification: Notification) {
        let model = SyncModel.shared
        UNUserNotificationCenter.current().requestAuthorization(options: [.alert, .sound]) { _, _ in }
        model.onConnectionChange = { connected in
            if connected {
                if model.showPlanetOnConnect { PlanetWindow.shared.show(model: model, automatic: true) }
            } else {
                PlanetWindow.shared.hideIfAutomatic()
            }
        }
        // Stay quiet when macOS starts the app at login
        let event = NSAppleEventManager.shared().currentAppleEvent
        let atLogin = event?.eventID == AEEventID(kAEOpenApplication) &&
            event?.paramDescriptor(forKeyword: AEKeyword(keyAEPropData))?.enumCodeValue == OSType(keyAELaunchedAsLogInItem)
        if !atLogin {
            MainWindow.show(model: model)
            openPlanet()
        }
    }

    /// The app is opened again while it is running.
    func applicationShouldHandleReopen(_ sender: NSApplication, hasVisibleWindows flag: Bool) -> Bool {
        MainWindow.show(model: SyncModel.shared)
        SyncModel.shared.fetchPlanet()
        return false
    }

    /// Closing the window must not stop the automatic sync.
    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool { false }

    /// Right click on the Dock icon. macOS adds "Beenden" itself.
    func applicationDockMenu(_ sender: NSApplication) -> NSMenu? {
        let model = SyncModel.shared
        let menu = NSMenu()
        menu.autoenablesItems = false
        func add(_ title: String, _ action: Selector?, enabled: Bool = true, on: Bool = false) {
            let item = NSMenuItem(title: title, action: action, keyEquivalent: "")
            item.target = self
            item.isEnabled = enabled && action != nil
            item.state = on ? .on : .off
            menu.addItem(item)
        }
        add(model.statusLine, nil)
        if let summary = model.lastSummary { add(summary, nil) }
        menu.addItem(.separator())
        add("Bücher und Zitate", #selector(dockMain))
        add("Leseplanet anzeigen", #selector(dockPlanet))
        add("Jetzt synchronisieren", #selector(dockSync), enabled: !model.isSyncing)
        add("Protokoll anzeigen", #selector(dockLog))
        menu.addItem(.separator())
        add("Sync-Ordner wählen …", #selector(dockFolder))
        add("Automatisch beim Anstecken", #selector(dockAutoSync), on: model.autoSync)
        add("Leseplanet beim Anstecken zeigen", #selector(dockShowPlanet), on: model.showPlanetOnConnect)
        add("Beim Anmelden starten", #selector(dockLogin), on: model.launchAtLogin)
        return menu
    }

    @objc private func dockMain() { MainWindow.show(model: SyncModel.shared) }
    @objc private func dockPlanet() { openPlanet() }
    @objc private func dockSync() { SyncModel.shared.startSync() }
    @objc private func dockLog() { LogWindow.show(model: SyncModel.shared) }
    @objc private func dockFolder() { SyncModel.shared.chooseFolder() }
    @objc private func dockAutoSync() { SyncModel.shared.autoSync.toggle() }
    @objc private func dockShowPlanet() { SyncModel.shared.showPlanetOnConnect.toggle() }
    @objc private func dockLogin() { SyncModel.shared.setLaunchAtLogin(!SyncModel.shared.launchAtLogin) }

    private func openPlanet() {
        PlanetWindow.shared.show(model: SyncModel.shared, automatic: false)
        SyncModel.shared.fetchPlanet()
    }
}

/// The log window is managed with AppKit so it never opens by itself at
/// launch (a SwiftUI `Window` scene would).
enum LogWindow {
    private static var window: NSWindow?

    static func show(model: SyncModel) {
        if window == nil {
            let w = NSWindow(
                contentRect: NSRect(x: 0, y: 0, width: 620, height: 420),
                styleMask: [.titled, .closable, .miniaturizable, .resizable],
                backing: .buffered,
                defer: false
            )
            w.title = "Protokoll"
            w.isReleasedWhenClosed = false
            w.contentView = NSHostingView(rootView: LogView().environmentObject(model))
            w.center()
            window = w
        }
        NSApp.activate(ignoringOtherApps: true)
        window?.makeKeyAndOrderFront(nil)
    }
}

struct MenuContent: View {
    @EnvironmentObject var model: SyncModel
    var showsQuit = true

    var body: some View {
        Text(model.statusLine)
        if let summary = model.lastSummary {
            Text(summary)
        }

        Divider()

        Button("Bücher und Zitate") {
            MainWindow.show(model: model)
        }
        .keyboardShortcut("b")

        Button(model.isSyncing ? "Synchronisiert …" : "Jetzt synchronisieren") {
            model.startSync()
        }
        .keyboardShortcut("s")
        .disabled(model.isSyncing)

        Button("Leseplanet anzeigen") {
            PlanetWindow.shared.show(model: model, automatic: false)
            model.fetchPlanet()
        }
        .keyboardShortcut("p")

        Button("Protokoll anzeigen") {
            LogWindow.show(model: model)
        }

        Divider()

        if let folder = model.sourceFolder {
            Text("Ordner: \(folder.lastPathComponent)")
        }
        Button("Sync-Ordner wählen …") {
            model.chooseFolder()
        }
        Toggle("Automatisch beim Anstecken", isOn: $model.autoSync)
        Toggle("Leseplanet beim Anstecken zeigen", isOn: $model.showPlanetOnConnect)
        Toggle("Beim Anmelden starten", isOn: Binding(
            get: { model.launchAtLogin },
            set: { model.setLaunchAtLogin($0) }
        ))

        if showsQuit {
            Divider()

            Button("Pala Sync beenden") {
                NSApp.terminate(nil)
            }
            .keyboardShortcut("q")
        }
    }
}

struct LogView: View {
    @EnvironmentObject var model: SyncModel

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack(alignment: .firstTextBaseline) {
                VStack(alignment: .leading, spacing: 2) {
                    Text(model.statusLine).font(.headline)
                    if let summary = model.lastSummary {
                        Text(summary).font(.subheadline).foregroundStyle(.secondary)
                    }
                }
                Spacer()
                Button(model.isSyncing ? "Synchronisiert …" : "Jetzt synchronisieren") {
                    model.startSync()
                }
                .disabled(model.isSyncing)
            }

            if model.isSyncing {
                if let p = model.progress {
                    ProgressView(value: p) { Text(model.currentStep) }
                } else {
                    ProgressView { Text(model.currentStep) }
                }
            }

            ScrollViewReader { proxy in
                ScrollView {
                    Text(model.logText.isEmpty ? "Noch kein Sync in dieser Sitzung." : model.logText)
                        .font(.system(.caption, design: .monospaced))
                        .textSelection(.enabled)
                        .frame(maxWidth: .infinity, alignment: .leading)
                        .padding(8)
                    Color.clear.frame(height: 1).id("bottom")
                }
                .background(Color(nsColor: .textBackgroundColor))
                .clipShape(RoundedRectangle(cornerRadius: 6))
                .onChange(of: model.logText) { _ in
                    proxy.scrollTo("bottom", anchor: .bottom)
                }
            }

            HStack {
                if let folder = model.sourceFolder {
                    Text(folder.path).font(.caption).foregroundStyle(.secondary).lineLimit(1).truncationMode(.middle)
                }
                Spacer()
                Button("Ordner wählen …") { model.chooseFolder() }
                Button("Protokolldatei") { model.revealLogFile() }
            }
        }
        .padding()
        .frame(minWidth: 520, minHeight: 360)
    }
}
