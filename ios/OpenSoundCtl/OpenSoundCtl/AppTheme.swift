/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Design DNA v2: deep surfaces, one energy-orange accent, high-contrast
 * numerals. Colours adapt to light/dark appearance; the dark palette is the
 * primary reference (see docs/ui-design.md).
 */
import SwiftUI
import UIKit

enum AppColors {
    static let background = dynamic(light: 0xF6F7F9, dark: 0x0F1115)
    static let card = dynamic(light: 0xFFFFFF, dark: 0x1A1D23)
    static let elevated = dynamic(light: 0xEEF1F5, dark: 0x232730)
    static let inset = dynamic(light: 0xF0F2F5, dark: 0x14171C)
    static let outline = dynamic(light: 0xD9DEE7, dark: 0x2D323D)
    static let track = dynamic(light: 0xE1E5EC, dark: 0x2A2F39)
    static let textPrimary = dynamic(light: 0x12151A, dark: 0xF5F7FA)
    static let textSecondary = dynamic(light: 0x4F5867, dark: 0xA4ABB8)
    static let textTertiary = dynamic(light: 0x7B8494, dark: 0x737B8A)
    static let accent = Color(uiColor: UIColor(hex: 0xFF7A1A))
    static let accentSoft = Color(uiColor: UIColor(hex: 0xFF7A1A, alpha: 0.16))
    static let onAccent = Color(uiColor: UIColor(hex: 0x1A1208))
    static let success = dynamic(light: 0x1C9F5C, dark: 0x35D07F)
    static let error = dynamic(light: 0xD93A3A, dark: 0xFF5C5C)
    static let errorSoft = Color(uiColor: UIColor(hex: 0xFF5C5C, alpha: 0.16))
    static let white = Color.white

    private static func dynamic(light: UInt32, dark: UInt32) -> Color {
        Color(uiColor: UIColor { traits in
            traits.userInterfaceStyle == .dark
                ? UIColor(hex: dark)
                : UIColor(hex: light)
        })
    }
}

extension UIColor {
    convenience init(hex: UInt32, alpha: CGFloat = 1) {
        let red = CGFloat((hex >> 16) & 0xFF) / 255.0
        let green = CGFloat((hex >> 8) & 0xFF) / 255.0
        let blue = CGFloat(hex & 0xFF) / 255.0
        self.init(red: red, green: green, blue: blue, alpha: alpha)
    }
}

enum AppFonts {
    static let displayLarge = Font.system(size: 64, weight: .bold).monospacedDigit()
    static let headlineMedium = Font.system(size: 24, weight: .semibold)
    static let titleLarge = Font.system(size: 20, weight: .semibold)
    static let titleMedium = Font.system(size: 16, weight: .medium)
    static let bodyLarge = Font.system(size: 15, weight: .regular)
    static let bodyMedium = Font.system(size: 14, weight: .regular)
    static let bodySmall = Font.system(size: 12, weight: .regular)
    static let labelLarge = Font.system(size: 14, weight: .semibold)
    static let labelMedium = Font.system(size: 12, weight: .medium)
    static let labelSmall = Font.system(size: 11, weight: .medium)
}
