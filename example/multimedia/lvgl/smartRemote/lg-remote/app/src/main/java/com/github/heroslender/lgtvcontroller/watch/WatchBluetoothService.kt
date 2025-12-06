package com.github.heroslender.lgtvcontroller.watch

import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothSocket
import android.app.Service
import android.content.Intent
import android.os.Binder
import android.os.IBinder
import android.util.Log
import dagger.hilt.android.AndroidEntryPoint
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.launch
import java.io.IOException
import java.io.InputStream
import java.util.UUID
import javax.inject.Inject

/**
 * Service for handling Bluetooth SPP communication with the Sifli watch
 * Receives button press events from watch and forwards them to the TV controller
 */
@AndroidEntryPoint
class WatchBluetoothService : Service() {
    
    @Inject
    lateinit var watchBridge: WatchControllerBridge
    
    private val binder = LocalBinder()
    private var bluetoothSocket: BluetoothSocket? = null
    private var inputStream: InputStream? = null
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private var connected = false
    private var isReading = false
    
    companion object {
        private const val TAG = "WatchBluetoothService"
        // Standard Serial Port Profile UUID
        private val SPP_UUID = UUID.fromString("00001101-0000-1000-8000-00805F9B34FB")
        
        // Action for broadcasting connection status
        const val ACTION_WATCH_CONNECTED = "com.github.heroslender.lgtvcontroller.WATCH_BT_CONNECTED"
        const val ACTION_WATCH_DISCONNECTED = "com.github.heroslender.lgtvcontroller.WATCH_BT_DISCONNECTED"
        const val ACTION_WATCH_COMMAND = "com.github.heroslender.lgtvcontroller.WATCH_BT_COMMAND"
        const val EXTRA_COMMAND = "command"
        const val EXTRA_DEVICE_NAME = "device_name"
    }
    
    inner class LocalBinder : Binder() {
        fun getService(): WatchBluetoothService = this@WatchBluetoothService
    }
    
    override fun onBind(intent: Intent?): IBinder {
        return binder
    }
    
    override fun onCreate() {
        super.onCreate()
        Log.d(TAG, "WatchBluetoothService created")
    }
    
    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        intent?.let {
            val deviceAddress = it.getStringExtra("device_address")
            if (deviceAddress != null) {
                connectToDevice(deviceAddress)
            }
        }
        return START_STICKY
    }
    
    override fun onDestroy() {
        super.onDestroy()
        disconnect()
        scope.cancel()
        Log.d(TAG, "WatchBluetoothService destroyed")
    }
    
    /**
     * Connect to watch via Bluetooth
     * @param deviceAddress MAC address of the watch (e.g., "00:11:22:33:44:55")
     */
    fun connectToDevice(deviceAddress: String) {
        scope.launch {
            try {
                val bluetoothAdapter = BluetoothAdapter.getDefaultAdapter()
                if (bluetoothAdapter == null) {
                    Log.e(TAG, "Bluetooth not supported on this device")
                    return@launch
                }
                
                if (!bluetoothAdapter.isEnabled) {
                    Log.e(TAG, "Bluetooth is not enabled")
                    return@launch
                }
                
                val device: BluetoothDevice = bluetoothAdapter.getRemoteDevice(deviceAddress)
                Log.d(TAG, "Connecting to: ${device.name} ($deviceAddress)")
                
                // Create RFCOMM socket
                bluetoothSocket = device.createRfcommSocketToServiceRecord(SPP_UUID)
                
                // Cancel discovery to improve connection speed
                bluetoothAdapter.cancelDiscovery()
                
                // Connect to the device
                bluetoothSocket?.connect()
                
                inputStream = bluetoothSocket?.inputStream
                connected = true
                
                val intent = Intent(ACTION_WATCH_CONNECTED)
                intent.putExtra(EXTRA_DEVICE_NAME, device.name ?: "Unknown")
                sendBroadcast(intent)
                
                Log.i(TAG, "Connected to watch via Bluetooth: ${device.name}")
                
                // Start reading data
                startReading()
                
            } catch (e: IOException) {
                Log.e(TAG, "Error connecting to watch", e)
                disconnect()
            } catch (e: SecurityException) {
                Log.e(TAG, "Bluetooth permission denied", e)
                disconnect()
            }
        }
    }
    
    /**
     * Start reading data from Bluetooth
     */
    private fun startReading() {
        if (isReading) return
        
        isReading = true
        scope.launch(Dispatchers.IO) {
            val buffer = ByteArray(1024)
            val stringBuilder = StringBuilder()
            
            try {
                while (connected && inputStream != null) {
                    val bytesRead = inputStream?.read(buffer)
                    if (bytesRead != null && bytesRead > 0) {
                        val data = String(buffer, 0, bytesRead)
                        stringBuilder.append(data)
                        
                        // Process complete lines (commands end with \n)
                        var newlineIndex = stringBuilder.indexOf('\n')
                        while (newlineIndex >= 0) {
                            val line = stringBuilder.substring(0, newlineIndex).trim()
                            stringBuilder.delete(0, newlineIndex + 1)
                            
                            if (line.isNotEmpty()) {
                                processCommand(line)
                            }
                            
                            newlineIndex = stringBuilder.indexOf('\n')
                        }
                    }
                }
            } catch (e: IOException) {
                Log.e(TAG, "Error reading from Bluetooth", e)
                disconnect()
            } finally {
                isReading = false
            }
        }
    }
    
    /**
     * Process received command
     */
    private fun processCommand(commandStr: String) {
        scope.launch(Dispatchers.Main) {
            try {
                Log.d(TAG, "Received from watch: $commandStr")
                
                // Parse and execute command
                val command = WatchCommandParser.parse(commandStr)
                if (command != null) {
                    watchBridge.executeCommand(command)
                    
                    // Broadcast command
                    val intent = Intent(ACTION_WATCH_COMMAND)
                    intent.putExtra(EXTRA_COMMAND, commandStr)
                    sendBroadcast(intent)
                } else {
                    Log.w(TAG, "Failed to parse command: $commandStr")
                }
            } catch (e: Exception) {
                Log.e(TAG, "Error processing watch command", e)
            }
        }
    }
    
    /**
     * Disconnect from watch
     */
    private fun disconnect() {
        connected = false
        isReading = false
        
        try {
            inputStream?.close()
            bluetoothSocket?.close()
        } catch (e: IOException) {
            Log.e(TAG, "Error closing Bluetooth connection", e)
        }
        
        inputStream = null
        bluetoothSocket = null
        
        sendBroadcast(Intent(ACTION_WATCH_DISCONNECTED))
        Log.i(TAG, "Disconnected from watch")
    }
    
    /**
     * Send data to watch (for future bidirectional communication)
     */
    fun sendToWatch(message: String) {
        scope.launch(Dispatchers.IO) {
            try {
                bluetoothSocket?.outputStream?.write(message.toByteArray())
                bluetoothSocket?.outputStream?.write("\n".toByteArray())
                Log.d(TAG, "Sent to watch: $message")
            } catch (e: IOException) {
                Log.e(TAG, "Error sending data to watch", e)
            }
        }
    }
    
    /**
     * Check if connected to watch
     */
    fun isConnected(): Boolean = connected
    
    /**
     * Get list of paired Bluetooth devices
     */
    fun getPairedDevices(): List<BluetoothDevice> {
        return try {
            val bluetoothAdapter = BluetoothAdapter.getDefaultAdapter()
            bluetoothAdapter?.bondedDevices?.toList() ?: emptyList()
        } catch (e: SecurityException) {
            Log.e(TAG, "Permission denied for getting paired devices", e)
            emptyList()
        }
    }
}
