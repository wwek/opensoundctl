/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
package org.opensoundctl.app

import android.Manifest
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothManager
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.PackageManager
import android.os.Build
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.core.content.ContextCompat
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext

data class BluetoothDeviceInfo(val name: String, val address: String)

/** UI-facing state holder. All protocol work is delegated to the JNI/core layer. */
class DeviceRepository(private val context: Context) {
    var profileName by mutableStateOf("")
        private set
    val devices = mutableStateListOf<BluetoothDeviceInfo>()
    var connected by mutableStateOf(false)
        private set
    var busy by mutableStateOf(false)
        private set
    var error by mutableStateOf("")
        private set
    var statusText by mutableStateOf("")
        private set
    var infoText by mutableStateOf("")
        private set

    private var profileJson = ""
    private var transport: SppTransport? = null
    private var handle = 0L
    private var discoveryReceiver: BroadcastReceiver? = null

    fun permissionGranted(): Boolean {
        if (Build.VERSION.SDK_INT < 31) return true
        return ContextCompat.checkSelfPermission(
            context,
            Manifest.permission.BLUETOOTH_CONNECT
        ) == PackageManager.PERMISSION_GRANTED
    }

    fun onPermissionResult() {
        if (permissionGranted()) {
            error = ""
            refreshBondedDevices()
        }
    }

    suspend fun loadProfile() = withContext(Dispatchers.IO) {
        try {
            val asset = context.assets.list("")?.firstOrNull { it.endsWith(".json") }
                ?: throw IllegalStateException("no profile asset found")
            val stream = context.assets.open(asset)
            profileJson = stream.bufferedReader().use { it.readText() }
            profileName = "soundbar_2014_spp"
        } catch (failure: Exception) {
            error = "Cannot load device profile: ${failure.message}"
        }
    }

    fun refreshBondedDevices() {
        if (!permissionGranted()) {
            error = "BLUETOOTH_CONNECT permission is required"
            return
        }
        val adapter = bluetoothAdapter()
        if (adapter == null) {
            error = "No Bluetooth adapter on this device"
            return
        }
        devices.clear()
        try {
            for (device in adapter.bondedDevices) {
                val name = try { device.name ?: "Unknown" } catch (security: SecurityException) {
                    "Unknown"
                }
                devices.add(BluetoothDeviceInfo(name, device.address))
            }
        } catch (security: SecurityException) {
            error = "Bluetooth permission denied"
        }
    }

    fun startDiscovery() {
        val adapter = bluetoothAdapter()
        if (adapter == null || !permissionGranted()) {
            error = "Bluetooth is unavailable or permission is missing"
            return
        }
        stopDiscovery()
        val receiver = object : BroadcastReceiver() {
            override fun onReceive(context: Context, intent: Intent) {
                when (intent.action) {
                    BluetoothDevice.ACTION_FOUND -> {
                        val device: BluetoothDevice? = if (Build.VERSION.SDK_INT >= 33) {
                            intent.getParcelableExtra(
                                BluetoothDevice.EXTRA_DEVICE,
                                BluetoothDevice::class.java
                            )
                        } else {
                            @Suppress("DEPRECATION")
                            intent.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE)
                        }
                        if (device != null) {
                            val name = try { device.name ?: "Unknown" } catch (security: SecurityException) {
                                "Unknown"
                            }
                            val entry = BluetoothDeviceInfo(name, device.address)
                            if (devices.none { it.address == entry.address }) {
                                devices.add(entry)
                            }
                        }
                    }
                    BluetoothAdapter.ACTION_DISCOVERY_FINISHED -> stopDiscovery()
                }
            }
        }
        discoveryReceiver = receiver
        val filter = IntentFilter(BluetoothDevice.ACTION_FOUND)
        filter.addAction(BluetoothAdapter.ACTION_DISCOVERY_FINISHED)
        try {
            if (Build.VERSION.SDK_INT >= 33) {
                context.registerReceiver(receiver, filter, Context.RECEIVER_NOT_EXPORTED)
            } else {
                context.registerReceiver(receiver, filter)
            }
            adapter.cancelDiscovery()
            adapter.startDiscovery()
            error = ""
        } catch (security: SecurityException) {
            error = "Bluetooth discovery permission denied"
            stopDiscovery()
        }
    }

    fun stopDiscovery() {
        val receiver = discoveryReceiver ?: return
        try { context.unregisterReceiver(receiver) } catch (ignored: IllegalArgumentException) { }
        discoveryReceiver = null
    }

    fun connect(address: String) {
        disconnect()
        if (profileJson.isEmpty()) {
            error = "Device profile is not loaded"
            return
        }
        busy = true
        try {
            val activeTransport = SppTransport(context)
            val activeHandle = NativeBridge.create(profileJson, activeTransport)
            if (activeHandle == 0L) {
                error = "Cannot initialise native session"
                return
            }
            activeTransport.attach(activeHandle)
            activeTransport.setRemoteAddress(address)
            if (!NativeBridge.connect(activeHandle)) {
                error = "SPP connect failed for $address"
                NativeBridge.destroy(activeHandle)
                activeTransport.dispose()
                return
            }
            transport = activeTransport
            handle = activeHandle
            connected = true
            error = ""
            refreshStatus()
        } catch (failure: Exception) {
            error = "Connect failed: ${failure.message}"
            disconnect()
        } finally {
            busy = false
        }
    }

    fun disconnect() {
        stopDiscovery()
        // Stop the Kotlin reader first: no JNI pushData may race with destroy().
        transport?.dispose()
        transport = null
        if (handle != 0L) {
            try { NativeBridge.close(handle) } catch (ignored: Exception) { }
            try { NativeBridge.destroy(handle) } catch (ignored: Exception) { }
            handle = 0L
        }
        connected = false
        statusText = ""
        infoText = ""
    }

    fun refreshStatus() {
        if (!connected) return
        try {
            statusText = NativeBridge.status(handle)
            error = ""
        } catch (failure: Exception) {
            error = "Status failed: ${failure.message}"
        }
    }

    fun refreshInfo() {
        if (!connected) return
        try {
            infoText = NativeBridge.info(handle)
            error = ""
        } catch (failure: Exception) {
            error = "Diagnostics failed: ${failure.message}"
        }
    }

    fun readVolume(): Int = callNative(-1) { NativeBridge.volumeGet(handle) }

    fun setVolume(value: Int) {
        callNative(Unit) { NativeBridge.volumeSet(handle, value) }
        refreshStatus()
    }

    fun setEq(style: String) {
        callNative(Unit) { NativeBridge.eqSet(handle, style) }
        refreshStatus()
    }

    fun readEq(): String = callNative("custom") { NativeBridge.eqGet(handle) }

    fun safetyEnabled(): Boolean = callNative(false) { NativeBridge.safetyEnabled(handle) }

    fun setSafety(enabled: Boolean) {
        callNative(Unit) { NativeBridge.safetySet(handle, enabled) }
        refreshStatus()
    }

    fun subwooferConnected(): Boolean = callNative(false) { NativeBridge.subwooferConnected(handle) }

    private fun <T> callNative(fallback: T, action: () -> T): T {
        if (!connected) {
            error = "Not connected"
            return fallback
        }
        return try {
            val value = action()
            error = ""
            value
        } catch (failure: Exception) {
            error = failure.message ?: "Native call failed"
            fallback
        }
    }

    private fun bluetoothAdapter(): BluetoothAdapter? {
        val manager = context.getSystemService(BluetoothManager::class.java) ?: return null
        return manager.adapter
    }
}
