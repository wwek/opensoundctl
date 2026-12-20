/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "json.hpp"

#include <cctype>
#include <cstdlib>
#include <string>
#include <utility>

namespace opensoundctl::json {

namespace {

class Parser {
public:
    explicit Parser(const std::string& input) : input_(input) {}

    bool parse(Value& out, std::string& error) {
        error_.clear();
        skip_space();
        if (!parse_value(out, 0)) {
            error = error_.empty() ? "invalid JSON" : error_;
            return false;
        }
        skip_space();
        if (position_ != input_.size()) {
            error = "trailing characters after JSON value";
            return false;
        }
        return true;
    }

private:
    const std::string& input_;
    std::size_t position_{0};
    std::string error_;

    void skip_space() {
        while (position_ < input_.size() &&
               std::isspace(static_cast<unsigned char>(input_[position_])) != 0) {
            ++position_;
        }
    }

    bool consume(char expected) {
        skip_space();
        if (position_ >= input_.size() || input_[position_] != expected) {
            return false;
        }
        ++position_;
        return true;
    }

    void fail(const std::string& message) {
        if (error_.empty()) {
            error_ = message + " at byte " + std::to_string(position_);
        }
    }

    static void append_utf8(std::string& out, unsigned codepoint) {
        if (codepoint <= 0x7FU) {
            out.push_back(static_cast<char>(codepoint));
        } else if (codepoint <= 0x7FFU) {
            out.push_back(static_cast<char>(0xC0U | (codepoint >> 6)));
            out.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
        } else {
            out.push_back(static_cast<char>(0xE0U | (codepoint >> 12)));
            out.push_back(static_cast<char>(0x80U | ((codepoint >> 6) & 0x3FU)));
            out.push_back(static_cast<char>(0x80U | (codepoint & 0x3FU)));
        }
    }

    bool parse_hex4(unsigned& value) {
        if (position_ + 4 > input_.size()) {
            return false;
        }
        value = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = input_[position_ + static_cast<std::size_t>(i)];
            unsigned digit = 0;
            if (c >= '0' && c <= '9') {
                digit = static_cast<unsigned>(c - '0');
            } else if (c >= 'a' && c <= 'f') {
                digit = static_cast<unsigned>(c - 'a') + 10U;
            } else if (c >= 'A' && c <= 'F') {
                digit = static_cast<unsigned>(c - 'A') + 10U;
            } else {
                return false;
            }
            value = (value << 4) | digit;
        }
        position_ += 4;
        return true;
    }

    bool parse_string(std::string& out) {
        if (!consume('"')) {
            fail("expected string");
            return false;
        }
        out.clear();
        while (position_ < input_.size()) {
            const char c = input_[position_++];
            if (c == '"') {
                return true;
            }
            if (c == '\\') {
                if (position_ >= input_.size()) {
                    fail("unterminated escape sequence");
                    return false;
                }
                const char escaped = input_[position_++];
                switch (escaped) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        unsigned codepoint = 0;
                        if (!parse_hex4(codepoint)) {
                            fail("invalid unicode escape");
                            return false;
                        }
                        append_utf8(out, codepoint);
                        break;
                    }
                    default:
                        fail("unknown escape sequence");
                        return false;
                }
                continue;
            }
            if (static_cast<unsigned char>(c) < 0x20U) {
                fail("control character in string");
                return false;
            }
            out.push_back(c);
        }
        fail("unterminated string");
        return false;
    }

    bool parse_value(Value& out, unsigned depth) {
        if (depth > 32U) {
            fail("JSON nesting too deep");
            return false;
        }
        skip_space();
        if (position_ >= input_.size()) {
            fail("unexpected end of input");
            return false;
        }
        const char c = input_[position_];
        if (c == '"') {
            std::string text;
            if (!parse_string(text)) {
                return false;
            }
            out = Value{};
            out.type = Value::Type::String;
            out.text = std::move(text);
            return true;
        }
        if (c == '{') {
            return parse_object(out, depth);
        }
        if (c == '[') {
            return parse_array(out, depth);
        }
        if (c == 't' || c == 'f' || c == 'n') {
            return parse_keyword(out);
        }
        return parse_number(out);
    }

    bool parse_keyword(Value& out) {
        const auto matches = [this](const char* word) {
            const std::size_t length = std::string(word).size();
            return input_.compare(position_, length, word) == 0;
        };
        out = Value{};
        if (matches("true")) {
            out.type = Value::Type::Boolean;
            out.boolean = true;
            position_ += 4;
            return true;
        }
        if (matches("false")) {
            out.type = Value::Type::Boolean;
            out.boolean = false;
            position_ += 5;
            return true;
        }
        if (matches("null")) {
            out.type = Value::Type::Null;
            position_ += 4;
            return true;
        }
        fail("invalid keyword");
        return false;
    }

    bool parse_number(Value& out) {
        const std::size_t start = position_;
        if (position_ < input_.size() && input_[position_] == '-') {
            ++position_;
        }
        while (position_ < input_.size() && std::isdigit(static_cast<unsigned char>(input_[position_])) != 0) {
            ++position_;
        }
        if (position_ < input_.size() && input_[position_] == '.') {
            ++position_;
            while (position_ < input_.size() && std::isdigit(static_cast<unsigned char>(input_[position_])) != 0) {
                ++position_;
            }
        }
        if (position_ < input_.size() && (input_[position_] == 'e' || input_[position_] == 'E')) {
            ++position_;
            if (position_ < input_.size() && (input_[position_] == '+' || input_[position_] == '-')) {
                ++position_;
            }
            while (position_ < input_.size() && std::isdigit(static_cast<unsigned char>(input_[position_])) != 0) {
                ++position_;
            }
        }
        if (position_ == start) {
            fail("expected value");
            return false;
        }
        const std::string text = input_.substr(start, position_ - start);
        char* end = nullptr;
        const double value = std::strtod(text.c_str(), &end);
        if (end == nullptr || *end != '\0') {
            fail("invalid number");
            return false;
        }
        out = Value{};
        out.type = Value::Type::Number;
        out.number = value;
        return true;
    }

    bool parse_object(Value& out, unsigned depth) {
        out = Value{};
        out.type = Value::Type::Object;
        if (!consume('{')) {
            return false;
        }
        if (consume('}')) {
            return true;
        }
        for (;;) {
            std::string key;
            if (!parse_string(key)) {
                return false;
            }
            if (!consume(':')) {
                fail("expected ':' in object");
                return false;
            }
            Value value;
            if (!parse_value(value, depth + 1)) {
                return false;
            }
            out.object[key] = std::move(value);
            if (consume('}')) {
                return true;
            }
            if (!consume(',')) {
                fail("expected ',' or '}' in object");
                return false;
            }
        }
    }

    bool parse_array(Value& out, unsigned depth) {
        out = Value{};
        out.type = Value::Type::Array;
        if (!consume('[')) {
            return false;
        }
        if (consume(']')) {
            return true;
        }
        for (;;) {
            Value value;
            if (!parse_value(value, depth + 1)) {
                return false;
            }
            out.array.push_back(std::move(value));
            if (consume(']')) {
                return true;
            }
            if (!consume(',')) {
                fail("expected ',' or ']' in array");
                return false;
            }
        }
    }
};

} // namespace

bool parse(const std::string& input, Value& out, std::string& error) {
    Parser parser(input);
    return parser.parse(out, error);
}

} // namespace opensoundctl::json
