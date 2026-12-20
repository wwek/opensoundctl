/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
package org.opensoundctl.app

import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothSocket
import android.content.Context
import kotlinx.coroutines.CoroutineExceptionHandler
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.launch
import java.io.IOException
import java.util.UUID

/** Android Classic Bluetooth SPP transport. Called from the native JNI bridge. */
class SppTransport(private val context: Context) {
    companion object {
        const val SPP_UUID = "00001101-0000-1000-8000-00805F9B34FB"
    }

    private val scope = CoroutineScope(
        Dispatchers.IO + SupervisorJob() + CoroutineExceptionHandler { _, _ -> }
    )
    private var socket: BluetoothSocket? = null
    private var nativeHandle = 0L
    private var reading = false

    fun attach(handle: Long) {
        nativeHandle = handle
    }

    fun addressFromBluetoothDevice(device: BluetoothDevice): String = device.address

    fun nativeOpen(): Boolean {
        if (socket != null) return true
        val manager = context.getSystemService(BluetoothManager::class.java) ?: return false
        val adapter: BluetoothAdapter = manager.adapter ?: return false
        if (!adapter.isEnabled) return false
        val remote: BluetoothDevice = try {
            adapter.getRemoteDevice(pendingAddress ?: return false)
        } catch (security: SecurityException) {
            return false
        }
        val created: BluetoothSocket = try {
            remote.createRfcommSocketToServiceRecord(UUID.fromString(SPP_UUID))
        } catch (error: IOException) {
            return false
        } catch (security: SecurityException) {
            return false
        }
        return try {
            adapter.cancelDiscovery()
            created.connect()
            socket = created
            startReader(created)
            true
        } catch (error: IOException) {
            try { created.close() } catch (ignored: IOException) { }
            false
        } catch (security: SecurityException) {
            false
        }
    }

    fun nativeClose(): Boolean {
        reading = false
        val active = socket ?: return true
        socket = null
        return try {
            active.close()
            true
        } catch (error: IOException) {
            false
        }
    }

    fun nativeIsOpen(): Boolean = socket != null

    fun nativeWrite(data: ByteArray): Boolean {
        val active = socket ?: return false
        return try {
            active.outputStream.write(data)
            active.outputStream.flush()
            true
        } catch (error: IOException) {
            false
        } catch (security: SecurityException) {
            false
        }
    }

    fun setRemoteAddress(address: String) {
        pendingAddress = address
    }

    private fun startReader(active: BluetoothSocket) {
        reading = true
        scope.launch {
            val buffer = ByteArray(4096)
            while (reading) {
                try {
                    val count = active.inputStream.read(buffer)
                    if (count > 0 && nativeHandle != 0L) {
                        NativeBridge.pushData(nativeHandle, buffer.copyOf(count))
                    }
                } catch (error: IOException) {
                    break
                } catch (security: SecurityException) {
                    break
                }
            }
        }
    }

    fun dispose() {
        nativeClose()
        scope.cancel()
    }

    private var pendingAddress: String? = null
}
