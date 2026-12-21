/* OpenSoundCtl - open source Bluetooth audio peripheral control.
 * Copyright (C) 2026 OpenSoundCtl contributors
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
package org.opensoundctl.app

import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.graphics.vector.PathParser
import androidx.compose.ui.unit.dp

private fun vectorIcon(name: String, pathData: String): ImageVector =
    ImageVector.Builder(
        name = name,
        defaultWidth = 24.dp,
        defaultHeight = 24.dp,
        viewportWidth = 24f,
        viewportHeight = 24f,
    ).addPath(
        pathData = PathParser().parsePathString(pathData).toNodes(),
        fill = SolidColor(Color.Black),
    ).build()

object AppIcons {
    val Bluetooth: ImageVector = vectorIcon(
        "Bluetooth",
        "M17.71,7.71L12,2h-1v7.59L6.41,5 5,6.41 10.59,12 5,17.59 6.41,19 " +
            "11,14.41V22h1l5.71,-5.71 -4.3,-4.29 4.3,-4.29zM13,5.83l1.88,1.88L13,9.59V5.83z" +
            "M14.88,16.29L13,18.17v-3.76l1.88,1.88z",
    )
    val Speaker: ImageVector = vectorIcon(
        "Speaker",
        "M17 2H7c-1.1 0-2 .9-2 2v16c0 1.1.9 2 2 2h10c1.1 0 2-.9 2-2V4c0-1.1-.9-2-2-2z" +
            "m0 18H7V4h10v16zm-5-1c2.21 0 4-1.79 4-4s-1.79-4-4-4-4 1.79-4 4 1.79 4 4 4z" +
            "m0-6c1.1 0 2 .9 2 2s-.9 2-2 2-2-.9-2-2 .9-2 2-2zm0-6c1.1 0 2-.9 2-2s-.9-2-2-2-2 .9-2 2 .9 2 2 2z",
    )
    val Equalizer: ImageVector = vectorIcon(
        "Equalizer",
        "M10,20h4V4h-4v16zM4,20h4v-8H4v8zM16,9v11h4V9h-4z",
    )
    val Subwoofer: ImageVector = vectorIcon(
        "Subwoofer",
        "M12 2C6.48 2 2 6.48 2 12s4.48 10 10 10 10-4.48 10-10S17.52 2 12 2z" +
            "m0 18c-4.41 0-8-3.59-8-8s3.59-8 8-8 8 3.59 8 8-3.59 8-8 8z" +
            "m0-13c-2.76 0-5 2.24-5 5s2.24 5 5 5 5-2.24 5-5-2.24-5-5-5z" +
            "m0 8c-1.66 0-3-1.34-3-3s1.34-3 3-3 3 1.34 3 3-1.34 3-3 3z",
    )
    val Source: ImageVector = vectorIcon(
        "Source",
        "M21 3H3c-1.1 0-2 .9-2 2v12c0 1.1.9 2 2 2h5v2h8v-2h5c1.1 0 2-.9 2-2V5c0-1.1-.9-2-2-2z" +
            "m0 14H3V5h18v12z",
    )
    val Power: ImageVector = vectorIcon(
        "Power",
        "M13,3h-2v10h2V3zm4.83,2.17l-1.42,1.42C17.99,7.86 19,9.81 19,12c0,3.87-3.13,7-7,7" +
            "s-7-3.13-7-7c0-2.19,1.01-4.14,2.58-5.42L6.17,5.17C4.23,6.82 3,9.26 3,12c0,4.97,4.03,9,9,9" +
            "s9-4.03,9-9c0-2.74-1.23-5.18-3.17-6.83z",
    )
}
