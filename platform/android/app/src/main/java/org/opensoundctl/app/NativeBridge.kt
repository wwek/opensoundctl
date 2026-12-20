/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
package org.opensoundctl.app

/** Thin JNI facade over the C++20 core Session. */
object NativeBridge {
    init {
        System.loadLibrary("opensoundctl_jni")
    }

    external fun create(profileJson: String, transport: SppTransport): Long
    external fun destroy(handle: Long)
    external fun pushData(handle: Long, data: ByteArray)

    external fun connect(handle: Long): Boolean
    external fun close(handle: Long)

    external fun volumeGet(handle: Long): Int
    external fun volumeSet(handle: Long, value: Int)
    external fun volumeStep(handle: Long, delta: Int)
    external fun eqGet(handle: Long): String
    external fun eqSet(handle: Long, style: String)
    external fun rawRequest(handle: Long, command: Int, payload: ByteArray): ByteArray

    /** Newline-separated key=value lines. */
    external fun status(handle: Long): String
    external fun info(handle: Long): String
    external fun subwooferConnected(handle: Long): Boolean
    external fun safetyEnabled(handle: Long): Boolean
    external fun safetySet(handle: Long, enabled: Boolean)
}
