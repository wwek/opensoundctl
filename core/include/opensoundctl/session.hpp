/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef OPENSOUNDCTL_SESSION_HPP
#define OPENSOUNDCTL_SESSION_HPP

#include <string>
#include <vector>

#include "opensoundctl/capabilities.hpp"
#include "opensoundctl/gaia_client.hpp"
#include "opensoundctl/profile.hpp"
#include "opensoundctl/result.hpp"
#include "opensoundctl/transport.hpp"

namespace opensoundctl {

enum class SessionState { Disconnected, Connecting, Ready, Failed };

[[nodiscard]] const char* session_state_name(SessionState state) noexcept;

/** High-level facade: ITransport + DeviceProfile -> typed capabilities. */
class Session {
public:
    Session(ITransport& transport, DeviceProfile profile);

    [[nodiscard]] Result connect();
    void close();
    [[nodiscard]] SessionState state() const noexcept { return state_; }
    [[nodiscard]] const DeviceProfile& profile() const noexcept { return profile_; }

    [[nodiscard]] VolumeControl& volume() noexcept { return volume_; }
    [[nodiscard]] EqControl& eq() noexcept { return eq_; }
    [[nodiscard]] UserEqControl& user_eq() noexcept { return user_eq_; }
    [[nodiscard]] BooleanSwitch& bass_boost() noexcept { return bass_boost_; }
    [[nodiscard]] BooleanSwitch& enhancement_3d() noexcept { return enhancement_3d_; }
    [[nodiscard]] SourceControl& source() noexcept { return source_; }
    [[nodiscard]] BooleanSwitch& subwoofer() noexcept { return subwoofer_; }
    BooleanSwitch& safety_mode() noexcept { return safety_mode_; }
    [[nodiscard]] Diagnostics& diagnostics() noexcept { return diagnostics_; }
    [[nodiscard]] GaiaClient& client() noexcept { return client_; }

    /** Aggregate status from TraceInfo and/or individual capability queries. */
    [[nodiscard]] Result status(DeviceStatus& out, std::string& notes);
    [[nodiscard]] Result info(DiagnosticInfo& out, std::string& notes);
    [[nodiscard]] std::vector<std::string> supported_capabilities() const;

private:
    ITransport& transport_;
    DeviceProfile profile_;
    GaiaClient client_;
    SessionState state_{SessionState::Disconnected};
    VolumeControl volume_;
    EqControl eq_;
    UserEqControl user_eq_;
    BooleanSwitch bass_boost_;
    BooleanSwitch enhancement_3d_;
    SourceControl source_;
    BooleanSwitch subwoofer_;
    BooleanSwitch safety_mode_;
    Diagnostics diagnostics_;
};

} // namespace opensoundctl

#endif // OPENSOUNDCTL_SESSION_HPP
