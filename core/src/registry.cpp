/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "opensoundctl/registry.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>
#include <utility>

#include "json.hpp"

namespace opensoundctl {

namespace {

using json::Value;

const Value* member(const Value& parent, const char* key) {
    return parent.get(key);
}

bool read_string(const Value& parent, const char* key, std::string& out) {
    const Value* value = member(parent, key);
    if (value == nullptr || value->type != Value::Type::String) {
        return false;
    }
    out = value->text;
    return true;
}

bool read_bool(const Value& parent, const char* key, bool& out) {
    const Value* value = member(parent, key);
    if (value == nullptr || value->type != Value::Type::Boolean) {
        return false;
    }
    out = value->boolean;
    return true;
}

bool read_number(const Value& parent, const char* key, double& out) {
    const Value* value = member(parent, key);
    if (value == nullptr || value->type != Value::Type::Number) {
        return false;
    }
    out = value->number;
    return true;
}

void read_strings(const Value& parent, const char* key, std::vector<std::string>& out) {
    const Value* value = member(parent, key);
    if (value == nullptr || value->type != Value::Type::Array) {
        return;
    }
    for (const Value& item : value->array) {
        if (item.type == Value::Type::String) {
            out.push_back(item.text);
        }
    }
}

bool read_u16_map(const Value& parent, const char* key, std::map<std::string, std::uint16_t>& out) {
    const Value* value = member(parent, key);
    if (value == nullptr) {
        return true;
    }
    if (value->type != Value::Type::Object) {
        return false;
    }
    for (const auto& entry : value->object) {
        if (entry.second.type != Value::Type::Number || entry.second.number < 0 ||
            entry.second.number > 65535.0) {
            return false;
        }
        out[entry.first] = static_cast<std::uint16_t>(entry.second.number);
    }
    return true;
}

bool read_u8_map(const Value& parent, const char* key, std::map<std::string, std::uint8_t>& out) {
    const Value* value = member(parent, key);
    if (value == nullptr) {
        return true;
    }
    if (value->type != Value::Type::Object) {
        return false;
    }
    for (const auto& entry : value->object) {
        if (entry.second.type != Value::Type::Number || entry.second.number < 0 ||
            entry.second.number > 255.0) {
            return false;
        }
        out[entry.first] = static_cast<std::uint8_t>(entry.second.number);
    }
    return true;
}

int match_score(const DeviceProfile& profile, const std::string& name,
                const std::vector<std::string>& uuids, const std::optional<std::uint16_t>& vendor_id) {
    bool uuid_match = false;
    for (const std::string& uuid : uuids) {
        if (std::find(profile.match.service_uuids.begin(), profile.match.service_uuids.end(), uuid) !=
            profile.match.service_uuids.end()) {
            uuid_match = true;
            break;
        }
    }
    // SPP UUID plus at least one name/vendor hint is required: many unrelated
    // devices expose the standard SPP UUID.
    if (!uuid_match) {
        return 0;
    }
    int score = 5;
    for (const std::string& prefix : profile.match.name_prefixes) {
        if (!prefix.empty() && name.rfind(prefix, 0) == 0) {
            score += 10;
            break;
        }
    }
    if (vendor_id && profile.match.vendor_id && *vendor_id == *profile.match.vendor_id) {
        score += 7;
    }
    return score == 5 ? 0 : score;
}

} // namespace

std::filesystem::path default_profile_directory() {
#ifdef OPENSOUNDCTL_PROFILE_DIR
    return std::filesystem::path(OPENSOUNDCTL_PROFILE_DIR);
#else
    return std::filesystem::path("profiles");
#endif
}

Result parse_profile_json(const std::string& text, DeviceProfile& out) {
    Value root;
    std::string error;
    if (!json::parse(text, root, error)) {
        return Result::failure(StatusCode::InvalidArgument, "profile JSON: " + error);
    }
    if (root.type != Value::Type::Object) {
        return Result::failure(StatusCode::InvalidArgument, "profile root must be an object");
    }
    DeviceProfile profile;
    if (!read_string(root, "id", profile.id) || profile.id.empty()) {
        return Result::failure(StatusCode::InvalidArgument, "profile requires non-empty 'id'");
    }
    if (!read_string(root, "display_name", profile.display_name)) {
        profile.display_name = profile.id;
    }
    (void)read_string(root, "notes", profile.notes);

    const Value* match = member(root, "match");
    if (match != nullptr && match->type == Value::Type::Object) {
        read_strings(*match, "name_prefixes", profile.match.name_prefixes);
        read_strings(*match, "service_uuids", profile.match.service_uuids);
        double vendor = 0;
        if (read_number(*match, "vendor_id", vendor) && vendor >= 0 && vendor <= 65535.0) {
            profile.match.vendor_id = static_cast<std::uint16_t>(vendor);
        }
    }

    const Value* capabilities = member(root, "capabilities");
    if (capabilities != nullptr && capabilities->type == Value::Type::Object) {
        (void)read_bool(*capabilities, "volume", profile.capabilities.volume);
        (void)read_bool(*capabilities, "eq", profile.capabilities.eq);
        (void)read_bool(*capabilities, "user_eq", profile.capabilities.user_eq);
        (void)read_bool(*capabilities, "bass_boost", profile.capabilities.bass_boost);
        (void)read_bool(*capabilities, "enhancement_3d", profile.capabilities.enhancement_3d);
        (void)read_bool(*capabilities, "source", profile.capabilities.source);
        (void)read_bool(*capabilities, "subwoofer", profile.capabilities.subwoofer);
        (void)read_bool(*capabilities, "safety_mode", profile.capabilities.safety_mode);
        (void)read_bool(*capabilities, "diagnostics", profile.capabilities.diagnostics);
    }

    const Value* volume = member(root, "volume");
    if (volume != nullptr && volume->type == Value::Type::Object) {
        double minimum = 0;
        double maximum = 0;
        double step = 0;
        if (read_number(*volume, "min", minimum) && minimum >= 0 && minimum <= 255) {
            profile.volume.min = static_cast<std::uint8_t>(minimum);
        }
        if (read_number(*volume, "max", maximum) && maximum >= 0 && maximum <= 255) {
            profile.volume.max = static_cast<std::uint8_t>(maximum);
        }
        if (read_number(*volume, "step", step) && step >= 1 && step <= 255) {
            profile.volume.step = static_cast<std::uint8_t>(step);
        }
    }
    if (profile.volume.min > profile.volume.max || profile.volume.step == 0) {
        return Result::failure(StatusCode::InvalidArgument, "invalid volume range or step");
    }
    if (!read_u16_map(root, "commands", profile.commands)) {
        return Result::failure(StatusCode::InvalidArgument, "profile 'commands' must map to uint16");
    }
    if (!read_u8_map(root, "eq_styles", profile.eq_styles)) {
        return Result::failure(StatusCode::InvalidArgument, "profile 'eq_styles' must map to uint8");
    }
    if (!read_u8_map(root, "sources", profile.sources)) {
        return Result::failure(StatusCode::InvalidArgument, "profile 'sources' must map to uint8");
    }
    out = std::move(profile);
    return Result::success();
}

Result ProfileRegistry::load_file(const std::filesystem::path& file) {
    std::ifstream stream(file);
    if (!stream.is_open()) {
        return Result::failure(StatusCode::IoError, "cannot open profile: " + file.string());
    }
    std::ostringstream buffer;
    buffer << stream.rdbuf();
    DeviceProfile profile;
    Result result = parse_profile_json(buffer.str(), profile);
    if (!result.ok()) {
        return Result::failure(result.code, file.string() + ": " + result.message);
    }
    const auto duplicate = std::find_if(profiles_.begin(), profiles_.end(),
                                        [&profile](const DeviceProfile& existing) {
                                            return existing.id == profile.id;
                                        });
    if (duplicate != profiles_.end()) {
        return Result::failure(StatusCode::InvalidArgument, "duplicate profile id: " + profile.id);
    }
    profiles_.push_back(std::move(profile));
    return Result::success();
}

Result ProfileRegistry::load_directory(const std::filesystem::path& directory) {
    std::error_code error;
    if (!std::filesystem::is_directory(directory, error)) {
        return Result::failure(StatusCode::NotFound, "profile directory not found: " + directory.string());
    }
    std::vector<std::filesystem::path> files;
    for (const auto& entry : std::filesystem::directory_iterator(directory, error)) {
        if (entry.is_regular_file() && entry.path().extension() == ".json") {
            files.push_back(entry.path());
        }
    }
    if (error) {
        return Result::failure(StatusCode::IoError, "cannot enumerate profiles: " + error.message());
    }
    std::sort(files.begin(), files.end());
    for (const auto& file : files) {
        Result result = load_file(file);
        if (!result.ok()) {
            return result;
        }
    }
    return Result::success();
}

std::optional<DeviceProfile> ProfileRegistry::match(const std::string& device_name,
                                                    const std::vector<std::string>& service_uuids,
                                                    const std::optional<std::uint16_t>& vendor_id) const {
    const DeviceProfile* best = nullptr;
    int best_score = 0;
    for (const DeviceProfile& profile : profiles_) {
        const int score = match_score(profile, device_name, service_uuids, vendor_id);
        if (score > best_score) {
            best = &profile;
            best_score = score;
        }
    }
    if (best == nullptr) {
        return std::nullopt;
    }
    return *best;
}

const DeviceProfile* ProfileRegistry::find(const std::string& id) const {
    for (const DeviceProfile& profile : profiles_) {
        if (profile.id == id) {
            return &profile;
        }
    }
    return nullptr;
}

} // namespace opensoundctl
