/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Minimal dependency-free JSON reader for device profiles (private to core).
 */
#ifndef OPENSOUNDCTL_JSON_HPP
#define OPENSOUNDCTL_JSON_HPP

#include <map>
#include <string>
#include <vector>

namespace opensoundctl::json {

struct Value {
    enum class Type { Null, Boolean, Number, String, Array, Object };

    Type type{Type::Null};
    bool boolean{false};
    double number{0};
    std::string text;
    std::vector<Value> array;
    std::map<std::string, Value> object;

    [[nodiscard]] const Value* get(const std::string& key) const {
        if (type != Type::Object) {
            return nullptr;
        }
        const auto it = object.find(key);
        return it == object.end() ? nullptr : &it->second;
    }
};

/** Parse one JSON document; returns false and fills `error` on malformed input. */
[[nodiscard]] bool parse(const std::string& input, Value& out, std::string& error);

} // namespace opensoundctl::json

#endif // OPENSOUNDCTL_JSON_HPP
