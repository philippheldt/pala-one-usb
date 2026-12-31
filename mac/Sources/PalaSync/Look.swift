import AppKit
import CoreText
import SwiftUI

/// Colours, fonts and controls in the style of feedbackplanet
/// (css/style.css there, and the colours of its pictures).
enum Look {
    static let page = Color(hex: 0xf7f7f7)
    static let mint = Color(hex: 0xddebe4)
    static let green = Color(hex: 0x78b195)
    /// Green for text; the one above is too light to read in small sizes.
    static let leaf = Color(hex: 0x3f8264)
    static let forest = Color(hex: 0x2e7659)
    static let ground = Color(hex: 0x499475)
    static let sky = Color(hex: 0xd5e8ef)
    static let yellow = Color(hex: 0xffd15e)
    static let sand = Color(hex: 0xfaf3e2)
    static let red = Color(hex: 0xde576e)
    static let text = Color(hex: 0x202020)
    static let quiet = Color(hex: 0x6b7472)
    static let radius: CGFloat = 12

    enum Weight: String { case regular = "Regular", medium = "Medium", semibold = "SemiBold", bold = "Bold" }

    static func font(_ size: CGFloat, _ weight: Weight = .medium) -> Font {
        _ = fontsRegistered
        return .custom("Poppins-\(weight.rawValue)", fixedSize: size)
    }

    /// For numbers, like the points in feedbackplanet.
    static func number(_ size: CGFloat) -> Font {
        _ = fontsRegistered
        return .custom("LuckiestGuy-Regular", fixedSize: size)
    }

    static let fontsRegistered: Bool = {
        // Development fallback: PALA_FONTS_DIR=/path/to/mac/fonts
        let folder = ProcessInfo.processInfo.environment["PALA_FONTS_DIR"].map { URL(fileURLWithPath: $0) }
            ?? Bundle.main.resourceURL?.appendingPathComponent("fonts")
        let files = folder.flatMap { try? FileManager.default.contentsOfDirectory(at: $0, includingPropertiesForKeys: nil) } ?? []
        let fonts = files.filter { $0.pathExtension == "ttf" }
        return !fonts.isEmpty && fonts.map { CTFontManagerRegisterFontsForURL($0 as CFURL, .process, nil) }.allSatisfy { $0 }
    }()

    /// A small picture of a plant (`ma4`, `pi2` ...) from feedbackplanet.
    static func plant(_ name: String) -> some View {
        Image(nsImage: plantImage(name)).resizable().interpolation(.high).scaledToFit().accessibilityHidden(true)
    }

    private static var plants: [String: NSImage] = [:]
    private static func plantImage(_ name: String) -> NSImage {
        if let known = plants[name] { return known }
        let image = PlanetWindow.pageFolder().flatMap { NSImage(contentsOf: $0.appendingPathComponent("art/icons/\(name).png")) } ?? NSImage()
        plants[name] = image
        return image
    }
}

extension Color {
    init(hex: UInt32) {
        self.init(.sRGB, red: Double(hex >> 16 & 255) / 255, green: Double(hex >> 8 & 255) / 255, blue: Double(hex & 255) / 255)
    }
}

/// Mint with green text, the other way round under the mouse.
struct LookButton: ButtonStyle {
    /// The main thing to do here: green from the start.
    var main = false

    func makeBody(configuration: Configuration) -> some View { Face(configuration: configuration, main: main) }

    private struct Face: View {
        let configuration: Configuration
        let main: Bool
        @State private var hovering = false
        @Environment(\.isEnabled) private var enabled

        var body: some View {
            let filled = main != (hovering && enabled)
            configuration.label
                .font(Look.font(12.5))
                .lineLimit(1)
                .foregroundStyle(filled ? Color.white : Look.leaf)
                .padding(.horizontal, 14)
                .padding(.vertical, 8)
                .background(RoundedRectangle(cornerRadius: Look.radius).fill(filled ? Look.ground : Look.mint))
                .opacity(enabled ? (configuration.isPressed ? 0.8 : 1) : 0.5)
                .contentShape(Rectangle())
                .onHover { hovering = $0 }
                .animation(.easeInOut(duration: 0.12), value: hovering)
        }
    }
}

struct LookSwitch: ToggleStyle {
    func makeBody(configuration: Configuration) -> some View {
        Button { configuration.isOn.toggle() } label: {
            HStack(spacing: 8) {
                Capsule().fill(configuration.isOn ? Look.ground : Color(hex: 0xcfd8d4))
                    .frame(width: 30, height: 18)
                    .overlay(alignment: configuration.isOn ? .trailing : .leading) {
                        Circle().fill(.white).padding(3)
                    }
                configuration.label.font(Look.font(12)).foregroundStyle(Look.text)
            }
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .animation(.easeInOut(duration: 0.15), value: configuration.isOn)
        .accessibilityAddTraits(configuration.isOn ? .isSelected : [])
    }
}

/// Thick and round, as in the feedbackplanet onboarding.
struct LookBar: View {
    let value: Double
    var track = Look.mint
    var fill = Look.green

    var body: some View {
        GeometryReader { g in
            Capsule().fill(track)
                .overlay(alignment: .leading) {
                    if value > 0 { Capsule().fill(fill).frame(width: max(g.size.height, g.size.width * min(value, 1))) }
                }
        }
    }
}
