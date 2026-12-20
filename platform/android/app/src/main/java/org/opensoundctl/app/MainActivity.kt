/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
package org.opensoundctl.app

import android.Manifest
import android.os.Build
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.Divider
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Slider
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TopAppBar
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp

@OptIn(ExperimentalMaterial3Api::class)
class MainActivity : ComponentActivity() {
    private lateinit var repository: DeviceRepository

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        repository = DeviceRepository(applicationContext)
        if (Build.VERSION.SDK_INT >= 31 && !repository.permissionGranted()) {
            requestPermissions(arrayOf(Manifest.permission.BLUETOOTH_CONNECT), 42)
        } else {
            repository.onPermissionResult()
        }
        setContent {
            MaterialTheme {
                Scaffold(
                    topBar = { TopAppBar(title = { Text("OpenSoundCtl") }) }
                ) { padding ->
                    MainScreen(repository, Modifier.padding(padding))
                }
            }
        }
    }

    override fun onRequestPermissionsResult(
        requestCode: Int,
        permissions: Array<out String>,
        grantResults: IntArray
    ) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults)
        if (requestCode == 42) {
            repository.onPermissionResult()
        }
    }

    override fun onDestroy() {
        repository.disconnect()
        super.onDestroy()
    }
}

@Composable
private fun MainScreen(repository: DeviceRepository, modifier: Modifier = Modifier) {
    val scroll = rememberScrollState()
    var volume by remember { mutableFloatStateOf(1f) }
    var eq by remember { mutableStateOf("flat") }
    var safety by remember { mutableStateOf(false) }

    LaunchedEffect(Unit) {
        repository.loadProfile()
        repository.refreshBondedDevices()
    }
    LaunchedEffect(repository.connected) {
        if (repository.connected) {
            volume = repository.readVolume().toFloat().coerceIn(1f, 31f)
            eq = repository.readEq()
            safety = repository.safetyEnabled()
        }
    }

    Column(
        modifier = modifier
            .fillMaxSize()
            .verticalScroll(scroll)
            .padding(16.dp)
    ) {
        Card {
            Column(Modifier.padding(16.dp)) {
                Text("设备 / Devices", style = MaterialTheme.typography.titleMedium)
                Text("Profile: ${repository.profileName}")
                if (!repository.permissionGranted()) {
                    Text("需要 BLUETOOTH_CONNECT 运行时权限")
                }
                Spacer(Modifier.height(8.dp))
                Row {
                    Button(onClick = { repository.refreshBondedDevices() }) { Text("已配对设备") }
                    Spacer(Modifier.width(8.dp))
                    Button(onClick = { repository.startDiscovery() }) { Text("扫描") }
                }
                repository.devices.forEach { device ->
                    OutlinedButton(
                        onClick = { repository.connect(device.address) },
                        modifier = Modifier.padding(top = 4.dp)
                    ) {
                        Text("${device.name}  ${device.address}")
                    }
                }
            }
        }

        Spacer(Modifier.height(12.dp))
        Card {
            Column(Modifier.padding(16.dp)) {
                Text("控制 / Control", style = MaterialTheme.typography.titleMedium)
                Text("连接状态: ${if (repository.connected) "已连接" else "未连接"}")
                if (repository.connected) {
                    Spacer(Modifier.height(8.dp))
                    Text("音量 (1-31): ${volume.toInt()}")
                    Slider(
                        value = volume,
                        onValueChange = { volume = it },
                        onValueChangeFinished = { repository.setVolume(volume.toInt()) },
                        valueRange = 1f..31f,
                        steps = 29
                    )
                    Divider()
                    Text("EQ: $eq")
                    val styles = listOf("flat", "pop", "rock", "jazz", "classical", "bass")
                    styles.forEach { style ->
                        OutlinedButton(onClick = {
                            repository.setEq(style)
                            eq = style
                        }) { Text(style) }
                    }
                    Divider()
                    Row {
                        Text("低音炮: ${if (repository.subwooferConnected()) "已连接" else "未连接"}")
                    }
                    Row {
                        Text("安全模式")
                        Switch(checked = safety, onCheckedChange = {
                            safety = it
                            repository.setSafety(it)
                        })
                    }
                    Spacer(Modifier.height(8.dp))
                    Row {
                        Button(onClick = { repository.refreshStatus() }) { Text("状态") }
                        Spacer(Modifier.width(8.dp))
                        Button(onClick = { repository.refreshInfo() }) { Text("诊断") }
                        Spacer(Modifier.width(8.dp))
                        Button(onClick = {
                            repository.disconnect()
                            volume = 1f
                        }) { Text("断开") }
                    }
                }
            }
        }

        Spacer(Modifier.height(12.dp))
        Card {
            Column(Modifier.padding(16.dp)) {
                Text("状态 / Status", style = MaterialTheme.typography.titleMedium)
                Text(if (repository.statusText.isEmpty()) "无数据" else repository.statusText)
                Divider()
                Text("诊断 / Diagnostics", style = MaterialTheme.typography.titleMedium)
                Text(if (repository.infoText.isEmpty()) "无数据" else repository.infoText)
            }
        }
        if (repository.error.isNotEmpty()) {
            Spacer(Modifier.height(12.dp))
            Text("错误: ${repository.error}", color = MaterialTheme.colorScheme.error)
        }
        if (repository.busy) {
            Text("连接中…")
        }
    }
}
