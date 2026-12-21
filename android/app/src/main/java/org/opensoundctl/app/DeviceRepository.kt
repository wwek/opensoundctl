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
import android.os.Handler
import android.os.Looper
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.core.content.ContextCompat
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

data class BluetoothDeviceInfo(val name: String, val address: String)

data class UiMessage(val id: Long, val resId: Int, val arg: String? = null)

data class DeviceStatusInfo(
    val volume: Int? = null,
    val source: String? = null,
    val subwooferConnected: Boolean? = null,
    val safetyEnabled: Boolean? = null,
    val a2dpConnected: Boolean? = null,
    val avrcpConnected: Boolean? = null,
)

data class DiagnosticsInfo(
    val firmwareVersion: String? = null,
    val moduleId: String? = null,
    val apiVersion: String? = null,
    val rssi: Int? = null,
    val battery: Int? = null,
)

/** UI-facing state holder. All protocol work is delegated to the JNI/core layer. */
class DeviceRepository(private val context: Context) {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    private val handler = Handler(Looper.getMainLooper())
    private val nativeLock = Any()
    private var nextMessageId = 1L
    private var demoScanRunnable: Runnable? = null

    var profileName by mutableStateOf("")
        private set
    var profileDisplayName by mutableStateOf("")
        private set
    val devices = mutableStateListOf<BluetoothDeviceInfo>()
    val scanResults = mutableStateListOf<BluetoothDeviceInfo>()
    var connected by mutableStateOf(false)
        private set
    var busy by mutableStateOf(false)
        private set
    var connectingAddress by mutableStateOf<String?>(null)
        private set
    var scanning by mutableStateOf(false)
        private set
    var demoMode by mutableStateOf(false)
        private set
    var deviceName by mutableStateOf("")
        private set
    var volumeLevel by mutableStateOf(1)
        private set
    val volumeMax: Int = 31
    var eqStyle by mutableStateOf("flat")
        private set
    var safetyMode by mutableStateOf(false)
        private set
    var subwooferLinked by mutableStateOf(false)
        private set
    var source by mutableStateOf<String?>(null)
        private set
    var statusInfo by mutableStateOf(DeviceStatusInfo())
        private set
    var diagnosticInfo by mutableStateOf(DiagnosticsInfo())
        private set
    var pendingEq by mutableStateOf<String?>(null)
        private set
    var savingSafety by mutableStateOf(false)
        private set
    var savingVolume by mutableStateOf(false)
        private set
    var refreshingDiagnostics by mutableStateOf(false)
        private set
    var errorMessage by mutableStateOf<UiMessage?>(null)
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
            clearError()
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
            profileDisplayName = parseProfileDisplayName(profileJson)
        } catch (failure: Exception) {
            reportError(R.string.error_profile_load)
        }
    }

    fun refreshBondedDevices() {
        if (!permissionGranted()) {
            reportError(R.string.error_bluetooth_permission)
            return
        }
        val adapter = bluetoothAdapter()
        if (adapter == null) {
            reportError(R.string.error_no_adapter)
            return
        }
        devices.clear()
        try {
            for (device in adapter.bondedDevices) {
                val name = try {
                    device.name ?: context.getString(R.string.device_unknown_name)
                } catch (security: SecurityException) {
                    context.getString(R.string.device_unknown_name)
                }
                devices.add(BluetoothDeviceInfo(name, device.address))
            }
        } catch (security: SecurityException) {
            reportError(R.string.error_bluetooth_denied)
        }
    }

    fun startDiscovery() {
        if (demoMode) {
            startDemoDiscovery()
            return
        }
        val adapter = bluetoothAdapter()
        if (adapter == null) {
            reportError(R.string.error_no_adapter)
            return
        }
        if (!permissionGranted()) {
            reportError(R.string.error_bluetooth_permission)
            return
        }
        stopDiscovery()
        scanResults.clear()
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
                            val name = try {
                                device.name ?: context.getString(R.string.device_unknown_name)
                            } catch (security: SecurityException) {
                                context.getString(R.string.device_unknown_name)
                            }
                            val entry = BluetoothDeviceInfo(name, device.address)
                            if (scanResults.none { it.address == entry.address }) {
                                scanResults.add(entry)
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
            val started = adapter.startDiscovery()
            if (!started) {
                reportError(R.string.error_discovery_failed)
                stopDiscovery()
                return
            }
            scanning = true
            clearError()
        } catch (security: SecurityException) {
            reportError(R.string.error_bluetooth_denied)
            stopDiscovery()
        } catch (failure: Exception) {
            reportError(R.string.error_discovery_failed)
            stopDiscovery()
        }
    }

    fun stopDiscovery() {
        scanning = false
        demoScanRunnable?.let { handler.removeCallbacks(it) }
        demoScanRunnable = null
        val receiver = discoveryReceiver ?: return
        try {
            context.unregisterReceiver(receiver)
        } catch (ignored: IllegalArgumentException) {
        }
        discoveryReceiver = null
    }

    fun connect(address: String) {
        if (busy) return
        disconnect()
        if (profileJson.isEmpty()) {
            reportError(R.string.error_profile_load)
            return
        }
        val matched = (devices + scanResults).firstOrNull { it.address == address }
        val targetName = matched?.name ?: context.getString(R.string.device_unknown_name)
        busy = true
        connectingAddress = address
        scope.launch {
            val outcome = withContext(Dispatchers.IO) {
                try {
                    val activeTransport = SppTransport(context)
                    val activeHandle = synchronized(nativeLock) {
                        NativeBridge.create(profileJson, activeTransport)
                    }
                    if (activeHandle == 0L) {
                        activeTransport.dispose()
                        ConnectOutcome.Failure(R.string.error_session_init)
                    } else {
                        activeTransport.attach(activeHandle)
                        activeTransport.setRemoteAddress(address)
                        val opened = synchronized(nativeLock) {
                            NativeBridge.connect(activeHandle)
                        }
                        if (!opened) {
                            synchronized(nativeLock) { NativeBridge.destroy(activeHandle) }
                            activeTransport.dispose()
                            ConnectOutcome.Failure(R.string.error_connect_failed)
                        } else {
                            transport = activeTransport
                            handle = activeHandle
                            ConnectOutcome.Success
                        }
                    }
                } catch (failure: Exception) {
                    ConnectOutcome.Failure(R.string.error_connect_failed)
                }
            }
            busy = false
            connectingAddress = null
            when (outcome) {
                is ConnectOutcome.Success -> {
                    connected = true
                    deviceName = targetName
                    if (profileDisplayName.isEmpty()) {
                        profileDisplayName = context.getString(R.string.profile_fallback_name)
                    }
                    clearError()
                    readInitialState()
                }
                is ConnectOutcome.Failure -> {
                    reportError(outcome.resId)
                    disconnect()
                }
            }
        }
    }

    fun disconnect() {
        stopDiscovery()
        transport?.dispose()
        transport = null
        synchronized(nativeLock) {
            if (handle != 0L) {
                try {
                    NativeBridge.close(handle)
                } catch (ignored: Exception) {
                }
                try {
                    NativeBridge.destroy(handle)
                } catch (ignored: Exception) {
                }
                handle = 0L
            }
        }
        connected = false
        demoMode = false
        busy = false
        connectingAddress = null
        statusText = ""
        infoText = ""
        statusInfo = DeviceStatusInfo()
        source = null
        diagnosticInfo = DiagnosticsInfo()
        subwooferLinked = false
        safetyMode = false
        pendingEq = null
        savingSafety = false
        savingVolume = false
        refreshingDiagnostics = false
    }

    fun enterDemoMode() {
        disconnect()
        demoMode = true
        connected = true
        deviceName = context.getString(R.string.demo_device_name)
        profileDisplayName = context.getString(R.string.demo_profile_name)
        val demoVolume = 22
        volumeLevel = demoVolume
        eqStyle = "rock"
        safetyMode = false
        subwooferLinked = true
        source = "bluetooth"
        statusInfo = DeviceStatusInfo(
            volume = demoVolume,
            source = "bluetooth",
            subwooferConnected = true,
            safetyEnabled = false,
            a2dpConnected = true,
            avrcpConnected = true,
        )
        diagnosticInfo = DiagnosticsInfo(
            firmwareVersion = "1.2.4",
            moduleId = "1025",
            apiVersion = "1.0",
            rssi = -58,
            battery = 86,
        )
        statusText = ""
        infoText = ""
        clearError()
    }

    fun toggleDemoMode() {
        if (demoMode) disconnect() else enterDemoMode()
    }

    fun refreshStatus() {
        if (!connected) return
        if (demoMode) {
            statusText = ""
            return
        }
        scope.launch {
            val text = withContext(Dispatchers.IO) {
                synchronized(nativeLock) {
                    val active = handle
                    if (active == 0L) null else runCatching { NativeBridge.status(active) }.getOrNull()
                }
            }
            if (!connected) return@launch
            if (text != null) {
                statusText = text
                parseStatus(text)
                clearError()
            } else {
                reportError(R.string.error_status_failed)
            }
        }
    }

    fun refreshInfo() {
        if (!connected) return
        if (refreshingDiagnostics) return
        if (demoMode) {
            refreshingDiagnostics = true
            scope.launch {
                delay(520)
                refreshingDiagnostics = false
            }
            return
        }
        refreshingDiagnostics = true
        scope.launch {
            val text = withContext(Dispatchers.IO) {
                synchronized(nativeLock) {
                    val active = handle
                    if (active == 0L) null else runCatching { NativeBridge.info(active) }.getOrNull()
                }
            }
            refreshingDiagnostics = false
            if (!connected) return@launch
            if (text != null) {
                infoText = text
                parseDiagnostics(text)
                clearError()
            } else {
                reportError(R.string.error_diagnostics_failed)
            }
        }
    }

    fun setVolume(value: Int) {
        if (!connected) {
            reportError(R.string.error_not_connected)
            return
        }
        val target = value.coerceIn(1, volumeMax)
        volumeLevel = target
        if (demoMode) {
            savingVolume = true
            scope.launch {
                delay(320)
                statusInfo = statusInfo.copy(volume = target)
                savingVolume = false
            }
            return
        }
        savingVolume = true
        scope.launch {
            val ok = withContext(Dispatchers.IO) {
                synchronized(nativeLock) {
                    val active = handle
                    if (active == 0L) false else runCatching { NativeBridge.volumeSet(active, target) }.isSuccess
                }
            }
            savingVolume = false
            if (!connected) return@launch
            if (ok) {
                statusInfo = statusInfo.copy(volume = target)
                clearError()
            } else {
                reportError(R.string.error_command_failed)
            }
        }
    }

    fun setEq(style: String) {
        if (!connected) {
            reportError(R.string.error_not_connected)
            return
        }
        if (pendingEq != null) return
        pendingEq = style
        if (demoMode) {
            scope.launch {
                delay(420)
                eqStyle = style
                pendingEq = null
            }
            return
        }
        scope.launch {
            val ok = withContext(Dispatchers.IO) {
                synchronized(nativeLock) {
                    val active = handle
                    if (active == 0L) false else runCatching { NativeBridge.eqSet(active, style) }.isSuccess
                }
            }
            pendingEq = null
            if (!connected) return@launch
            if (ok) {
                eqStyle = style
                clearError()
            } else {
                reportError(R.string.error_command_failed)
            }
        }
    }

    fun setSafety(enabled: Boolean) {
        if (!connected) {
            reportError(R.string.error_not_connected)
            return
        }
        if (savingSafety) return
        savingSafety = true
        if (demoMode) {
            scope.launch {
                delay(450)
                safetyMode = enabled
                statusInfo = statusInfo.copy(safetyEnabled = enabled)
                savingSafety = false
            }
            return
        }
        scope.launch {
            val ok = withContext(Dispatchers.IO) {
                synchronized(nativeLock) {
                    val active = handle
                    if (active == 0L) false else runCatching { NativeBridge.safetySet(active, enabled) }.isSuccess
                }
            }
            savingSafety = false
            if (!connected) return@launch
            if (ok) {
                safetyMode = enabled
                statusInfo = statusInfo.copy(safetyEnabled = enabled)
                clearError()
            } else {
                reportError(R.string.error_command_failed)
            }
        }
    }

    fun readVolume(): Int = if (demoMode) volumeLevel else callNative(-1) { NativeBridge.volumeGet(handle) }

    fun readEq(): String = if (demoMode) eqStyle else callNative("custom") { NativeBridge.eqGet(handle) }

    fun safetyEnabled(): Boolean =
        if (demoMode) safetyMode else callNative(false) { NativeBridge.safetyEnabled(handle) }

    fun subwooferConnected(): Boolean =
        if (demoMode) subwooferLinked else callNative(false) { NativeBridge.subwooferConnected(handle) }

    fun clearError() {
        if (errorMessage != null) errorMessage = null
    }

    fun shutdown() {
        stopDiscovery()
        disconnect()
        scope.cancel()
    }

    private fun readInitialState() {
        scope.launch {
            val snapshot = withContext(Dispatchers.IO) {
                synchronized(nativeLock) {
                    val active = handle
                    if (active == 0L) {
                        null
                    } else {
                        InitialSnapshot(
                            status = runCatching { NativeBridge.status(active) }.getOrNull(),
                            info = runCatching { NativeBridge.info(active) }.getOrNull(),
                            volume = runCatching { NativeBridge.volumeGet(active) }.getOrNull(),
                            eq = runCatching { NativeBridge.eqGet(active) }.getOrNull(),
                            safety = runCatching { NativeBridge.safetyEnabled(active) }.getOrNull(),
                            subwoofer = runCatching { NativeBridge.subwooferConnected(active) }.getOrNull(),
                        )
                    }
                }
            }
            if (!connected || snapshot == null) return@launch
            snapshot.status?.let {
                statusText = it
                parseStatus(it)
            }
            snapshot.info?.let {
                infoText = it
                parseDiagnostics(it)
            }
            snapshot.volume?.takeIf { it >= 1 }?.let { volumeLevel = it.coerceIn(1, volumeMax) }
            snapshot.eq?.let { eqStyle = it }
            snapshot.safety?.let { safetyMode = it }
            snapshot.subwoofer?.let { subwooferLinked = it }
        }
    }

    private fun parseStatus(text: String) {
        val values = parseKeyValues(text)
        val parsedVolume = values["volume"]?.toIntOrNull()
        val parsedSource = values["source"]
        val parsedSubwoofer = values["subwoofer"]?.let { it == "connected" }
        val parsedSafety = values["safety"]?.let { it == "on" }
        val parsedA2dp = values["a2dp"]?.let { it == "connected" }
        val parsedAvrcp = values["avrcp"]?.let { it == "connected" }
        statusInfo = DeviceStatusInfo(
            volume = parsedVolume,
            source = parsedSource,
            subwooferConnected = parsedSubwoofer,
            safetyEnabled = parsedSafety,
            a2dpConnected = parsedA2dp,
            avrcpConnected = parsedAvrcp,
        )
        parsedVolume?.let { volumeLevel = it.coerceIn(1, volumeMax) }
        parsedSource?.let { source = it }
        parsedSubwoofer?.let { subwooferLinked = it }
        parsedSafety?.let { safetyMode = it }
    }

    private fun parseDiagnostics(text: String) {
        val values = parseKeyValues(text)
        diagnosticInfo = DiagnosticsInfo(
            firmwareVersion = values["application_version"]?.takeIf { it.isNotEmpty() },
            moduleId = values["module_id"]?.takeIf { it.isNotEmpty() },
            apiVersion = values["api_version"]?.takeIf { it.isNotEmpty() },
            rssi = values["rssi"]?.toIntOrNull(),
            battery = values["battery"]?.toIntOrNull(),
        )
    }

    private fun parseKeyValues(text: String): Map<String, String> =
        text.lineSequence().mapNotNull { line ->
            val separator = line.indexOf('=')
            if (separator <= 0) {
                null
            } else {
                line.substring(0, separator).trim() to line.substring(separator + 1).trim()
            }
        }.toMap()

    private fun parseProfileDisplayName(json: String): String {
        val display = Regex("\"display_name\"\\s*:\\s*\"([^\"]+)\"")
            .find(json)
            ?.groupValues
            ?.getOrNull(1)
            ?.substringBefore(" (")
            ?.trim()
        return if (display.isNullOrEmpty()) {
            context.getString(R.string.profile_fallback_name)
        } else {
            display
        }
    }

    private fun startDemoDiscovery() {
        stopDiscovery()
        scanResults.clear()
        scanning = true
        clearError()
        val runnable = Runnable {
            if (!demoMode) return@Runnable
            scanResults.add(
                BluetoothDeviceInfo(context.getString(R.string.demo_nearby_device_1), "DEMO:01")
            )
            scanResults.add(
                BluetoothDeviceInfo(context.getString(R.string.demo_nearby_device_2), "DEMO:02")
            )
            scanning = false
            demoScanRunnable = null
        }
        demoScanRunnable = runnable
        handler.postDelayed(runnable, 5000)
    }

    private fun reportError(resId: Int) {
        errorMessage = UiMessage(nextMessageId++, resId)
    }

    private fun <T> callNative(fallback: T, action: () -> T): T {
        if (!connected) {
            reportError(R.string.error_not_connected)
            return fallback
        }
        return try {
            val value = synchronized(nativeLock) { action() }
            clearError()
            value
        } catch (failure: Exception) {
            reportError(R.string.error_command_failed)
            fallback
        }
    }

    private fun bluetoothAdapter(): BluetoothAdapter? {
        val manager = context.getSystemService(BluetoothManager::class.java) ?: return null
        return manager.adapter
    }

    private data class InitialSnapshot(
        val status: String?,
        val info: String?,
        val volume: Int?,
        val eq: String?,
        val safety: Boolean?,
        val subwoofer: Boolean?,
    )

    private sealed class ConnectOutcome {
        object Success : ConnectOutcome()
        class Failure(val resId: Int) : ConnectOutcome()
    }
}
