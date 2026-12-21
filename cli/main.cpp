/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

#include "opensoundctl/registry.hpp"
#include "opensoundctl/session.hpp"
#include "rfcomm_transport.hpp"

namespace {

using namespace opensoundctl;

constexpr const char* kSppUuid = "00001101-0000-1000-8000-00805F9B34FB";

void print_usage() {
    std::cerr << "Usage: osctl list\n"
              << "       osctl connect <mac>\n"
              << "       osctl status\n"
              << "       osctl volume get | volume set <1-31>\n"
              << "       osctl eq get | eq set <flat|pop|rock|jazz|classical|bass|custom>\n"
              << "       osctl info\n";
}

std::filesystem::path state_path() {
    const char* xdg = std::getenv("XDG_STATE_HOME");
    if (xdg != nullptr && *xdg != '\0') {
        return std::filesystem::path(xdg) / "osctl" / "last_device";
    }
    const char* home = std::getenv("HOME");
    if (home != nullptr && *home != '\0') {
        return std::filesystem::path(home) / ".local" / "state" / "osctl" / "last_device";
    }
    return std::filesystem::path("osctl-last-device");
}

void save_last_mac(const std::string& mac) {
    std::error_code error;
    const std::filesystem::path path = state_path();
    std::filesystem::create_directories(path.parent_path(), error);
    if (error) {
        return;
    }
    std::ofstream stream(path);
    if (stream.is_open()) {
        stream << mac << '\n';
    }
}

std::optional<std::string> load_last_mac() {
    std::ifstream stream(state_path());
    if (!stream.is_open()) {
        return std::nullopt;
    }
    std::string mac;
    std::getline(stream, mac);
    std::uint8_t parsed[6]{};
    if (!cli::parse_mac(mac, parsed)) {
        return std::nullopt;
    }
    return mac;
}

int load_profile(DeviceProfile& out) {
    ProfileRegistry registry;
    const Result result = registry.load_directory(default_profile_directory());
    if (!result.ok()) {
        std::cerr << "osctl: " << result.message << '\n';
        return 2;
    }
    const char* override_name = std::getenv("OPENSOUNDCTL_DEVICE_NAME");
    const std::string name = override_name != nullptr ? override_name : "SoundBar";
    const auto matched = registry.match(name, {kSppUuid}, std::nullopt);
    if (!matched) {
        std::cerr << "osctl: no device profile matches '" << name
                  << "'; add a profile in " << default_profile_directory().string() << '\n';
        return 2;
    }
    out = *matched;
    return 0;
}

void print_status(const DeviceStatus& status) {
    if (status.volume) std::cout << "volume: " << static_cast<int>(*status.volume) << '\n';
    if (status.source) std::cout << "source: " << *status.source << '\n';
    if (status.subwoofer_connected) {
        std::cout << "subwoofer: " << (*status.subwoofer_connected ? "connected" : "disconnected") << '\n';
    }
    if (status.safety_mode) {
        std::cout << "safety_mode: " << (*status.safety_mode ? "on" : "off") << '\n';
    }
    if (status.a2dp_connected) {
        std::cout << "a2dp: " << (*status.a2dp_connected ? "connected" : "disconnected") << '\n';
    }
    if (status.avrcp_connected) {
        std::cout << "avrcp: " << (*status.avrcp_connected ? "connected" : "disconnected") << '\n';
    }
}

void print_info(const DiagnosticInfo& info) {
    if (info.api_version) std::cout << "api_version: " << *info.api_version << '\n';
    if (info.module_id) std::cout << "module_id: " << *info.module_id << '\n';
    if (info.application_version) std::cout << "application_version: " << *info.application_version << '\n';
    if (info.rssi) std::cout << "rssi: " << static_cast<int>(*info.rssi) << " dBm\n";
    if (info.battery) std::cout << "battery: " << static_cast<int>(*info.battery) << "%\n";
}

template <typename Action>
int with_session(const std::string& mac, Action&& action) {
    DeviceProfile profile;
    const int profile_status = load_profile(profile);
    if (profile_status != 0) {
        return profile_status;
    }
    cli::RfcommTransport transport(mac);
    Session session(transport, profile);
    const Result connected = session.connect();
    if (!connected.ok()) {
        std::cerr << "osctl: " << connected.message
                  << "; check that " << mac << " is paired and powered on\n";
        return 2;
    }
    save_last_mac(mac);
    const int outcome = action(session);
    session.close();
    return outcome;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        print_usage();
        return 1;
    }
    const std::string command = argv[1];

    if (command == "list") {
        if (argc != 2) {
            print_usage();
            return 1;
        }
        std::string report;
        if (!cli::list_adapters(report)) {
            std::cerr << "osctl: " << report << '\n';
            return 2;
        }
        std::cout << "Bluetooth adapters:\n" << report;
        const auto devices = cli::list_known_devices();
        if (devices.empty()) {
            std::cout << "No paired devices in the local BlueZ cache.\n";
        } else {
            std::cout << "Paired devices:\n";
            for (const auto& device : devices) {
                std::cout << "  " << device << '\n';
            }
        }
        return 0;
    }

    if (command == "connect") {
        if (argc != 3) {
            print_usage();
            return 1;
        }
        std::uint8_t parsed[6]{};
        if (!cli::parse_mac(argv[2], parsed)) {
            std::cerr << "osctl: invalid MAC address '" << argv[2] << "'\n";
            return 1;
        }
        return with_session(argv[2], [](Session& session) {
            std::cout << "connected to profile " << session.profile().id
                      << " (" << session_state_name(session.state()) << ")\n";
            DeviceStatus status;
            std::string notes;
            const Result result = session.status(status, notes);
            if (result.ok()) {
                print_status(status);
            } else {
                std::cout << "connected; status unavailable: " << result.message << '\n';
            }
            return 0;
        });
    }

    if (command == "status" || command == "volume" || command == "eq" || command == "info") {
        const auto mac = load_last_mac();
        if (!mac) {
            std::cerr << "osctl: no saved device; run 'osctl connect <mac>' first\n";
            return 2;
        }
        if (command == "status") {
            if (argc != 2) {
                print_usage();
                return 1;
            }
            return with_session(*mac, [](Session& session) {
                DeviceStatus status;
                std::string notes;
                const Result result = session.status(status, notes);
                if (!result.ok()) {
                    std::cerr << "osctl: " << result.message << '\n';
                    return 1;
                }
                print_status(status);
                if (!notes.empty()) {
                    std::cerr << "osctl: partial status: " << notes << '\n';
                }
                return 0;
            });
        }
        if (command == "info") {
            if (argc != 2) {
                print_usage();
                return 1;
            }
            return with_session(*mac, [](Session& session) {
                DiagnosticInfo info;
                std::string notes;
                const Result result = session.info(info, notes);
                if (!result.ok()) {
                    std::cerr << "osctl: " << result.message << '\n';
                    return 1;
                }
                print_info(info);
                if (!notes.empty()) {
                    std::cerr << "osctl: partial info: " << notes << '\n';
                }
                return 0;
            });
        }
        if (command == "volume") {
            if (argc != 3 || (std::string(argv[2]) != "get" && std::string(argv[2]) != "set")) {
                print_usage();
                return 1;
            }
            const bool is_set = std::string(argv[2]) == "set";
            if (is_set && argc != 4) {
                print_usage();
                return 1;
            }
            int value = 0;
            if (is_set) {
                try {
                    value = std::stoi(argv[3]);
                } catch (const std::exception&) {
                    std::cerr << "osctl: volume must be an integer\n";
                    return 1;
                }
            }
            return with_session(*mac, [is_set, value](Session& session) {
                if (is_set) {
                    if (value < session.volume().spec().min || value > session.volume().spec().max) {
                        std::cerr << "osctl: volume out of range "
                                  << static_cast<int>(session.volume().spec().min) << '-'
                                  << static_cast<int>(session.volume().spec().max) << '\n';
                        return 1;
                    }
                    const Result result = session.volume().set(static_cast<std::uint8_t>(value));
                    if (!result.ok()) {
                        std::cerr << "osctl: " << result.message << '\n';
                        return 1;
                    }
                    std::cout << "volume set to " << value << '\n';
                    return 0;
                }
                std::uint8_t current = 0;
                const Result result = session.volume().get(current);
                if (!result.ok()) {
                    std::cerr << "osctl: " << result.message << '\n';
                    return 1;
                }
                std::cout << static_cast<int>(current) << '\n';
                return 0;
            });
        }
        if (command == "eq") {
            if (argc != 3 || (std::string(argv[2]) != "get" && std::string(argv[2]) != "set")) {
                print_usage();
                return 1;
            }
            const bool is_set = std::string(argv[2]) == "set";
            if (is_set && argc != 4) {
                print_usage();
                return 1;
            }
            return with_session(*mac, [is_set, argv](Session& session) {
                if (is_set) {
                    const Result result = session.eq().set_named(argv[3]);
                    if (!result.ok()) {
                        std::cerr << "osctl: " << result.message << '\n';
                        return 1;
                    }
                    std::cout << "eq set to " << argv[3] << '\n';
                    return 0;
                }
                EqStyle style = EqStyle::Custom;
                const Result result = session.eq().get(style);
                if (!result.ok()) {
                    std::cerr << "osctl: " << result.message << '\n';
                    return 1;
                }
                std::cout << eq_style_name(style) << '\n';
                return 0;
            });
        }
    }

    print_usage();
    return 1;
}
