/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef OPENSOUNDCTL_RESULT_HPP
#define OPENSOUNDCTL_RESULT_HPP

#include <string>
#include <utility>

namespace opensoundctl {

enum class StatusCode {
    Ok,
    Unsupported,
    InvalidArgument,
    NotConnected,
    Timeout,
    IoError,
    ProtocolError,
    NotFound
};

struct Result {
    StatusCode code{StatusCode::Ok};
    std::string message;

    Result() = default;
    Result(StatusCode c, std::string m) : code(c), message(std::move(m)) {}

    [[nodiscard]] bool ok() const noexcept { return code == StatusCode::Ok; }

    static Result success() { return Result{}; }
    static Result failure(StatusCode c, std::string m) { return Result(c, std::move(m)); }
};

} // namespace opensoundctl

#endif // OPENSOUNDCTL_RESULT_HPP
