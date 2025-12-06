package com.github.heroslender.lgtvcontroller.watch

import java.util.UUID

object BleConstants {
    // Service UUID: 00002800-0000-0000-0000-000000000000
    val SERVICE_UUID: UUID = UUID.fromString("00002800-0000-0000-0000-000000000000")

    // Characteristic UUID: 7369666c-695f-6170-7001-000000000000
    val CHARACTERISTIC_UUID: UUID = UUID.fromString("7369666c-695f-6170-7001-000000000000")

    // CCCD UUID for notifications
    val CCCD_UUID: UUID = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")
}