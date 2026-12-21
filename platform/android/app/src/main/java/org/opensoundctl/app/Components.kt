/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
package org.opensoundctl.app

import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.awaitEachGesture
import androidx.compose.foundation.gestures.awaitFirstDown
import androidx.compose.foundation.gestures.drag
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.KeyboardArrowRight
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.semantics.stateDescription
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import kotlin.math.roundToInt

@Composable
fun AppCard(
    modifier: Modifier = Modifier,
    onClick: (() -> Unit)? = null,
    content: @Composable () -> Unit,
) {
    val shape = RoundedCornerShape(16.dp)
    val clickModifier = if (onClick != null) {
        Modifier.clip(shape).clickable(onClick = onClick)
    } else {
        Modifier
    }
    Surface(
        modifier = modifier.then(clickModifier),
        shape = shape,
        color = AppColors.Card,
        contentColor = AppColors.TextPrimary,
        border = BorderStroke(1.dp, AppColors.Outline.copy(alpha = 0.55f)),
        content = content,
    )
}

@Composable
fun IconBadge(
    icon: ImageVector,
    modifier: Modifier = Modifier,
    tint: Color = AppColors.Accent,
    background: Color = AppColors.AccentSoft,
    size: Dp = 44.dp,
    iconSize: Dp = 22.dp,
) {
    Box(
        modifier = modifier
            .size(size)
            .clip(RoundedCornerShape(size * 0.32f))
            .background(background),
        contentAlignment = Alignment.Center,
    ) {
        Icon(
            imageVector = icon,
            contentDescription = null,
            tint = tint,
            modifier = Modifier.size(iconSize),
        )
    }
}

@Composable
fun SectionHeader(text: String, modifier: Modifier = Modifier) {
    Text(
        text = text.uppercase(),
        style = MaterialTheme.typography.labelMedium,
        color = AppColors.TextTertiary,
        modifier = modifier,
    )
}

@Composable
fun StatusDot(color: Color, modifier: Modifier = Modifier) {
    Box(
        modifier = modifier
            .size(8.dp)
            .clip(CircleShape)
            .background(color),
    )
}

@Composable
fun VolumeRing(progress: Float, modifier: Modifier = Modifier) {
    val animated by animateFloatAsState(
        targetValue = progress.coerceIn(0f, 1f),
        animationSpec = tween(durationMillis = 360),
        label = "volumeRing",
    )
    Canvas(modifier = modifier) {
        val strokeWidth = 16.dp.toPx()
        val inset = strokeWidth / 2f + 6.dp.toPx()
        val arcSize = Size(size.width - inset * 2f, size.height - inset * 2f)
        val topLeft = Offset(inset, inset)
        drawArc(
            color = AppColors.Track,
            startAngle = 135f,
            sweepAngle = 270f,
            useCenter = false,
            topLeft = topLeft,
            size = arcSize,
            style = Stroke(width = strokeWidth, cap = StrokeCap.Round),
        )
        if (animated > 0.002f) {
            drawArc(
                color = AppColors.Accent.copy(alpha = 0.18f),
                startAngle = 135f,
                sweepAngle = 270f * animated,
                useCenter = false,
                topLeft = topLeft,
                size = arcSize,
                style = Stroke(width = strokeWidth + 12.dp.toPx(), cap = StrokeCap.Round),
            )
            drawArc(
                color = AppColors.Accent,
                startAngle = 135f,
                sweepAngle = 270f * animated,
                useCenter = false,
                topLeft = topLeft,
                size = arcSize,
                style = Stroke(width = strokeWidth, cap = StrokeCap.Round),
            )
        }
    }
}

@Composable
fun ThickSlider(
    value: Float,
    valueRange: ClosedFloatingPointRange<Float>,
    onValueChange: (Float) -> Unit,
    onValueChangeFinished: () -> Unit,
    contentDescription: String,
    modifier: Modifier = Modifier,
    enabled: Boolean = true,
) {
    val fraction = ((value - valueRange.start) / (valueRange.endInclusive - valueRange.start))
        .coerceIn(0f, 1f)
    val percentText = stringResource(R.string.percent_format, (fraction * 100f).roundToInt())
    val onValueChangeState by rememberUpdatedState(onValueChange)
    val onFinishedState by rememberUpdatedState(onValueChangeFinished)
    val rangeState by rememberUpdatedState(valueRange)
    val accent = if (enabled) AppColors.Accent else AppColors.TextTertiary

    Box(
        modifier = modifier
            .height(40.dp)
            .semantics {
                this.contentDescription = contentDescription
                stateDescription = percentText
            }
            .pointerInput(enabled) {
                if (!enabled) return@pointerInput
                fun updatePosition(x: Float) {
                    val width = size.width.toFloat()
                    if (width <= 0f) return
                    val fractionAtX = (x / width).coerceIn(0f, 1f)
                    val range = rangeState
                    onValueChangeState(range.start + fractionAtX * (range.endInclusive - range.start))
                }
                awaitEachGesture {
                    val down = awaitFirstDown(requireUnconsumed = false)
                    updatePosition(down.position.x)
                    down.consume()
                    drag(down.id) { change ->
                        updatePosition(change.position.x)
                        change.consume()
                    }
                    onFinishedState()
                }
            },
    ) {
        Canvas(modifier = Modifier.fillMaxSize()) {
            val trackHeight = 14.dp.toPx()
            val thumbRadius = 14.dp.toPx()
            val centerY = size.height / 2f
            val startX = thumbRadius
            val endX = size.width - thumbRadius
            val available = (endX - startX).coerceAtLeast(1f)
            drawRoundRect(
                color = AppColors.Track,
                topLeft = Offset(startX, centerY - trackHeight / 2f),
                size = Size(available, trackHeight),
                cornerRadius = CornerRadius(trackHeight / 2f, trackHeight / 2f),
            )
            val activeWidth = available * fraction
            if (activeWidth > 0.5f) {
                val width = activeWidth.coerceAtLeast(trackHeight).coerceAtMost(available)
                drawRoundRect(
                    color = accent,
                    topLeft = Offset(startX, centerY - trackHeight / 2f),
                    size = Size(width, trackHeight),
                    cornerRadius = CornerRadius(trackHeight / 2f, trackHeight / 2f),
                )
            }
            val thumbX = startX + available * fraction
            drawCircle(
                color = accent.copy(alpha = 0.22f),
                radius = thumbRadius + 5.dp.toPx(),
                center = Offset(thumbX, centerY),
            )
            drawCircle(
                color = AppColors.White,
                radius = thumbRadius,
                center = Offset(thumbX, centerY),
            )
            drawCircle(
                color = accent,
                radius = 4.5.dp.toPx(),
                center = Offset(thumbX, centerY),
            )
        }
    }
}

@Composable
fun EqPill(
    label: String,
    selected: Boolean,
    pending: Boolean,
    enabled: Boolean,
    onClick: () -> Unit,
) {
    val shape = RoundedCornerShape(50)
    val container = when {
        selected -> AppColors.Accent
        pending -> AppColors.AccentSoft
        else -> AppColors.Elevated
    }
    val contentColor = when {
        selected -> AppColors.OnAccent
        pending -> AppColors.Accent
        else -> AppColors.TextSecondary
    }
    val border = when {
        selected -> null
        pending -> BorderStroke(1.dp, AppColors.Accent.copy(alpha = 0.65f))
        else -> BorderStroke(1.dp, AppColors.Outline)
    }
    Surface(
        modifier = Modifier.clip(shape).clickable(enabled = enabled, onClick = onClick),
        shape = shape,
        color = container,
        contentColor = contentColor,
        border = border,
    ) {
        Row(
            modifier = Modifier.padding(horizontal = 12.dp, vertical = 9.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            if (pending) {
                CircularProgressIndicator(
                    modifier = Modifier.size(14.dp),
                    color = AppColors.Accent,
                    strokeWidth = 2.dp,
                )
                Spacer(Modifier.width(6.dp))
            }
            Text(
                text = label,
                style = MaterialTheme.typography.labelLarge,
                color = contentColor,
                maxLines = 1,
            )
        }
    }
}

@Composable
fun EqPreview(style: String, modifier: Modifier = Modifier) {
    val bands = eqBands(style)
    Surface(
        modifier = modifier,
        shape = RoundedCornerShape(12.dp),
        color = AppColors.Inset,
    ) {
        Column(modifier = Modifier.padding(horizontal = 14.dp, vertical = 12.dp)) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Text(
                    text = stringResource(R.string.eq_preview_title),
                    style = MaterialTheme.typography.labelSmall,
                    color = AppColors.TextTertiary,
                    modifier = Modifier.weight(1f),
                )
                Text(
                    text = stringResource(eqLabelRes(style)),
                    style = MaterialTheme.typography.labelSmall,
                    color = AppColors.Accent,
                )
            }
            Spacer(Modifier.height(10.dp))
            Row(
                modifier = Modifier.fillMaxWidth().height(56.dp),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.Bottom,
            ) {
                bands.forEachIndexed { index, band ->
                    val animated by animateFloatAsState(
                        targetValue = band.coerceIn(0.08f, 1f),
                        animationSpec = tween(durationMillis = 280),
                        label = "eqBand$index",
                    )
                    Box(
                        modifier = Modifier
                            .width(26.dp)
                            .fillMaxHeight()
                            .clip(RoundedCornerShape(8.dp))
                            .background(AppColors.Track.copy(alpha = 0.55f)),
                        contentAlignment = Alignment.BottomCenter,
                    ) {
                        Box(
                            modifier = Modifier
                                .fillMaxWidth()
                                .fillMaxHeight(animated)
                                .clip(RoundedCornerShape(8.dp))
                                .background(AppColors.Accent),
                        )
                    }
                }
            }
        }
    }
}

@Composable
fun IosReadOnlySwitch(checked: Boolean, modifier: Modifier = Modifier) {
    Box(
        modifier = modifier
            .size(width = 52.dp, height = 32.dp)
            .clip(RoundedCornerShape(50))
            .background(if (checked) AppColors.Accent else AppColors.Track)
            .padding(3.dp),
        contentAlignment = if (checked) Alignment.CenterEnd else Alignment.CenterStart,
    ) {
        Box(
            modifier = Modifier
                .size(26.dp)
                .clip(CircleShape)
                .background(AppColors.White),
        )
    }
}

@Composable
fun appSwitchColors() = SwitchDefaults.colors(
    checkedThumbColor = AppColors.White,
    checkedTrackColor = AppColors.Accent,
    checkedBorderColor = AppColors.Accent,
    uncheckedThumbColor = AppColors.TextSecondary,
    uncheckedTrackColor = AppColors.Track,
    uncheckedBorderColor = AppColors.Outline,
    disabledCheckedThumbColor = AppColors.White,
    disabledCheckedTrackColor = AppColors.Accent.copy(alpha = 0.55f),
    disabledUncheckedThumbColor = AppColors.TextTertiary,
    disabledUncheckedTrackColor = AppColors.Track,
    disabledUncheckedBorderColor = AppColors.Outline,
)

@Composable
fun RadarPulse(modifier: Modifier = Modifier) {
    val transition = rememberInfiniteTransition(label = "radar")
    val pulse by transition.animateFloat(
        initialValue = 0f,
        targetValue = 1f,
        animationSpec = infiniteRepeatable(
            animation = tween(durationMillis = 1800, easing = LinearEasing),
            repeatMode = RepeatMode.Restart,
        ),
        label = "radarPulse",
    )
    Box(modifier = modifier.size(148.dp), contentAlignment = Alignment.Center) {
        Canvas(modifier = Modifier.fillMaxSize()) {
            val center = Offset(size.width / 2f, size.height / 2f)
            val maxRadius = size.minDimension / 2f - 2.dp.toPx()
            drawCircle(
                color = AppColors.Outline,
                radius = maxRadius,
                center = center,
                style = Stroke(width = 1.dp.toPx()),
            )
            drawCircle(
                color = AppColors.Outline.copy(alpha = 0.6f),
                radius = maxRadius * 0.68f,
                center = center,
                style = Stroke(width = 1.dp.toPx()),
            )
            for (index in 0..1) {
                val phase = (pulse + index * 0.5f) % 1f
                drawCircle(
                    color = AppColors.Accent.copy(alpha = (1f - phase) * 0.75f),
                    radius = maxRadius * phase,
                    center = center,
                    style = Stroke(width = 2.dp.toPx()),
                )
            }
        }
        Box(
            modifier = Modifier
                .size(56.dp)
                .clip(CircleShape)
                .background(AppColors.Accent),
            contentAlignment = Alignment.Center,
        ) {
            Icon(
                imageVector = AppIcons.Bluetooth,
                contentDescription = null,
                tint = AppColors.OnAccent,
                modifier = Modifier.size(28.dp),
            )
        }
    }
}

@Composable
fun InfoRow(label: String, value: String, modifier: Modifier = Modifier) {
    Row(
        modifier = modifier.fillMaxWidth(),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Text(
            text = label,
            style = MaterialTheme.typography.bodyMedium,
            color = AppColors.TextSecondary,
            modifier = Modifier.weight(1f),
        )
        Spacer(Modifier.width(12.dp))
        Text(
            text = value,
            style = MaterialTheme.typography.bodyMedium.copy(fontWeight = FontWeight.Medium),
            color = AppColors.TextPrimary,
            textAlign = TextAlign.End,
            modifier = Modifier.weight(1.25f),
        )
    }
}

@Composable
fun DiagnosticRow(labelRes: Int, value: String) {
    InfoRow(label = stringResource(labelRes), value = value)
}

@Composable
fun DeviceRow(
    device: BluetoothDeviceInfo,
    connecting: Boolean,
    enabled: Boolean,
    onClick: () -> Unit,
    modifier: Modifier = Modifier,
) {
    AppCard(
        modifier = modifier.fillMaxWidth(),
        onClick = if (enabled) onClick else null,
    ) {
        Row(
            modifier = Modifier.padding(14.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            IconBadge(icon = AppIcons.Speaker)
            Spacer(Modifier.width(12.dp))
            Column(modifier = Modifier.weight(1f)) {
                Text(
                    text = device.name,
                    style = MaterialTheme.typography.titleMedium,
                    color = AppColors.TextPrimary,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis,
                )
                Spacer(Modifier.height(2.dp))
                Text(
                    text = stringResource(R.string.device_kind_bluetooth_audio),
                    style = MaterialTheme.typography.bodySmall,
                    color = AppColors.TextSecondary,
                )
            }
            Spacer(Modifier.width(10.dp))
            if (connecting) {
                CircularProgressIndicator(
                    modifier = Modifier.size(20.dp),
                    color = AppColors.Accent,
                    strokeWidth = 2.dp,
                )
            } else {
                Icon(
                    imageVector = Icons.Default.KeyboardArrowRight,
                    contentDescription = null,
                    tint = AppColors.TextTertiary,
                    modifier = Modifier.size(22.dp),
                )
            }
        }
    }
}

@Composable
fun DemoToggleCard(
    checked: Boolean,
    onToggle: () -> Unit,
    modifier: Modifier = Modifier,
) {
    AppCard(modifier = modifier.fillMaxWidth()) {
        Row(
            modifier = Modifier.padding(horizontal = 16.dp, vertical = 12.dp),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Column(modifier = Modifier.weight(1f)) {
                Text(
                    text = stringResource(R.string.debug_demo_title),
                    style = MaterialTheme.typography.titleMedium,
                    color = AppColors.TextSecondary,
                )
                Spacer(Modifier.height(2.dp))
                Text(
                    text = stringResource(R.string.debug_demo_desc),
                    style = MaterialTheme.typography.bodySmall,
                    color = AppColors.TextTertiary,
                )
            }
            Spacer(Modifier.width(8.dp))
            Switch(
                checked = checked,
                onCheckedChange = { onToggle() },
                colors = appSwitchColors(),
            )
        }
    }
}


fun eqLabelRes(style: String): Int = when (style) {
    "flat" -> R.string.eq_flat
    "pop" -> R.string.eq_pop
    "rock" -> R.string.eq_rock
    "jazz" -> R.string.eq_jazz
    "classical" -> R.string.eq_classical
    "bass" -> R.string.eq_bass
    else -> R.string.eq_custom
}

private fun eqBands(style: String): List<Float> = when (style) {
    "pop" -> listOf(0.55f, 0.78f, 0.68f, 0.6f, 0.52f)
    "rock" -> listOf(0.78f, 0.62f, 0.48f, 0.68f, 0.82f)
    "jazz" -> listOf(0.66f, 0.56f, 0.52f, 0.62f, 0.72f)
    "classical" -> listOf(0.6f, 0.68f, 0.56f, 0.72f, 0.78f)
    "bass" -> listOf(0.92f, 0.78f, 0.52f, 0.36f, 0.3f)
    "custom" -> listOf(0.52f, 0.64f, 0.48f, 0.7f, 0.58f)
    else -> listOf(0.5f, 0.5f, 0.5f, 0.5f, 0.5f)
}
