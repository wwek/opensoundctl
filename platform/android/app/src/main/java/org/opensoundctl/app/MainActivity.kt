/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
package org.opensoundctl.app

import android.Manifest
import android.content.pm.ApplicationInfo
import android.os.Build
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.ArrowBack
import androidx.compose.material.icons.filled.Lock
import androidx.compose.material.icons.filled.Refresh
import androidx.compose.material.icons.filled.Search
import androidx.compose.material.icons.filled.Settings
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Snackbar
import androidx.compose.material3.SnackbarDuration
import androidx.compose.material3.SnackbarHost
import androidx.compose.material3.SnackbarHostState
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.toArgb
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.core.view.WindowCompat
import kotlin.math.roundToInt

private val EQ_STYLES = listOf("flat", "pop", "rock", "jazz", "classical", "bass", "custom")

private enum class Screen { Home, Scan, Detail }

class MainActivity : ComponentActivity() {
    private lateinit var repository: DeviceRepository
    private val requestBluetoothConnect =
        registerForActivityResult(ActivityResultContracts.RequestPermission()) { _ ->
            repository.onPermissionResult()
        }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.statusBarColor = AppColors.Background.toArgb()
        window.navigationBarColor = AppColors.Background.toArgb()
        WindowCompat.getInsetsController(window, window.decorView).apply {
            isAppearanceLightStatusBars = false
            isAppearanceLightNavigationBars = false
        }
        repository = DeviceRepository(applicationContext)
        if (Build.VERSION.SDK_INT >= 31 && !repository.permissionGranted()) {
            requestBluetoothConnect.launch(Manifest.permission.BLUETOOTH_CONNECT)
        } else {
            repository.onPermissionResult()
        }
        setContent {
            OpenSoundCtlTheme {
                AppRoot(
                    repository = repository,
                    onRequestPermission = {
                        if (Build.VERSION.SDK_INT >= 31) {
                            requestBluetoothConnect.launch(Manifest.permission.BLUETOOTH_CONNECT)
                        }
                    },
                )
            }
        }
    }

    override fun onDestroy() {
        repository.shutdown()
        super.onDestroy()
    }
}

@Composable
private fun AppRoot(repository: DeviceRepository, onRequestPermission: () -> Unit) {
    val context = androidx.compose.ui.platform.LocalContext.current
    val snackbarHostState = remember { SnackbarHostState() }
    var screenName by rememberSaveable { mutableStateOf(Screen.Home.name) }
    val screen = remember(screenName) {
        Screen.values().firstOrNull { it.name == screenName } ?: Screen.Home
    }
    val debugBuild = remember(context) {
        (context.applicationInfo.flags and ApplicationInfo.FLAG_DEBUGGABLE) != 0
    }
    val navigate: (Screen) -> Unit = { screenName = it.name }

    LaunchedEffect(Unit) {
        repository.loadProfile()
        repository.refreshBondedDevices()
    }
    LaunchedEffect(repository.connected) {
        if (repository.connected && !repository.demoMode && screen == Screen.Scan) {
            navigate(Screen.Home)
        }
    }
    LaunchedEffect(repository.errorMessage?.id) {
        val message = repository.errorMessage ?: return@LaunchedEffect
        val text = if (message.arg != null) {
            context.getString(message.resId, message.arg)
        } else {
            context.getString(message.resId)
        }
        snackbarHostState.showSnackbar(message = text, duration = SnackbarDuration.Short)
        if (repository.errorMessage?.id == message.id) {
            repository.clearError()
        }
    }
    BackHandler(enabled = screen != Screen.Home) {
        navigate(Screen.Home)
    }

    Scaffold(
        containerColor = AppColors.Background,
        snackbarHost = {
            SnackbarHost(hostState = snackbarHostState) { data ->
                Snackbar(
                    snackbarData = data,
                    modifier = Modifier.padding(horizontal = 16.dp, vertical = 8.dp),
                    shape = RoundedCornerShape(14.dp),
                    containerColor = AppColors.Elevated,
                    contentColor = AppColors.TextPrimary,
                    actionColor = AppColors.Accent,
                )
            }
        },
        topBar = {
            when (screen) {
                Screen.Home -> HomeTopBar(
                    repository = repository,
                    onSettings = { navigate(Screen.Detail) },
                )
                Screen.Scan -> BackTopBar(
                    title = stringResource(R.string.scan_title),
                    onBack = { navigate(Screen.Home) },
                )
                Screen.Detail -> BackTopBar(
                    title = stringResource(R.string.detail_title),
                    onBack = { navigate(Screen.Home) },
                )
            }
        },
    ) { padding ->
        Box(modifier = Modifier.fillMaxSize().padding(padding)) {
            when (screen) {
                Screen.Home -> HomeScreen(
                    repository = repository,
                    debugBuild = debugBuild,
                    onOpenScan = { navigate(Screen.Scan) },
                    onRequestPermission = onRequestPermission,
                )
                Screen.Scan -> ScanScreen(repository = repository, debugBuild = debugBuild)
                Screen.Detail -> DetailScreen(
                    repository = repository,
                    debugBuild = debugBuild,
                    onDisconnected = { navigate(Screen.Home) },
                )
            }
        }
    }
}

@Composable
private fun HomeTopBar(repository: DeviceRepository, onSettings: () -> Unit) {
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .height(68.dp)
            .padding(start = 20.dp, end = 12.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Box(
            modifier = Modifier
                .size(40.dp)
                .clip(RoundedCornerShape(12.dp))
                .background(if (repository.connected) AppColors.AccentSoft else AppColors.Accent),
            contentAlignment = Alignment.Center,
        ) {
            Icon(
                imageVector = AppIcons.Speaker,
                contentDescription = null,
                tint = if (repository.connected) AppColors.Accent else AppColors.OnAccent,
                modifier = Modifier.size(22.dp),
            )
        }
        Spacer(Modifier.width(12.dp))
        Column(modifier = Modifier.weight(1f)) {
            Text(
                text = if (repository.connected) repository.deviceName else stringResource(R.string.app_name),
                style = MaterialTheme.typography.titleLarge,
                color = AppColors.TextPrimary,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis,
            )
            Spacer(Modifier.height(2.dp))
            if (repository.connected) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    StatusDot(AppColors.Success)
                    Spacer(Modifier.width(6.dp))
                    Text(
                        text = stringResource(R.string.status_connected),
                        style = MaterialTheme.typography.bodySmall,
                        color = AppColors.Success,
                    )
                }
            } else if (repository.busy) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    CircularProgressIndicator(
                        modifier = Modifier.size(12.dp),
                        color = AppColors.Accent,
                        strokeWidth = 1.5.dp,
                    )
                    Spacer(Modifier.width(6.dp))
                    Text(
                        text = stringResource(R.string.status_connecting),
                        style = MaterialTheme.typography.bodySmall,
                        color = AppColors.Accent,
                    )
                }
            } else {
                Text(
                    text = stringResource(R.string.app_tagline),
                    style = MaterialTheme.typography.bodySmall,
                    color = AppColors.TextSecondary,
                )
            }
        }
        IconButton(onClick = onSettings) {
            Icon(
                imageVector = Icons.Default.Settings,
                contentDescription = stringResource(R.string.action_settings),
                tint = AppColors.TextSecondary,
            )
        }
    }
}

@Composable
private fun BackTopBar(title: String, onBack: () -> Unit) {
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .height(68.dp)
            .padding(start = 12.dp, end = 20.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        IconButton(onClick = onBack) {
            Icon(
                imageVector = Icons.Default.ArrowBack,
                contentDescription = stringResource(R.string.action_back),
                tint = AppColors.TextPrimary,
            )
        }
        Spacer(Modifier.width(4.dp))
        Text(
            text = title,
            style = MaterialTheme.typography.titleLarge,
            color = AppColors.TextPrimary,
            maxLines = 1,
            overflow = TextOverflow.Ellipsis,
        )
    }
}

@Composable
private fun HomeScreen(
    repository: DeviceRepository,
    debugBuild: Boolean,
    onOpenScan: () -> Unit,
    onRequestPermission: () -> Unit,
) {
    Column(
        modifier = Modifier
            .fillMaxSize()
            .verticalScroll(rememberScrollState())
            .padding(horizontal = 20.dp)
            .padding(top = 4.dp, bottom = 32.dp),
    ) {
        if (!repository.permissionGranted()) {
            PermissionBanner(onRequestPermission = onRequestPermission)
        }
        if (repository.connected) {
            ConnectedHome(repository = repository)
        } else {
            DisconnectedHome(
                repository = repository,
                debugBuild = debugBuild,
                onOpenScan = onOpenScan,
            )
        }
    }
}

@Composable
private fun PermissionBanner(onRequestPermission: () -> Unit) {
    AppCard(modifier = Modifier.fillMaxWidth().padding(bottom = 16.dp)) {
        Row(
            modifier = Modifier.padding(start = 16.dp, top = 10.dp, bottom = 10.dp, end = 8.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Icon(
                imageVector = Icons.Default.Lock,
                contentDescription = null,
                tint = AppColors.Accent,
                modifier = Modifier.size(20.dp),
            )
            Spacer(Modifier.width(10.dp))
            Text(
                text = stringResource(R.string.permission_banner_text),
                style = MaterialTheme.typography.bodySmall,
                color = AppColors.TextSecondary,
                modifier = Modifier.weight(1f),
            )
            TextButton(onClick = onRequestPermission) {
                Text(
                    text = stringResource(R.string.action_allow),
                    style = MaterialTheme.typography.labelLarge,
                    color = AppColors.Accent,
                )
            }
        }
    }
}

@Composable
private fun DisconnectedHome(
    repository: DeviceRepository,
    debugBuild: Boolean,
    onOpenScan: () -> Unit,
) {
    Column(
        modifier = Modifier.fillMaxWidth(),
        horizontalAlignment = Alignment.CenterHorizontally,
    ) {
        Spacer(Modifier.height(20.dp))
        Box(
            modifier = Modifier
                .size(112.dp)
                .clip(CircleShape)
                .background(AppColors.AccentSoft)
                .padding(18.dp),
            contentAlignment = Alignment.Center,
        ) {
            Box(
                modifier = Modifier
                    .fillMaxSize()
                    .clip(CircleShape)
                    .background(AppColors.Accent),
                contentAlignment = Alignment.Center,
            ) {
                Icon(
                    imageVector = AppIcons.Speaker,
                    contentDescription = null,
                    tint = AppColors.OnAccent,
                    modifier = Modifier.size(36.dp),
                )
            }
        }
        Spacer(Modifier.height(22.dp))
        Text(
            text = stringResource(R.string.home_disconnected_title),
            style = MaterialTheme.typography.headlineMedium,
            color = AppColors.TextPrimary,
            textAlign = TextAlign.Center,
        )
        Spacer(Modifier.height(8.dp))
        Text(
            text = stringResource(R.string.home_disconnected_subtitle),
            style = MaterialTheme.typography.bodyMedium,
            color = AppColors.TextSecondary,
            textAlign = TextAlign.Center,
            modifier = Modifier.padding(horizontal = 12.dp),
        )
        Spacer(Modifier.height(26.dp))
        Button(
            onClick = onOpenScan,
            enabled = !repository.busy,
            modifier = Modifier.fillMaxWidth().height(58.dp),
            shape = RoundedCornerShape(18.dp),
            colors = ButtonDefaults.buttonColors(
                containerColor = AppColors.Accent,
                contentColor = AppColors.OnAccent,
                disabledContainerColor = AppColors.Elevated,
                disabledContentColor = AppColors.TextSecondary,
            ),
        ) {
            if (repository.busy) {
                CircularProgressIndicator(
                    modifier = Modifier.size(20.dp),
                    color = AppColors.TextSecondary,
                    strokeWidth = 2.dp,
                )
                Spacer(Modifier.width(10.dp))
                Text(
                    text = stringResource(R.string.status_connecting),
                    style = MaterialTheme.typography.labelLarge,
                )
            } else {
                Icon(
                    imageVector = AppIcons.Bluetooth,
                    contentDescription = null,
                    tint = AppColors.OnAccent,
                    modifier = Modifier.size(20.dp),
                )
                Spacer(Modifier.width(10.dp))
                Text(
                    text = stringResource(R.string.action_connect_device),
                    style = MaterialTheme.typography.labelLarge.copy(fontWeight = FontWeight.Bold),
                )
            }
        }
        Spacer(Modifier.height(30.dp))
        Row(
            modifier = Modifier.fillMaxWidth(),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            SectionHeader(
                text = stringResource(R.string.section_paired_devices),
                modifier = Modifier.weight(1f),
            )
            Text(
                text = repository.devices.size.toString(),
                style = MaterialTheme.typography.labelMedium,
                color = AppColors.TextTertiary,
            )
        }
        Spacer(Modifier.height(10.dp))
        if (repository.devices.isEmpty()) {
            EmptyDevicesCard()
        } else {
            Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                repository.devices.forEach { device ->
                    DeviceRow(
                        device = device,
                        connecting = repository.connectingAddress == device.address,
                        enabled = !repository.busy,
                        onClick = { repository.connect(device.address) },
                    )
                }
            }
        }
        if (debugBuild) {
            Spacer(Modifier.height(22.dp))
            DemoToggleCard(
                checked = repository.demoMode,
                onToggle = { repository.toggleDemoMode() },
            )
        }
    }
}

@Composable
private fun EmptyDevicesCard() {
    AppCard(modifier = Modifier.fillMaxWidth()) {
        Column(
            modifier = Modifier.fillMaxWidth().padding(22.dp),
            horizontalAlignment = Alignment.CenterHorizontally,
        ) {
            Box(
                modifier = Modifier
                    .size(46.dp)
                    .clip(CircleShape)
                    .background(AppColors.Elevated),
                contentAlignment = Alignment.Center,
            ) {
                Icon(
                    imageVector = AppIcons.Bluetooth,
                    contentDescription = null,
                    tint = AppColors.TextTertiary,
                    modifier = Modifier.size(22.dp),
                )
            }
            Spacer(Modifier.height(12.dp))
            Text(
                text = stringResource(R.string.paired_empty),
                style = MaterialTheme.typography.titleMedium,
                color = AppColors.TextPrimary,
            )
            Spacer(Modifier.height(4.dp))
            Text(
                text = stringResource(R.string.paired_empty_hint),
                style = MaterialTheme.typography.bodySmall,
                color = AppColors.TextSecondary,
                textAlign = TextAlign.Center,
            )
        }
    }
}

@Composable
private fun ConnectedHome(repository: DeviceRepository) {
    var sliderVolume by remember { mutableFloatStateOf(repository.volumeLevel.toFloat()) }
    var dragging by remember { mutableStateOf(false) }
    LaunchedEffect(repository.volumeLevel) {
        if (!dragging) {
            sliderVolume = repository.volumeLevel.toFloat()
        }
    }
    val maxLevel = repository.volumeMax.toFloat()
    val fraction = ((sliderVolume - 1f) / (maxLevel - 1f)).coerceIn(0f, 1f)
    val percent = (fraction * 100f).roundToInt().coerceIn(0, 100)

    AppCard(modifier = Modifier.fillMaxWidth()) {
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 20.dp, vertical = 16.dp),
            horizontalAlignment = Alignment.CenterHorizontally,
        ) {
            Box(modifier = Modifier.size(176.dp), contentAlignment = Alignment.Center) {
                VolumeRing(progress = fraction, modifier = Modifier.fillMaxSize())
                Column(horizontalAlignment = Alignment.CenterHorizontally) {
                    Row(verticalAlignment = Alignment.Bottom) {
                        Text(
                            text = percent.toString(),
                            style = MaterialTheme.typography.displayLarge,
                            color = AppColors.TextPrimary,
                        )
                        Text(
                            text = stringResource(R.string.percent_sign),
                            style = MaterialTheme.typography.headlineMedium,
                            color = AppColors.TextSecondary,
                            modifier = Modifier.padding(start = 2.dp, bottom = 10.dp),
                        )
                    }
                    Spacer(Modifier.height(2.dp))
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        if (repository.savingVolume) {
                            CircularProgressIndicator(
                                modifier = Modifier.size(12.dp),
                                color = AppColors.Accent,
                                strokeWidth = 1.5.dp,
                            )
                            Spacer(Modifier.width(6.dp))
                        }
                        Text(
                            text = stringResource(R.string.volume_title).uppercase(),
                            style = MaterialTheme.typography.labelMedium,
                            color = AppColors.TextTertiary,
                        )
                    }
                }
            }
            Spacer(Modifier.height(8.dp))
            ThickSlider(
                value = sliderVolume,
                valueRange = 1f..maxLevel,
                onValueChange = { value ->
                    dragging = true
                    sliderVolume = value
                },
                onValueChangeFinished = {
                    dragging = false
                    repository.setVolume(sliderVolume.roundToInt())
                },
                contentDescription = stringResource(R.string.volume_ring_desc),
                modifier = Modifier.fillMaxWidth(),
                enabled = !repository.busy,
            )
        }
    }

    Spacer(Modifier.height(14.dp))
    AppCard(modifier = Modifier.fillMaxWidth()) {
        Column(modifier = Modifier.padding(14.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Column(modifier = Modifier.weight(1f)) {
                    Text(
                        text = stringResource(R.string.eq_title),
                        style = MaterialTheme.typography.titleMedium,
                        color = AppColors.TextPrimary,
                    )
                    Spacer(Modifier.height(2.dp))
                    Text(
                        text = stringResource(R.string.eq_subtitle),
                        style = MaterialTheme.typography.bodySmall,
                        color = AppColors.TextSecondary,
                    )
                }
                if (repository.pendingEq != null) {
                    CircularProgressIndicator(
                        modifier = Modifier.size(16.dp),
                        color = AppColors.Accent,
                        strokeWidth = 2.dp,
                    )
                }
            }
            Spacer(Modifier.height(12.dp))
            Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                EQ_STYLES.chunked(4).forEach { rowStyles ->
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        rowStyles.forEach { style ->
                            EqPill(
                                label = stringResource(eqLabelRes(style)),
                                selected = repository.eqStyle == style && repository.pendingEq == null,
                                pending = repository.pendingEq == style,
                                enabled = repository.pendingEq == null,
                                onClick = { repository.setEq(style) },
                            )
                        }
                    }
                }
            }
            Spacer(Modifier.height(14.dp))
            EqPreview(
                style = repository.eqStyle,
                modifier = Modifier.fillMaxWidth(),
            )
        }
    }

    Spacer(Modifier.height(18.dp))
    SectionHeader(text = stringResource(R.string.section_enhancements))
    Spacer(Modifier.height(8.dp))
    SubwooferCard(connected = repository.subwooferLinked)
    Spacer(Modifier.height(8.dp))
    SafetyCard(
        enabled = repository.safetyMode,
        saving = repository.savingSafety,
        onChange = { repository.setSafety(it) },
    )
}

@Composable
private fun SubwooferCard(connected: Boolean) {
    AppCard(modifier = Modifier.fillMaxWidth()) {
        Row(
            modifier = Modifier.padding(horizontal = 16.dp, vertical = 12.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            IconBadge(icon = AppIcons.Subwoofer)
            Spacer(Modifier.width(12.dp))
            Column(modifier = Modifier.weight(1f)) {
                Text(
                    text = stringResource(R.string.subwoofer_title),
                    style = MaterialTheme.typography.titleMedium,
                    color = AppColors.TextPrimary,
                )
                Spacer(Modifier.height(2.dp))
                Row(verticalAlignment = Alignment.CenterVertically) {
                    StatusDot(if (connected) AppColors.Success else AppColors.TextTertiary)
                    Spacer(Modifier.width(6.dp))
                    Text(
                        text = stringResource(
                            if (connected) R.string.subwoofer_connected else R.string.subwoofer_disconnected
                        ),
                        style = MaterialTheme.typography.bodySmall,
                        color = AppColors.TextSecondary,
                    )
                }
            }
            Spacer(Modifier.width(10.dp))
            IosReadOnlySwitch(checked = connected)
        }
    }
}

@Composable
private fun SafetyCard(enabled: Boolean, saving: Boolean, onChange: (Boolean) -> Unit) {
    AppCard(modifier = Modifier.fillMaxWidth()) {
        Row(
            modifier = Modifier.padding(horizontal = 16.dp, vertical = 12.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            IconBadge(icon = AppIcons.Speaker)
            Spacer(Modifier.width(12.dp))
            Column(modifier = Modifier.weight(1f)) {
                Text(
                    text = stringResource(R.string.safety_title),
                    style = MaterialTheme.typography.titleMedium,
                    color = AppColors.TextPrimary,
                )
                Spacer(Modifier.height(2.dp))
                Text(
                    text = stringResource(R.string.safety_desc),
                    style = MaterialTheme.typography.bodySmall,
                    color = AppColors.TextSecondary,
                )
            }
            Spacer(Modifier.width(8.dp))
            if (saving) {
                CircularProgressIndicator(
                    modifier = Modifier.size(16.dp),
                    color = AppColors.Accent,
                    strokeWidth = 2.dp,
                )
                Spacer(Modifier.width(8.dp))
            }
            Switch(
                checked = enabled,
                onCheckedChange = onChange,
                enabled = !saving,
                colors = appSwitchColors(),
            )
        }
    }
}

@Composable
private fun ScanScreen(repository: DeviceRepository, debugBuild: Boolean) {
    Column(
        modifier = Modifier
            .fillMaxSize()
            .verticalScroll(rememberScrollState())
            .padding(horizontal = 20.dp)
            .padding(top = 4.dp, bottom = 32.dp),
    ) {
        Text(
            text = stringResource(R.string.scan_subtitle),
            style = MaterialTheme.typography.bodyMedium,
            color = AppColors.TextSecondary,
        )
        Spacer(Modifier.height(16.dp))

        if (repository.scanning) {
            AppCard(modifier = Modifier.fillMaxWidth()) {
                Column(
                    modifier = Modifier
                        .fillMaxWidth()
                        .padding(horizontal = 16.dp, vertical = 22.dp),
                    horizontalAlignment = Alignment.CenterHorizontally,
                ) {
                    RadarPulse()
                    Spacer(Modifier.height(14.dp))
                    Text(
                        text = stringResource(R.string.scanning_title),
                        style = MaterialTheme.typography.titleMedium,
                        color = AppColors.TextPrimary,
                    )
                    Spacer(Modifier.height(4.dp))
                    Text(
                        text = stringResource(R.string.scanning_hint),
                        style = MaterialTheme.typography.bodySmall,
                        color = AppColors.TextSecondary,
                        textAlign = TextAlign.Center,
                    )
                }
            }
            Spacer(Modifier.height(14.dp))
            OutlinedButton(
                onClick = { repository.stopDiscovery() },
                modifier = Modifier.fillMaxWidth().height(54.dp),
                shape = RoundedCornerShape(16.dp),
                border = BorderStroke(1.dp, AppColors.Outline),
                colors = ButtonDefaults.outlinedButtonColors(contentColor = AppColors.Accent),
            ) {
                CircularProgressIndicator(
                    modifier = Modifier.size(16.dp),
                    color = AppColors.Accent,
                    strokeWidth = 2.dp,
                )
                Spacer(Modifier.width(10.dp))
                Text(
                    text = stringResource(R.string.scan_stop),
                    style = MaterialTheme.typography.labelLarge,
                )
            }
        } else {
            Button(
                onClick = { repository.startDiscovery() },
                modifier = Modifier.fillMaxWidth().height(56.dp),
                shape = RoundedCornerShape(16.dp),
                colors = ButtonDefaults.buttonColors(
                    containerColor = AppColors.Accent,
                    contentColor = AppColors.OnAccent,
                ),
            ) {
                Icon(
                    imageVector = Icons.Default.Search,
                    contentDescription = null,
                    tint = AppColors.OnAccent,
                    modifier = Modifier.size(20.dp),
                )
                Spacer(Modifier.width(10.dp))
                Text(
                    text = stringResource(R.string.scan_button),
                    style = MaterialTheme.typography.labelLarge,
                )
            }
        }

        if (repository.scanning || repository.scanResults.isNotEmpty()) {
            Spacer(Modifier.height(24.dp))
            SectionHeader(text = stringResource(R.string.scan_found_devices))
            Spacer(Modifier.height(10.dp))
            if (repository.scanResults.isEmpty()) {
                Text(
                    text = stringResource(R.string.scan_none_found),
                    style = MaterialTheme.typography.bodySmall,
                    color = AppColors.TextTertiary,
                    modifier = Modifier.padding(vertical = 6.dp),
                )
            } else {
                Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                    repository.scanResults.forEach { device ->
                        DeviceRow(
                            device = device,
                            connecting = repository.connectingAddress == device.address,
                            enabled = !repository.busy,
                            onClick = { repository.connect(device.address) },
                        )
                    }
                }
            }
        }

        Spacer(Modifier.height(24.dp))
        SectionHeader(text = stringResource(R.string.section_paired_devices))
        Spacer(Modifier.height(10.dp))
        if (repository.devices.isEmpty()) {
            Text(
                text = stringResource(R.string.paired_empty),
                style = MaterialTheme.typography.bodySmall,
                color = AppColors.TextTertiary,
                modifier = Modifier.padding(vertical = 6.dp),
            )
        } else {
            Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                repository.devices.forEach { device ->
                    DeviceRow(
                        device = device,
                        connecting = repository.connectingAddress == device.address,
                        enabled = !repository.busy,
                        onClick = { repository.connect(device.address) },
                    )
                }
            }
        }
        if (debugBuild) {
            Spacer(Modifier.height(22.dp))
            DemoToggleCard(
                checked = repository.demoMode,
                onToggle = { repository.toggleDemoMode() },
            )
        }
    }
}

@Composable
private fun DetailScreen(
    repository: DeviceRepository,
    debugBuild: Boolean,
    onDisconnected: () -> Unit,
) {
    Column(
        modifier = Modifier
            .fillMaxSize()
            .verticalScroll(rememberScrollState())
            .padding(horizontal = 20.dp)
            .padding(top = 4.dp, bottom = 32.dp),
    ) {
        if (!repository.connected) {
            AppCard(modifier = Modifier.fillMaxWidth()) {
                Column(
                    modifier = Modifier.fillMaxWidth().padding(24.dp),
                    horizontalAlignment = Alignment.CenterHorizontally,
                ) {
                    Box(
                        modifier = Modifier
                            .size(56.dp)
                            .clip(CircleShape)
                            .background(AppColors.Elevated),
                        contentAlignment = Alignment.Center,
                    ) {
                        Icon(
                            imageVector = AppIcons.Bluetooth,
                            contentDescription = null,
                            tint = AppColors.TextTertiary,
                            modifier = Modifier.size(26.dp),
                        )
                    }
                    Spacer(Modifier.height(14.dp))
                    Text(
                        text = stringResource(R.string.status_disconnected),
                        style = MaterialTheme.typography.titleMedium,
                        color = AppColors.TextPrimary,
                    )
                    Spacer(Modifier.height(6.dp))
                    Text(
                        text = stringResource(R.string.detail_disconnected_hint),
                        style = MaterialTheme.typography.bodySmall,
                        color = AppColors.TextSecondary,
                        textAlign = TextAlign.Center,
                    )
                }
            }
            if (debugBuild) {
                Spacer(Modifier.height(16.dp))
                DemoToggleCard(
                    checked = repository.demoMode,
                    onToggle = { repository.toggleDemoMode() },
                )
            }
            return@Column
        }

        AppCard(modifier = Modifier.fillMaxWidth()) {
            Column(modifier = Modifier.padding(18.dp)) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Box(
                        modifier = Modifier
                            .size(52.dp)
                            .clip(RoundedCornerShape(16.dp))
                            .background(AppColors.AccentSoft),
                        contentAlignment = Alignment.Center,
                    ) {
                        Icon(
                            imageVector = AppIcons.Speaker,
                            contentDescription = null,
                            tint = AppColors.Accent,
                            modifier = Modifier.size(26.dp),
                        )
                    }
                    Spacer(Modifier.width(14.dp))
                    Column(modifier = Modifier.weight(1f)) {
                        Text(
                            text = repository.deviceName,
                            style = MaterialTheme.typography.titleLarge,
                            color = AppColors.TextPrimary,
                            maxLines = 1,
                            overflow = TextOverflow.Ellipsis,
                        )
                        Spacer(Modifier.height(4.dp))
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            StatusDot(AppColors.Success)
                            Spacer(Modifier.width(6.dp))
                            Text(
                                text = stringResource(R.string.status_connected),
                                style = MaterialTheme.typography.bodySmall,
                                color = AppColors.Success,
                            )
                        }
                    }
                }
                Spacer(Modifier.height(16.dp))
                Box(
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(1.dp)
                        .background(AppColors.Outline.copy(alpha = 0.65f)),
                )
                Spacer(Modifier.height(14.dp))
                InfoRow(
                    label = stringResource(R.string.label_connection),
                    value = stringResource(R.string.connection_bluetooth),
                )
                Spacer(Modifier.height(10.dp))
                InfoRow(
                    label = stringResource(R.string.label_profile),
                    value = repository.profileDisplayName.ifEmpty {
                        stringResource(R.string.profile_fallback_name)
                    },
                )
            }
        }

        Spacer(Modifier.height(20.dp))
        SectionHeader(text = stringResource(R.string.section_input_source))
        Spacer(Modifier.height(10.dp))
        AppCard(modifier = Modifier.fillMaxWidth()) {
            Row(
                modifier = Modifier.padding(16.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                IconBadge(icon = AppIcons.Source)
                Spacer(Modifier.width(12.dp))
                Column(modifier = Modifier.weight(1f)) {
                    Text(
                        text = stringResource(R.string.section_input_source),
                        style = MaterialTheme.typography.bodySmall,
                        color = AppColors.TextSecondary,
                    )
                    Spacer(Modifier.height(2.dp))
                    Text(
                        text = stringResource(sourceLabelRes(repository.source)),
                        style = MaterialTheme.typography.titleMedium,
                        color = AppColors.TextPrimary,
                    )
                }
            }
        }

        Spacer(Modifier.height(20.dp))
        Row(verticalAlignment = Alignment.CenterVertically) {
            SectionHeader(
                text = stringResource(R.string.section_diagnostics),
                modifier = Modifier.weight(1f),
            )
            IconButton(
                onClick = { repository.refreshInfo() },
                enabled = repository.connected && !repository.refreshingDiagnostics,
            ) {
                if (repository.refreshingDiagnostics) {
                    CircularProgressIndicator(
                        modifier = Modifier.size(18.dp),
                        color = AppColors.Accent,
                        strokeWidth = 2.dp,
                    )
                } else {
                    Icon(
                        imageVector = Icons.Default.Refresh,
                        contentDescription = stringResource(R.string.action_refresh_diagnostics),
                        tint = AppColors.TextSecondary,
                    )
                }
            }
        }
        Spacer(Modifier.height(6.dp))
        val info = repository.diagnosticInfo
        val hasDiagnostics = info.firmwareVersion != null ||
            info.apiVersion != null ||
            info.moduleId != null ||
            info.rssi != null ||
            info.battery != null
        AppCard(modifier = Modifier.fillMaxWidth()) {
            if (!hasDiagnostics) {
                Text(
                    text = stringResource(R.string.diagnostics_empty),
                    style = MaterialTheme.typography.bodySmall,
                    color = AppColors.TextTertiary,
                    modifier = Modifier.padding(18.dp),
                )
            } else {
                Column(
                    modifier = Modifier.padding(18.dp),
                    verticalArrangement = Arrangement.spacedBy(12.dp),
                ) {
                    info.firmwareVersion?.let {
                        DiagnosticRow(labelRes = R.string.diagnostics_firmware, value = it)
                    }
                    info.apiVersion?.let {
                        DiagnosticRow(labelRes = R.string.diagnostics_api, value = it)
                    }
                    info.moduleId?.let {
                        DiagnosticRow(labelRes = R.string.diagnostics_module, value = it)
                    }
                    info.rssi?.let {
                        DiagnosticRow(
                            labelRes = R.string.diagnostics_rssi,
                            value = stringResource(R.string.value_dbm, it),
                        )
                    }
                    info.battery?.let {
                        DiagnosticRow(
                            labelRes = R.string.diagnostics_battery,
                            value = stringResource(R.string.value_percent, it),
                        )
                    }
                }
            }
        }

        Spacer(Modifier.height(24.dp))
        OutlinedButton(
            onClick = {
                repository.disconnect()
                onDisconnected()
            },
            modifier = Modifier.fillMaxWidth().height(54.dp),
            shape = RoundedCornerShape(16.dp),
            border = BorderStroke(1.dp, AppColors.Error.copy(alpha = 0.45f)),
            colors = ButtonDefaults.outlinedButtonColors(contentColor = AppColors.Error),
        ) {
            Icon(
                imageVector = AppIcons.Power,
                contentDescription = null,
                tint = AppColors.Error,
                modifier = Modifier.size(18.dp),
            )
            Spacer(Modifier.width(8.dp))
            Text(
                text = stringResource(R.string.action_disconnect),
                style = MaterialTheme.typography.labelLarge,
            )
        }

        if (debugBuild) {
            Spacer(Modifier.height(20.dp))
            DemoToggleCard(
                checked = repository.demoMode,
                onToggle = {
                    repository.toggleDemoMode()
                    if (!repository.demoMode) {
                        onDisconnected()
                    }
                },
            )
        }
    }
}


private fun sourceLabelRes(source: String?): Int = when (source) {
    "bluetooth" -> R.string.source_bluetooth
    "aux" -> R.string.source_aux
    "optical" -> R.string.source_optical
    "coaxial" -> R.string.source_coaxial
    "tv" -> R.string.source_tv
    else -> R.string.source_unknown
}
