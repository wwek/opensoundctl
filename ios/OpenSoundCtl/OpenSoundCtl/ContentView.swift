/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * SwiftUI recreation of the Android v2 design DNA: connection page with bridge
 * address, device dashboard (volume ring + slider + EQ pills + enhancement
 * switches), and a detail page with input source and diagnostics.
 */
import Foundation
import SwiftUI

private enum AppScreen {
    case home
    case detail
}

struct ContentView: View {
    @StateObject private var model = AppModel()
    @State private var screen: AppScreen = .home
    @State private var didHandleLaunchArguments = false

    var body: some View {
        ZStack(alignment: .bottom) {
            AppColors.background.ignoresSafeArea()
            VStack(spacing: 0) {
                topBar
                switch screen {
                case .home:
                    HomeContainerView(model: model)
                case .detail:
                    DetailView(model: model, onDisconnected: { screen = .home })
                }
            }
            if let snackbar = model.snackbar {
                SnackbarView(message: snackbar) {
                    model.dismissSnackbar()
                }
                .transition(.move(edge: .bottom).combined(with: .opacity))
                .zIndex(2)
            }
        }
        .animation(.easeOut(duration: 0.2), value: model.snackbar)
        .onAppear {
            guard !didHandleLaunchArguments else { return }
            didHandleLaunchArguments = true
            model.applyLaunchArguments()
            if AppModel.launchOpensDetail {
                screen = .detail
            }
            if AppModel.launchAutoConnects {
                model.connect()
            }
        }
    }

    @ViewBuilder
    private var topBar: some View {
        if screen == .detail {
            HStack(spacing: 4) {
                Button {
                    screen = .home
                } label: {
                    Image(systemName: "arrow.left")
                        .font(.system(size: 18, weight: .semibold))
                        .foregroundStyle(AppColors.textPrimary)
                        .frame(width: 44, height: 44)
                }
                .buttonStyle(.plain)
                .accessibilityLabel(Text("action_back"))
                Text("detail_title")
                    .font(AppFonts.titleLarge)
                    .foregroundStyle(AppColors.textPrimary)
                    .lineLimit(1)
                Spacer()
            }
            .padding(.leading, 8)
            .padding(.trailing, 20)
            .frame(height: 68)
        } else {
            HStack(spacing: 12) {
                ZStack {
                    RoundedRectangle(cornerRadius: 12, style: .continuous)
                        .fill(model.isConnected ? AppColors.accentSoft : AppColors.accent)
                        .frame(width: 40, height: 40)
                    Image(systemName: "hifispeaker.fill")
                        .font(.system(size: 18, weight: .semibold))
                        .foregroundStyle(model.isConnected ? AppColors.accent : AppColors.onAccent)
                }
                VStack(alignment: .leading, spacing: 2) {
                    Text(model.isConnected ? model.deviceName : NSLocalizedString("app_name", comment: ""))
                        .font(AppFonts.titleLarge)
                        .foregroundStyle(AppColors.textPrimary)
                        .lineLimit(1)
                    if model.isConnected {
                        HStack(spacing: 6) {
                            StatusDot(color: AppColors.success)
                            Text("status_connected")
                                .font(AppFonts.bodySmall)
                                .foregroundStyle(AppColors.success)
                        }
                    } else if model.isConnecting {
                        HStack(spacing: 6) {
                            ProgressView()
                                .scaleEffect(0.6)
                                .frame(width: 12, height: 12)
                                .tint(AppColors.accent)
                            Text("status_connecting")
                                .font(AppFonts.bodySmall)
                                .foregroundStyle(AppColors.accent)
                        }
                    } else {
                        Text("app_tagline")
                            .font(AppFonts.bodySmall)
                            .foregroundStyle(AppColors.textSecondary)
                    }
                }
                Spacer()
                Button {
                    screen = .detail
                } label: {
                    Image(systemName: "gearshape.fill")
                        .font(.system(size: 18, weight: .medium))
                        .foregroundStyle(AppColors.textSecondary)
                        .frame(width: 44, height: 44)
                }
                .buttonStyle(.plain)
                .accessibilityLabel(Text("action_settings"))
            }
            .padding(.leading, 20)
            .padding(.trailing, 12)
            .frame(height: 68)
        }
    }
}

private struct HomeContainerView: View {
    @ObservedObject var model: AppModel

    var body: some View {
        if model.isConnected {
            DashboardView(model: model)
        } else {
            ConnectView(model: model)
        }
    }
}

// MARK: - Connection page

private struct ConnectView: View {
    @ObservedObject var model: AppModel

    private var statusKey: String {
        if model.isConnecting { return "status_connecting" }
        return model.isConnected ? "status_connected" : "status_disconnected"
    }

    private var statusColor: Color {
        if model.isConnecting { return AppColors.accent }
        return model.isConnected ? AppColors.success : AppColors.textTertiary
    }

    var body: some View {
        ScrollView {
            VStack(spacing: 0) {
                Spacer().frame(height: 18)

                // Hero mark
                ZStack {
                    Circle()
                        .fill(AppColors.accentSoft)
                        .frame(width: 112, height: 112)
                    Circle()
                        .fill(AppColors.accent)
                        .frame(width: 76, height: 76)
                    Image(systemName: "hifispeaker.fill")
                        .font(.system(size: 32, weight: .semibold))
                        .foregroundStyle(AppColors.onAccent)
                }
                .padding(.bottom, 22)

                Text("connect_title")
                    .font(AppFonts.headlineMedium)
                    .foregroundStyle(AppColors.textPrimary)
                    .multilineTextAlignment(.center)
                Text("connect_subtitle")
                    .font(AppFonts.bodyMedium)
                    .foregroundStyle(AppColors.textSecondary)
                    .multilineTextAlignment(.center)
                    .padding(.top, 8)
                    .padding(.horizontal, 12)
                Spacer().frame(height: 24)

                AppCard {
                    VStack(alignment: .leading, spacing: 12) {
                        SectionHeader("bridge_section_title")
                        VStack(alignment: .leading, spacing: 6) {
                            Text("bridge_host_label")
                                .font(AppFonts.bodySmall)
                                .foregroundStyle(AppColors.textSecondary)
                            TextField("bridge_host_placeholder", text: $model.host)
                                .textInputAutocapitalization(.never)
                                .autocorrectionDisabled(true)
                                .keyboardType(.numbersAndPunctuation)
                                .font(.system(size: 16, weight: .medium))
                                .foregroundStyle(AppColors.textPrimary)
                                .padding(.horizontal, 14)
                                .frame(height: 48)
                                .background(
                                    RoundedRectangle(cornerRadius: 12, style: .continuous)
                                        .fill(AppColors.inset)
                                )
                                .overlay(
                                    RoundedRectangle(cornerRadius: 12, style: .continuous)
                                        .stroke(AppColors.outline, lineWidth: 1)
                                )
                                .disabled(model.isConnecting)
                        }
                        VStack(alignment: .leading, spacing: 6) {
                            Text("bridge_port_label")
                                .font(AppFonts.bodySmall)
                                .foregroundStyle(AppColors.textSecondary)
                            TextField("bridge_port_placeholder", text: $model.port)
                                .keyboardType(.numberPad)
                                .font(.system(size: 16, weight: .medium).monospacedDigit())
                                .foregroundStyle(AppColors.textPrimary)
                                .padding(.horizontal, 14)
                                .frame(height: 48)
                                .background(
                                    RoundedRectangle(cornerRadius: 12, style: .continuous)
                                        .fill(AppColors.inset)
                                )
                                .overlay(
                                    RoundedRectangle(cornerRadius: 12, style: .continuous)
                                        .stroke(AppColors.outline, lineWidth: 1)
                                )
                                .disabled(model.isConnecting)
                        }
                        Button {
                            model.connect()
                        } label: {
                            HStack(spacing: 10) {
                                if model.isConnecting {
                                    ProgressView()
                                        .progressViewStyle(.circular)
                                        .tint(AppColors.textSecondary)
                                } else {
                                    Image(systemName: "link")
                                        .font(.system(size: 16, weight: .semibold))
                                }
                                Text(LocalizedStringKey(model.isConnecting ? "status_connecting" : "action_connect"))
                                    .font(AppFonts.labelLarge)
                            }
                            .foregroundStyle(model.isConnecting ? AppColors.textSecondary : AppColors.onAccent)
                            .frame(maxWidth: .infinity)
                            .frame(height: 54)
                            .background(
                                RoundedRectangle(cornerRadius: 16, style: .continuous)
                                    .fill(model.isConnecting ? AppColors.elevated : AppColors.accent)
                            )
                        }
                        .buttonStyle(.plain)
                        .disabled(model.isConnecting)

                        HStack(spacing: 8) {
                            StatusDot(color: statusColor)
                            Text(LocalizedStringKey(statusKey))
                                .font(AppFonts.bodySmall)
                                .foregroundStyle(statusColor)
                            Spacer()
                            Text("\(model.host):\(model.port)")
                                .font(AppFonts.labelSmall)
                                .foregroundStyle(AppColors.textTertiary)
                                .lineLimit(1)
                        }
                        .padding(.top, 2)
                    }
                    .padding(16)
                }

                Spacer().frame(height: 14)

                AppCard {
                    HStack(alignment: .top, spacing: 12) {
                        IconBadge(systemName: "wifi", size: 40, iconSize: 18)
                        VStack(alignment: .leading, spacing: 4) {
                            Text("bridge_help_title")
                                .font(AppFonts.titleMedium)
                                .foregroundStyle(AppColors.textPrimary)
                            Text("bridge_help_body")
                                .font(AppFonts.bodySmall)
                                .foregroundStyle(AppColors.textSecondary)
                                .fixedSize(horizontal: false, vertical: true)
                        }
                    }
                    .padding(14)
                }

                #if DEBUG
                Spacer().frame(height: 14)
                Button {
                    model.enterDemoMode()
                } label: {
                    VStack(spacing: 3) {
                        Text("demo_preview_action")
                            .font(AppFonts.labelLarge)
                            .foregroundStyle(AppColors.accent)
                        Text("demo_preview_desc")
                            .font(AppFonts.labelSmall)
                            .foregroundStyle(AppColors.textTertiary)
                    }
                    .frame(maxWidth: .infinity)
                    .padding(.vertical, 12)
                    .background(
                        RoundedRectangle(cornerRadius: 14, style: .continuous)
                            .fill(AppColors.accentSoft)
                    )
                    .overlay(
                        RoundedRectangle(cornerRadius: 14, style: .continuous)
                            .stroke(AppColors.accent.opacity(0.35), lineWidth: 1)
                    )
                }
                .buttonStyle(.plain)
                #endif

                Spacer().frame(height: 22)
                Text("disclaimer")
                    .font(AppFonts.labelSmall)
                    .foregroundStyle(AppColors.textTertiary)
                    .multilineTextAlignment(.center)
                    .padding(.horizontal, 6)
                Spacer().frame(height: 32)
            }
            .padding(.horizontal, 20)
        }
        .scrollDismissesKeyboard(.interactively)
    }
}

// MARK: - Dashboard

private struct DashboardView: View {
    @ObservedObject var model: AppModel
    @State private var sliderVolume: Double = 1
    @State private var dragging = false

    private var fraction: Double {
        let span = Double(max(model.volumeMax - 1, 1))
        return min(max((sliderVolume - 1.0) / span, 0), 1)
    }

    private var percent: Int {
        Int((fraction * 100).rounded())
    }

    var body: some View {
        ScrollView {
            VStack(spacing: 0) {
                // Volume instrument card
                AppCard {
                    VStack(spacing: 8) {
                        ZStack {
                            VolumeRing(progress: fraction)
                                .frame(width: 176, height: 176)
                            VStack(spacing: 2) {
                                HStack(alignment: .bottom, spacing: 2) {
                                    Text(verbatim: "\(percent)")
                                        .font(AppFonts.displayLarge)
                                        .foregroundStyle(AppColors.textPrimary)
                                    Text("%")
                                        .font(AppFonts.headlineMedium)
                                        .foregroundStyle(AppColors.textSecondary)
                                        .padding(.bottom, 10)
                                }
                                HStack(spacing: 6) {
                                    if model.savingVolume {
                                        ProgressView()
                                            .scaleEffect(0.55)
                                            .frame(width: 12, height: 12)
                                            .tint(AppColors.accent)
                                    }
                                    Text("volume_title")
                                        .font(AppFonts.labelMedium)
                                        .kerning(0.6)
                                        .foregroundStyle(AppColors.textTertiary)
                                        .textCase(.uppercase)
                                }
                            }
                        }
                        ThickSlider(value: $sliderVolume, range: 1...Double(model.volumeMax),
                                    enabled: !model.isConnecting) { editing in
                            dragging = editing
                            if !editing {
                                model.setVolume(Int(sliderVolume.rounded()))
                            }
                        }
                    }
                    .padding(.horizontal, 20)
                    .padding(.vertical, 16)
                }
                .onAppear {
                    sliderVolume = Double(model.volume)
                }
                .onChange(of: model.volume) { newValue in
                    if !dragging {
                        sliderVolume = Double(newValue)
                    }
                }

                Spacer().frame(height: 14)

                // Equalizer card
                AppCard {
                    VStack(alignment: .leading, spacing: 12) {
                        HStack(alignment: .center) {
                            VStack(alignment: .leading, spacing: 2) {
                                Text("eq_title")
                                    .font(AppFonts.titleMedium)
                                    .foregroundStyle(AppColors.textPrimary)
                                Text("eq_subtitle")
                                    .font(AppFonts.bodySmall)
                                    .foregroundStyle(AppColors.textSecondary)
                            }
                            Spacer()
                            if model.pendingEq != nil {
                                ProgressView()
                                    .scaleEffect(0.75)
                                    .tint(AppColors.accent)
                            }
                        }

                        let rows = [["flat", "pop", "rock", "jazz"], ["classical", "bass", "custom"]]
                        VStack(alignment: .leading, spacing: 8) {
                            ForEach(rows, id: \.self) { row in
                                HStack(spacing: 8) {
                                    ForEach(row, id: \.self) { style in
                                        EqPill(
                                            labelKey: eqLabelKey(style),
                                            selected: model.eqStyle == style && model.pendingEq == nil,
                                            pending: model.pendingEq == style,
                                            enabled: model.pendingEq == nil,
                                            action: { model.setEq(style) }
                                        )
                                    }
                                }
                            }
                        }

                        EqPreview(style: model.eqStyle)
                            .frame(maxWidth: .infinity)
                    }
                    .padding(14)
                }

                Spacer().frame(height: 18)
                HStack {
                    SectionHeader("section_enhancements")
                    Spacer()
                }
                Spacer().frame(height: 8)

                // Subwoofer read-only status card
                AppCard {
                    HStack(spacing: 12) {
                        IconBadge(systemName: "hifispeaker.fill")
                        VStack(alignment: .leading, spacing: 2) {
                            Text("subwoofer_title")
                                .font(AppFonts.titleMedium)
                                .foregroundStyle(AppColors.textPrimary)
                            HStack(spacing: 6) {
                                StatusDot(color: model.subwooferLinked ? AppColors.success : AppColors.textTertiary)
                                Text(LocalizedStringKey(model.subwooferLinked ? "subwoofer_connected" : "subwoofer_disconnected"))
                                    .font(AppFonts.bodySmall)
                                    .foregroundStyle(AppColors.textSecondary)
                            }
                        }
                        Spacer()
                        ReadOnlySwitch(checked: model.subwooferLinked)
                    }
                    .padding(.horizontal, 16)
                    .padding(.vertical, 12)
                }

                Spacer().frame(height: 8)

                // Safety mode toggle card
                AppCard {
                    HStack(spacing: 12) {
                        IconBadge(systemName: "speaker.wave.2.fill")
                        VStack(alignment: .leading, spacing: 2) {
                            Text("safety_title")
                                .font(AppFonts.titleMedium)
                                .foregroundStyle(AppColors.textPrimary)
                            Text("safety_desc")
                                .font(AppFonts.bodySmall)
                                .foregroundStyle(AppColors.textSecondary)
                        }
                        Spacer(minLength: 8)
                        if model.savingSafety {
                            ProgressView()
                                .scaleEffect(0.75)
                                .tint(AppColors.accent)
                        }
                        Toggle("", isOn: Binding(
                            get: { model.safetyMode },
                            set: { model.setSafety($0) }
                        ))
                        .labelsHidden()
                        .tint(AppColors.accent)
                        .disabled(model.savingSafety)
                    }
                    .padding(.horizontal, 16)
                    .padding(.vertical, 12)
                }

                Spacer().frame(height: 32)
            }
            .padding(.horizontal, 20)
            .padding(.top, 4)
        }
    }
}

// MARK: - Detail

private struct DetailView: View {
    @ObservedObject var model: AppModel
    let onDisconnected: () -> Void

    private var hasDiagnostics: Bool {
        let info = model.diagnosticInfo
        return info.firmwareVersion != nil || info.apiVersion != nil ||
            info.moduleId != nil || info.rssi != nil || info.battery != nil
    }

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 0) {
                if model.isConnected {
                    connectedContent
                } else {
                    disconnectedCard
                }
                Spacer().frame(height: 32)
            }
            .padding(.horizontal, 20)
            .padding(.top, 4)
        }
    }

    private var disconnectedCard: some View {
        AppCard {
            VStack(spacing: 10) {
                ZStack {
                    Circle()
                        .fill(AppColors.elevated)
                        .frame(width: 56, height: 56)
                    Image(systemName: "wifi.slash")
                        .font(.system(size: 22, weight: .medium))
                        .foregroundStyle(AppColors.textTertiary)
                }
                Text("status_disconnected")
                    .font(AppFonts.titleMedium)
                    .foregroundStyle(AppColors.textPrimary)
                Text("detail_disconnected_hint")
                    .font(AppFonts.bodySmall)
                    .foregroundStyle(AppColors.textSecondary)
                    .multilineTextAlignment(.center)
            }
            .frame(maxWidth: .infinity)
            .padding(24)
        }
    }

    @ViewBuilder
    private var connectedContent: some View {
        AppCard {
            VStack(alignment: .leading, spacing: 0) {
                HStack(spacing: 14) {
                    IconBadge(systemName: "hifispeaker.fill", size: 52, iconSize: 24)
                    VStack(alignment: .leading, spacing: 4) {
                        Text(model.deviceName)
                            .font(AppFonts.titleLarge)
                            .foregroundStyle(AppColors.textPrimary)
                            .lineLimit(1)
                        HStack(spacing: 6) {
                            StatusDot(color: AppColors.success)
                            Text("status_connected")
                                .font(AppFonts.bodySmall)
                                .foregroundStyle(AppColors.success)
                        }
                    }
                    Spacer()
                }
                .padding(.bottom, 16)
                Divider().overlay(AppColors.outline.opacity(0.65))
                Spacer().frame(height: 14)
                InfoRow(labelKey: "label_connection",
                        value: NSLocalizedString("connection_bridge", comment: ""))
                Spacer().frame(height: 10)
                InfoRow(labelKey: "label_profile",
                        value: model.profileDisplayName.isEmpty
                            ? NSLocalizedString("profile_fallback_name", comment: "")
                            : model.profileDisplayName)
            }
            .padding(18)
        }

        Spacer().frame(height: 20)
        SectionHeader("section_input_source")
        Spacer().frame(height: 10)
        AppCard {
            HStack(spacing: 12) {
                IconBadge(systemName: "tv")
                VStack(alignment: .leading, spacing: 2) {
                    Text("section_input_source")
                        .font(AppFonts.bodySmall)
                        .foregroundStyle(AppColors.textSecondary)
                    Text(LocalizedStringKey(sourceLabelKey(model.source)))
                        .font(AppFonts.titleMedium)
                        .foregroundStyle(AppColors.textPrimary)
                }
                Spacer()
            }
            .padding(16)
        }

        Spacer().frame(height: 20)
        HStack {
            SectionHeader("section_diagnostics")
            Spacer()
            Button {
                model.refreshDiagnostics()
            } label: {
                if model.refreshingDiagnostics {
                    ProgressView()
                        .scaleEffect(0.75)
                        .tint(AppColors.accent)
                        .frame(width: 32, height: 32)
                } else {
                    Image(systemName: "arrow.clockwise")
                        .font(.system(size: 16, weight: .semibold))
                        .foregroundStyle(AppColors.textSecondary)
                        .frame(width: 32, height: 32)
                }
            }
            .buttonStyle(.plain)
            .disabled(model.refreshingDiagnostics)
            .accessibilityLabel(Text("action_refresh_diagnostics"))
        }
        Spacer().frame(height: 6)
        AppCard {
            if !hasDiagnostics {
                Text("diagnostics_empty")
                    .font(AppFonts.bodySmall)
                    .foregroundStyle(AppColors.textTertiary)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .padding(18)
            } else {
                VStack(spacing: 12) {
                    if let version = model.diagnosticInfo.firmwareVersion {
                        InfoRow(labelKey: "diagnostics_firmware", value: version)
                    }
                    if let api = model.diagnosticInfo.apiVersion {
                        InfoRow(labelKey: "diagnostics_api", value: api)
                    }
                    if let module = model.diagnosticInfo.moduleId {
                        InfoRow(labelKey: "diagnostics_module", value: module)
                    }
                    if let rssi = model.diagnosticInfo.rssi {
                        InfoRow(labelKey: "diagnostics_rssi",
                                value: String(format: NSLocalizedString("value_dbm", comment: ""), rssi))
                    }
                    if let battery = model.diagnosticInfo.battery {
                        InfoRow(labelKey: "diagnostics_battery",
                                value: String(format: NSLocalizedString("value_percent", comment: ""), battery))
                    }
                }
                .padding(18)
            }
        }

        Spacer().frame(height: 24)
        Button {
            model.disconnect()
            onDisconnected()
        } label: {
            HStack(spacing: 8) {
                Image(systemName: "power")
                    .font(.system(size: 16, weight: .semibold))
                Text("action_disconnect")
                    .font(AppFonts.labelLarge)
            }
            .foregroundStyle(AppColors.error)
            .frame(maxWidth: .infinity)
            .frame(height: 54)
            .background(
                RoundedRectangle(cornerRadius: 16, style: .continuous)
                    .fill(AppColors.card)
            )
            .overlay(
                RoundedRectangle(cornerRadius: 16, style: .continuous)
                    .stroke(AppColors.error.opacity(0.45), lineWidth: 1)
            )
        }
        .buttonStyle(.plain)
    }
}
