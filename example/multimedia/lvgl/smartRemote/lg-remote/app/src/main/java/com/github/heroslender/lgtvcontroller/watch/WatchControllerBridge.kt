package com.github.heroslender.lgtvcontroller.watch

import android.util.Log
import com.github.heroslender.lgtvcontroller.DeviceManager
import com.github.heroslender.lgtvcontroller.device.Device
import com.github.heroslender.lgtvcontroller.device.DeviceControllerButton
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.flow.first
import kotlinx.coroutines.launch
import javax.inject.Inject
import javax.inject.Singleton

/**
 * Bridge between the watch interface and TV controller
 * Handles mapping watch commands to device control actions
 */
@Singleton
class WatchControllerBridge @Inject constructor(
    private val deviceManager: DeviceManager
) {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main)
    
    companion object {
        private const val TAG = "WatchControllerBridge"
    }
    
    /**
     * Execute a command received from the watch
     */
    fun executeCommand(command: WatchCommand) {
        Log.d(TAG, "Executing watch command: ${command.type} ${command.data ?: ""}")
        
        scope.launch {
            val device = deviceManager.connectedDevice.first()
            
            if (device == null) {
                Log.w(TAG, "No device connected, cannot execute command")
                return@launch
            }
            
            when (command.type) {
                CommandType.POWER -> device.executeControllerButton(DeviceControllerButton.POWER)
                CommandType.VOLUME_UP -> device.executeControllerButton(DeviceControllerButton.VOLUME_UP)
                CommandType.VOLUME_DOWN -> device.executeControllerButton(DeviceControllerButton.VOLUME_DOWN)
                CommandType.MUTE -> device.executeControllerButton(DeviceControllerButton.MUTE)
                CommandType.CHANNEL_UP -> device.executeControllerButton(DeviceControllerButton.CHANNEL_UP)
                CommandType.CHANNEL_DOWN -> device.executeControllerButton(DeviceControllerButton.CHANNEL_DOWN)
                CommandType.UP -> device.executeControllerButton(DeviceControllerButton.UP)
                CommandType.DOWN -> device.executeControllerButton(DeviceControllerButton.DOWN)
                CommandType.LEFT -> device.executeControllerButton(DeviceControllerButton.LEFT)
                CommandType.RIGHT -> device.executeControllerButton(DeviceControllerButton.RIGHT)
                CommandType.OK -> device.executeControllerButton(DeviceControllerButton.OK)
                CommandType.BACK -> device.executeControllerButton(DeviceControllerButton.BACK)
                CommandType.EXIT -> device.executeControllerButton(DeviceControllerButton.EXIT)
                CommandType.HOME -> device.executeControllerButton(DeviceControllerButton.HOME)
                CommandType.INFO -> device.executeControllerButton(DeviceControllerButton.INFO)
                CommandType.SOURCE -> device.executeControllerButton(DeviceControllerButton.SOURCE)
                CommandType.MENU -> device.executeControllerButton(DeviceControllerButton.MENU)
                CommandType.QMENU -> device.executeControllerButton(DeviceControllerButton.QMENU)
                CommandType.LAUNCH_APP -> handleLaunchApp(device, command.data)
                CommandType.SELECT_REMOTE -> handleSelectRemote(command.data)
                CommandType.UNKNOWN -> Log.w(TAG, "Unknown command type")
            }
        }
    }
    
    /**
     * Handle app launch commands from watch
     */
    private fun handleLaunchApp(device: Device, appName: String?) {
        if (appName.isNullOrBlank()) {
            Log.w(TAG, "App name is null or blank")
            return
        }
        
        // Map common app names to their IDs
        val appId = when (appName.uppercase()) {
            "NETFLIX" -> "netflix"
            "YOUTUBE" -> "youtube.leanback.v4"
            "PRIME", "PRIME VIDEO" -> "amazon"
            "HOTSTAR", "DISNEY+HOTSTAR" -> "hotstar"
            "ZEE5" -> "zee5"
            "JIOTV" -> "jiotv"
            else -> appName.lowercase()
        }
        
        Log.d(TAG, "Launching app: $appName (ID: $appId)")
        device.launchApp(appId)
    }
    
    /**
     * Handle remote selection from watch
     */
    private fun handleSelectRemote(remoteName: String?) {
        if (remoteName.isNullOrBlank()) {
            Log.w(TAG, "Remote name is null or blank")
            return
        }
        
        scope.launch {
            // Find device by name
            val devices = deviceManager.devices.first()
            val targetDevice = devices.find { 
                it.displayName.equals(remoteName, ignoreCase = true) ||
                it.tv.name.equals(remoteName, ignoreCase = true)
            }
            
            if (targetDevice != null) {
                Log.d(TAG, "Switching to remote: ${targetDevice.displayName}")
                targetDevice.connect()
            } else {
                Log.w(TAG, "Remote not found: $remoteName")
            }
        }
    }
}
