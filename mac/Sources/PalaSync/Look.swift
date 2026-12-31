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
    static let ground = Color(hex: 0x499475)
    static let sand = Color(hex: 0xfaf3e2)
    static let red = Color(hex: 0xde576e)
    static let text = Color(hex: 0x202020)
    static let quiet = Color(hex: 0x6b7472)
    static let radius: CGFloat = 8

    enum Weight: String { case regular = "Regular", medium = "Medium", semibold = "SemiBold", bold = "Bold" }

    static func font(_ size: CGFloat, _ weight: Weight = .medium) -> Font {
        _ = fontsRegistered
        return .custom("Poppins-\(weight.rawValue)", fixedSize: size)
    }

    static let fontsRegistered: Bool = {
        // Development fallback: PALA_FONTS_DIR=/path/to/mac/fonts
        let folder = ProcessInfo.processInfo.environment["PALA_FONTS_DIR"].map { URL(fileURLWithPath: $0) }
            ?? Bundle.main.resourceURL?.appendingPathComponent("fonts")
        let files = folder.flatMap { try? FileManager.default.contentsOfDirectory(at: $0, includingPropertiesForKeys: nil) } ?? []
        let fonts = files.filter { $0.pathExtension == "ttf" }
        return !fonts.isEmpty && fonts.map { CTFontManagerRegisterFontsForURL($0 as CFURL, .process, nil) }.allSatisfy { $0 }
    }()
}

extension Color {
    init(hex: UInt32) {
        self.init(.sRGB, red: Double(hex >> 16 & 255) / 255, green: Double(hex >> 8 & 255) / 255, blue: Double(hex & 255) / 255)
    }
}

/// Green text, on mint under the mouse.
struct LookButton: ButtonStyle {
    /// The main thing to do here: white on green.
    var main = false

    func makeBody(configuration: Configuration) -> some View { Face(configuration: configuration, main: main) }

    private struct Face: View {
        let configuration: Configuration
        let main: Bool
        @State private var hovering = false
        @Environment(\.isEnabled) private var enabled

        var body: some View {
            let hover = hovering && enabled
            configuration.label
                .font(Look.font(11.5))
                .lineLimit(1)
                .foregroundStyle(main ? Color.white : Look.leaf)
                .padding(.horizontal, 10)
                .padding(.vertical, 4)
                .background(RoundedRectangle(cornerRadius: 6)
                    .fill(main ? (hover ? Look.leaf : Look.ground) : hover ? Look.mint : .clear))
                .opacity(enabled ? (configuration.isPressed ? 0.8 : 1) : 0.5)
                .contentShape(Rectangle())
                .onHover { hovering = $0 }
                .animation(.easeInOut(duration: 0.12), value: hovering)
        }
    }
}

/// Round, as in the feedbackplanet onboarding.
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
