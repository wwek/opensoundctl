/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef OPENSOUNDCTL_TRANSPORT_HPP
#define OPENSOUNDCTL_TRANSPORT_HPP

#include <chrono>
#include <cstdint>
#include <functional>
#include <vector>

namespace opensoundctl {

using Byte = std::uint8_t;
using Bytes = std::vector<Byte>;

enum class TransportStatus { Ok, Timeout, Closed, Error };

class ITransport {
public:
    /** Unsolicited raw bytes delivered by a platform transport (e.g. GAIA events). */
    using Notification = std::function<void(const Bytes&)>;

    virtual ~ITransport() = default;

    virtual TransportStatus open() = 0;
    virtual void close() = 0;
    [[nodiscard]] virtual bool is_open() const = 0;

    virtual TransportStatus write(const Bytes& data) = 0;
    /** Read whatever is available, waiting at most `timeout`; no frame parsing here. */
    virtual TransportStatus read(Bytes& out, std::chrono::milliseconds timeout) = 0;

    virtual void set_notification(Notification callback) = 0;
};

} // namespace opensoundctl

#endif // OPENSOUNDCTL_TRANSPORT_HPP
