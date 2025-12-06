package com.github.heroslender.lgtvcontroller.watch

import java.util.UUID

object BleConstants {
    // Service UUID from watch: 00000000-0000-0070-7061-5f696c666973
    val SERVICE_UUID: UUID = UUID.fromString("00000000-0000-0070-7061-5f696c666973")

    // Characteristic UUID from watch: 00000000-0000-0170-7061-5f696c666973
    val CHARACTERISTIC_UUID: UUID = UUID.fromString("00000000-0000-0170-7061-5f696c666973")

    // CCCD UUID for notifications
    val CCCD_UUID: UUID = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")
}