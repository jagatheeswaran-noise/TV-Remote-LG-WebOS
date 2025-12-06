package com.github.heroslender.lgtvcontroller.watch

import android.app.Service
import android.content.Intent
import android.hardware.usb.UsbManager
import android.os.Binder
import android.os.IBinder
import android.util.Log
import com.hoho.android.usbserial.driver.UsbSerialPort
import com.hoho.android.usbserial.driver.UsbSerialProber
import com.hoho.android.usbserial.util.SerialInputOutputManager
import dagger.hilt.android.AndroidEntryPoint
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.launch
import java.io.IOException
import javax.inject.Inject

/**
 * Service for handling UART communication with the Sifli watch
 * Receives button press events from watch and forwards them to the TV controller
 */
@AndroidEntryPoint
class WatchCommunicationService : Service(), SerialInputOutputManager.Listener {
    
    @Inject
    lateinit var watchBridge: WatchControllerBridge
    
    private val binder = LocalBinder()
    private var serialPort: UsbSerialPort? = null
    private var serialIoManager: SerialInputOutputManager? = null
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private var connected = false
    
    companion object {
        private const val TAG = "WatchCommService"
        private const val BAUD_RATE = 115200
        
        // Action for broadcasting connection status
        const val ACTION_WATCH_CONNECTED = "com.github.heroslender.lgtvcontroller.WATCH_CONNECTED"
        const val ACTION_WATCH_DISCONNECTED = "com.github.heroslender.lgtvcontroller.WATCH_DISCONNECTED"
        const val ACTION_WATCH_COMMAND = "com.github.heroslender.lgtvcontroller.WATCH_COMMAND"
        const val EXTRA_COMMAND = "command"
    }
    
    inner class LocalBinder : Binder() {
        fun getService(): WatchCommunicationService = this@WatchCommunicationService
    }
    
    override fun onBind(intent: Intent?): IBinder {
        return binder
    }
    
    override fun onCreate() {
        super.onCreate()
        Log.d(TAG, "WatchCommunicationService created")
        connectToWatch()
    }
    
    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        return START_STICKY
    }
    
    override fun onDestroy() {
        super.onDestroy()
        disconnect()
        scope.cancel()
        Log.d(TAG, "WatchCommunicationService destroyed")
    }
    
    /**
     * Connect to the watch via USB/UART
     */
    private fun connectToWatch() {
        scope.launch {
            try {
                val usbManager = getSystemService(USB_SERVICE) as UsbManager
                val availableDrivers = UsbSerialProber.getDefaultProber().findAllDrivers(usbManager)
                
                if (availableDrivers.isEmpty()) {
                    Log.w(TAG, "No USB serial devices found")
                    return@launch
                }
                
                // Use the first available device (you may want to filter by VID/PID for Sifli)
                val driver = availableDrivers[0]
                val connection = usbManager.openDevice(driver.device)
                
                if (connection == null) {
                    Log.e(TAG, "Failed to open USB device. Check permissions.")
                    return@launch
                }
                
                serialPort = driver.ports[0]
                serialPort?.open(connection)
                serialPort?.setParameters(BAUD_RATE, 8, UsbSerialPort.STOPBITS_1, UsbSerialPort.PARITY_NONE)
                
                // Start IO manager to read data
                serialIoManager = SerialInputOutputManager(serialPort, this@WatchCommunicationService)
                serialIoManager?.start()
                
                connected = true
                sendBroadcast(Intent(ACTION_WATCH_CONNECTED))
                Log.i(TAG, "Connected to watch via UART")
                
            } catch (e: Exception) {
                Log.e(TAG, "Error connecting to watch", e)
                disconnect()
            }
        }
    }
    
    /**
     * Disconnect from watch
     */
    private fun disconnect() {
        connected = false
        serialIoManager?.stop()
        serialIoManager = null
        
        try {
            serialPort?.close()
        } catch (e: IOException) {
            Log.e(TAG, "Error closing serial port", e)
        }
        serialPort = null
        
        sendBroadcast(Intent(ACTION_WATCH_DISCONNECTED))
        Log.i(TAG, "Disconnected from watch")
    }
    
    /**
     * Called when data is received from watch
     */
    override fun onNewData(data: ByteArray) {
        scope.launch(Dispatchers.Main) {
            try {
                val receivedData = String(data).trim()
                Log.d(TAG, "Received from watch: $receivedData")
                
                // Parse and execute command
                val command = WatchCommandParser.parse(receivedData)
                if (command != null) {
                    watchBridge.executeCommand(command)
                    
                    // Broadcast command for other components if needed
                    val intent = Intent(ACTION_WATCH_COMMAND)
                    intent.putExtra(EXTRA_COMMAND, receivedData)
                    sendBroadcast(intent)
                } else {
                    Log.w(TAG, "Failed to parse command: $receivedData")
                }
            } catch (e: Exception) {
                Log.e(TAG, "Error processing watch data", e)
            }
        }
    }
    
    /**
     * Called on serial errors
     */
    override fun onRunError(e: Exception) {
        Log.e(TAG, "Serial communication error", e)
        disconnect()
        
        // Try to reconnect after a delay
        scope.launch {
            kotlinx.coroutines.delay(5000)
            if (!connected) {
                connectToWatch()
            }
        }
    }
    
    /**
     * Send data to watch (for future bidirectional communication)
     */
    fun sendToWatch(message: String) {
        scope.launch {
            try {
                serialPort?.write(message.toByteArray(), 1000)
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
}
