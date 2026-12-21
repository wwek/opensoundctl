/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Shared v2 visual components (cards, volume ring, slider, EQ pills, preview,
 * switches, snackbar). No third-party UI libraries.
 */
import SwiftUI

struct AppCard<Content: View>: View {
    private let content: Content

    init(@ViewBuilder content: () -> Content) {
        self.content = content()
    }

    var body: some View {
        content
            .background(
                RoundedRectangle(cornerRadius: 16, style: .continuous)
                    .fill(AppColors.card)
            )
            .overlay(
                RoundedRectangle(cornerRadius: 16, style: .continuous)
                    .stroke(AppColors.outline.opacity(0.55), lineWidth: 1)
            )
    }
}

struct IconBadge: View {
    let systemName: String
    var tint: Color = AppColors.accent
    var background: Color = AppColors.accentSoft
    var size: CGFloat = 44
    var iconSize: CGFloat = 20

    var body: some View {
        ZStack {
            RoundedRectangle(cornerRadius: size * 0.32, style: .continuous)
                .fill(background)
                .frame(width: size, height: size)
            Image(systemName: systemName)
                .font(.system(size: iconSize, weight: .semibold))
                .foregroundStyle(tint)
        }
    }
}

struct SectionHeader: View {
    let key: String

    init(_ key: String) {
        self.key = key
    }

    var body: some View {
        Text(LocalizedStringKey(key))
            .font(AppFonts.labelMedium)
            .kerning(0.6)
            .foregroundStyle(AppColors.textTertiary)
            .textCase(.uppercase)
    }
}

struct StatusDot: View {
    let color: Color

    var body: some View {
        Circle()
            .fill(color)
            .frame(width: 8, height: 8)
    }
}

struct VolumeRing: View {
    let progress: Double

    var body: some View {
        ZStack {
            Circle()
                .trim(from: 0, to: 0.75)
                .stroke(AppColors.track, style: StrokeStyle(lineWidth: 16, lineCap: .round))
                .rotationEffect(.degrees(135))
            if progress > 0.002 {
                Circle()
                    .trim(from: 0, to: 0.75 * progress)
                    .stroke(AppColors.accent.opacity(0.18), style: StrokeStyle(lineWidth: 28, lineCap: .round))
                    .rotationEffect(.degrees(135))
                Circle()
                    .trim(from: 0, to: 0.75 * progress)
                    .stroke(AppColors.accent, style: StrokeStyle(lineWidth: 16, lineCap: .round))
                    .rotationEffect(.degrees(135))
            }
        }
        .animation(.easeOut(duration: 0.36), value: progress)
    }
}

struct ThickSlider: View {
    @Binding var value: Double
    let range: ClosedRange<Double>
    var enabled: Bool = true
    var onEditingChanged: (Bool) -> Void = { _ in }

    @State private var active = false

    private var fraction: Double {
        let span = range.upperBound - range.lowerBound
        guard span > 0 else { return 0 }
        return min(max((value - range.lowerBound) / span, 0), 1)
    }

    var body: some View {
        GeometryReader { geometry in
            Canvas { context, size in
                let thumbRadius: CGFloat = 14
                let trackHeight: CGFloat = 14
                let centerY = size.height / 2
                let startX = thumbRadius
                let endX = max(size.width - thumbRadius, startX + 1)
                let available = endX - startX
                let accent = enabled ? AppColors.accent : AppColors.textTertiary

                let trackRect = CGRect(x: startX, y: centerY - trackHeight / 2,
                                       width: available, height: trackHeight)
                context.fill(Path(roundedRect: trackRect, cornerRadius: trackHeight / 2),
                             with: .color(AppColors.track))

                let activeWidth = available * CGFloat(fraction)
                if activeWidth > 0.5 {
                    let width = min(max(activeWidth, trackHeight), available)
                    let activeRect = CGRect(x: startX, y: centerY - trackHeight / 2,
                                            width: width, height: trackHeight)
                    context.fill(Path(roundedRect: activeRect, cornerRadius: trackHeight / 2),
                                 with: .color(accent))
                }

                let thumbX = startX + available * CGFloat(fraction)
                let halo = CGRect(x: thumbX - thumbRadius - 5, y: centerY - thumbRadius - 5,
                                  width: (thumbRadius + 5) * 2, height: (thumbRadius + 5) * 2)
                context.fill(Path(ellipseIn: halo), with: .color(accent.opacity(0.22)))
                let thumb = CGRect(x: thumbX - thumbRadius, y: centerY - thumbRadius,
                                   width: thumbRadius * 2, height: thumbRadius * 2)
                context.fill(Path(ellipseIn: thumb), with: .color(AppColors.white))
                let dot = CGRect(x: thumbX - 4.5, y: centerY - 4.5, width: 9, height: 9)
                context.fill(Path(ellipseIn: dot), with: .color(accent))
            }
            .contentShape(Rectangle())
            .gesture(
                DragGesture(minimumDistance: 0)
                    .onChanged { gesture in
                        guard enabled else { return }
                        if !active {
                            active = true
                            onEditingChanged(true)
                        }
                        update(at: gesture.location.x, width: geometry.size.width)
                    }
                    .onEnded { _ in
                        guard enabled else { return }
                        active = false
                        onEditingChanged(false)
                    }
            )
        }
        .frame(height: 40)
        .opacity(enabled ? 1 : 0.55)
        .allowsHitTesting(enabled)
        .accessibilityElement()
        .accessibilityLabel(Text("volume_ring_desc"))
        .accessibilityValue(Text("\(Int((fraction * 100).rounded()))%"))
    }

    private func update(at x: CGFloat, width: CGFloat) {
        let thumbRadius: CGFloat = 14
        let startX = thumbRadius
        let available = max(width - thumbRadius * 2, 1)
        let clamped = min(max((x - startX) / available, 0), 1)
        value = range.lowerBound + Double(clamped) * (range.upperBound - range.lowerBound)
    }
}

struct EqPill: View {
    let labelKey: String
    let selected: Bool
    let pending: Bool
    let enabled: Bool
    let action: () -> Void

    private var container: Color {
        if selected { return AppColors.accent }
        if pending { return AppColors.accentSoft }
        return AppColors.elevated
    }

    private var contentColor: Color {
        if selected { return AppColors.onAccent }
        if pending { return AppColors.accent }
        return AppColors.textSecondary
    }

    private var borderColor: Color? {
        if selected { return nil }
        if pending { return AppColors.accent.opacity(0.65) }
        return AppColors.outline
    }

    var body: some View {
        Button(action: action) {
            HStack(spacing: 6) {
                if pending {
                    ProgressView()
                        .progressViewStyle(.circular)
                        .scaleEffect(0.6)
                        .frame(width: 14, height: 14)
                        .tint(AppColors.accent)
                }
                Text(LocalizedStringKey(labelKey))
                    .font(AppFonts.labelLarge)
                    .foregroundStyle(contentColor)
                    .lineLimit(1)
            }
            .padding(.horizontal, 12)
            .padding(.vertical, 9)
            .background(Capsule().fill(container))
            .overlay {
                if let borderColor {
                    Capsule().stroke(borderColor, lineWidth: 1)
                }
            }
        }
        .buttonStyle(.plain)
        .disabled(!enabled)
    }
}

struct EqPreview: View {
    let style: String

    private var bands: [Double] {
        switch style {
        case "pop": return [0.55, 0.78, 0.68, 0.60, 0.52]
        case "rock": return [0.78, 0.62, 0.48, 0.68, 0.82]
        case "jazz": return [0.66, 0.56, 0.52, 0.62, 0.72]
        case "classical": return [0.60, 0.68, 0.56, 0.72, 0.78]
        case "bass": return [0.92, 0.78, 0.52, 0.36, 0.30]
        case "custom": return [0.52, 0.64, 0.48, 0.70, 0.58]
        default: return [0.5, 0.5, 0.5, 0.5, 0.5]
        }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack {
                Text("eq_preview_title")
                    .font(AppFonts.labelSmall)
                    .foregroundStyle(AppColors.textTertiary)
                Spacer()
                Text(LocalizedStringKey(eqLabelKey(style)))
                    .font(AppFonts.labelSmall)
                    .foregroundStyle(AppColors.accent)
            }
            HStack(alignment: .bottom, spacing: 0) {
                ForEach(Array(bands.enumerated()), id: \.offset) { index, band in
                    ZStack(alignment: .bottom) {
                        RoundedRectangle(cornerRadius: 8, style: .continuous)
                            .fill(AppColors.track.opacity(0.55))
                            .frame(width: 26, height: 56)
                        RoundedRectangle(cornerRadius: 8, style: .continuous)
                            .fill(AppColors.accent)
                            .frame(width: 26, height: max(56 * CGFloat(band), 4))
                    }
                    if index != bands.count - 1 {
                        Spacer(minLength: 0)
                    }
                }
            }
            .frame(height: 56)
            .animation(.easeOut(duration: 0.28), value: style)
        }
        .padding(.horizontal, 14)
        .padding(.vertical, 12)
        .background(
            RoundedRectangle(cornerRadius: 12, style: .continuous)
                .fill(AppColors.inset)
        )
    }
}

struct ReadOnlySwitch: View {
    let checked: Bool

    var body: some View {
        ZStack {
            Capsule()
                .fill(checked ? AppColors.accent : AppColors.track)
                .frame(width: 52, height: 32)
            Circle()
                .fill(AppColors.white)
                .frame(width: 26, height: 26)
                .offset(x: checked ? 10 : -10)
        }
        .animation(.easeOut(duration: 0.18), value: checked)
        .accessibilityElement()
        .accessibilityValue(Text(LocalizedStringKey(checked ? "subwoofer_connected" : "subwoofer_disconnected")))
    }
}

struct InfoRow: View {
    let labelKey: String
    let value: String

    var body: some View {
        HStack(alignment: .center, spacing: 12) {
            Text(LocalizedStringKey(labelKey))
                .font(AppFonts.bodyMedium)
                .foregroundStyle(AppColors.textSecondary)
            Spacer(minLength: 8)
            Text(value)
                .font(.system(size: 14, weight: .medium))
                .foregroundStyle(AppColors.textPrimary)
                .multilineTextAlignment(.trailing)
        }
    }
}

struct SnackbarView: View {
    let message: SnackbarMessage
    let onDismiss: () -> Void

    var body: some View {
        HStack(spacing: 10) {
            Image(systemName: "exclamationmark.circle.fill")
                .foregroundStyle(AppColors.error)
            Text(LocalizedStringKey(message.key))
                .font(AppFonts.bodyMedium)
                .foregroundStyle(AppColors.textPrimary)
                .fixedSize(horizontal: false, vertical: true)
            Spacer(minLength: 4)
            Button(action: onDismiss) {
                Image(systemName: "xmark")
                    .font(.system(size: 12, weight: .semibold))
                    .foregroundStyle(AppColors.textSecondary)
            }
            .buttonStyle(.plain)
            .accessibilityLabel(Text("action_dismiss"))
        }
        .padding(.horizontal, 16)
        .padding(.vertical, 14)
        .background(
            RoundedRectangle(cornerRadius: 14, style: .continuous)
                .fill(AppColors.elevated)
        )
        .overlay(
            RoundedRectangle(cornerRadius: 14, style: .continuous)
                .stroke(AppColors.outline.opacity(0.8), lineWidth: 1)
        )
        .shadow(color: Color.black.opacity(0.25), radius: 14, y: 6)
        .padding(.horizontal, 16)
        .padding(.bottom, 12)
    }
}

func eqLabelKey(_ style: String) -> String {
    switch style {
    case "flat": return "eq_flat"
    case "pop": return "eq_pop"
    case "rock": return "eq_rock"
    case "jazz": return "eq_jazz"
    case "classical": return "eq_classical"
    case "bass": return "eq_bass"
    default: return "eq_custom"
    }
}

func sourceLabelKey(_ source: String?) -> String {
    switch source {
    case "bluetooth": return "source_bluetooth"
    case "aux": return "source_aux"
    case "optical": return "source_optical"
    case "coaxial": return "source_coaxial"
    case "tv": return "source_tv"
    default: return "source_unknown"
    }
}
