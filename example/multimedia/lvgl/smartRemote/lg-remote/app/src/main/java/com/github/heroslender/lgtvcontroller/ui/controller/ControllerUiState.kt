package com.github.heroslender.lgtvcontroller.ui.controller

import com.github.heroslender.lgtvcontroller.device.DeviceControllerButton
import com.github.heroslender.lgtvcontroller.device.DeviceStatus
import com.github.heroslender.lgtvcontroller.utils.BleManager

data class ControllerUiState(
    val deviceName: String? = null,
    val deviceStatus: DeviceStatus = DeviceStatus.DISCONNECTED,
    val hasCapability: (DeviceControllerButton) -> Boolean = { false },
    val executeButton: (DeviceControllerButton) -> Unit = {},
    val bleConnectionState: BleManager.ConnectionState = BleManager.ConnectionState.Disconnected,
    val connectBle: () -> Unit = {},
    val disconnectBle: () -> Unit = {},
)