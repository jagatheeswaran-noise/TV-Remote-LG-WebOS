package com.github.heroslender.lgtvcontroller.watch

import android.app.Service
import android.bluetooth.*
import android.bluetooth.le.*
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Binder
import android.os.IBinder
import android.os.ParcelUuid
import android.util.Log
import dagger.hilt.android.AndroidEntryPoint
import kotlinx.coroutines.*
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import java.nio.ByteBuffer
import java.nio.ByteOrder
import javax.inject.Inject

@AndroidEntryPoint
class BleCommunicationService : Service() {

    @Inject
    lateinit var bridge: WatchControllerBridge

    private val binder = LocalBinder()
    private var bluetoothAdapter: BluetoothAdapter? = null
    private var bluetoothLeScanner: BluetoothLeScanner? = null
    private var bluetoothGatt: BluetoothGatt? = null
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)

    private val _connectionState = MutableStateFlow<ConnectionState>(ConnectionState.DISCONNECTED)
    val connectionState: StateFlow<ConnectionState> = _connectionState

    enum class ConnectionState {
        DISCONNECTED, SCANNING, CONNECTING, CONNECTED
    }

    private val scanCallback = object : ScanCallback() {
        override fun onScanResult(callbackType: Int, result: ScanResult) {
            val device = result.device
            Log.d(TAG, "Found device: ${device.name} ${device.address}")

            // Check if device has our service
            val scanRecord = result.scanRecord
            if (scanRecord?.serviceUuids?.contains(ParcelUuid(BleConstants.SERVICE_UUID)) == true) {
                Log.d(TAG, "Found smartRemote device: ${device.name}")
                bluetoothLeScanner?.stopScan(this)
                connectToDevice(device)
            }
        }

        override fun onScanFailed(errorCode: Int) {
            Log.e(TAG, "Scan failed: $errorCode")
            _connectionState.value = ConnectionState.DISCONNECTED
        }
    }

    private val gattCallback = object : BluetoothGattCallback() {
        override fun onConnectionStateChange(gatt: BluetoothGatt, status: Int, newState: Int) {
            if (status == BluetoothGatt.GATT_SUCCESS) {
                when (newState) {
                    BluetoothProfile.STATE_CONNECTED -> {
                        Log.d(TAG, "Connected to GATT server")
                        _connectionState.value = ConnectionState.CONNECTED
                        gatt.discoverServices()
                    }
                    BluetoothProfile.STATE_DISCONNECTED -> {
                        Log.d(TAG, "Disconnected from GATT server")
                        _connectionState.value = ConnectionState.DISCONNECTED
                        bluetoothGatt = null
                        // Retry connection after delay
                        scope.launch {
                            delay(5000)
                            startScanning()
                        }
                    }
                }
            } else {
                Log.e(TAG, "Connection state change failed: $status")
                _connectionState.value = ConnectionState.DISCONNECTED
            }
        }

        override fun onServicesDiscovered(gatt: BluetoothGatt, status: Int) {
            if (status == BluetoothGatt.GATT_SUCCESS) {
                Log.d(TAG, "Services discovered")
                val service = gatt.getService(BleConstants.SERVICE_UUID)
                if (service != null) {
                    val characteristic = service.getCharacteristic(BleConstants.CHARACTERISTIC_UUID)
                    if (characteristic != null) {
                        gatt.setCharacteristicNotification(characteristic, true)
                        val descriptor = characteristic.getDescriptor(BleConstants.CCCD_UUID)
                        descriptor.value = BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
                        gatt.writeDescriptor(descriptor)
                    }
                }
            } else {
                Log.e(TAG, "Service discovery failed: $status")
            }
        }

        override fun onCharacteristicChanged(gatt: BluetoothGatt, characteristic: BluetoothGattCharacteristic) {
            if (characteristic.uuid == BleConstants.CHARACTERISTIC_UUID) {
                val data = characteristic.value
                if (data.size >= 4) {
                    val value = ByteBuffer.wrap(data).order(ByteOrder.LITTLE_ENDIAN).int
                    Log.d(TAG, "Received value: $value")
                    val command = mapValueToCommand(value)
                    if (command != null) {
                        bridge.executeCommand(command)
                    }
                }
            }
        }
    }

    inner class LocalBinder : Binder() {
        fun getService(): BleCommunicationService = this@BleCommunicationService
    }

    override fun onBind(intent: Intent): IBinder = binder

    override fun onCreate() {
        super.onCreate()
        val bluetoothManager = getSystemService(BLUETOOTH_SERVICE) as BluetoothManager
        bluetoothAdapter = bluetoothManager.adapter
        bluetoothLeScanner = bluetoothAdapter?.bluetoothLeScanner
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        startScanning()
        return START_STICKY
    }

    override fun onDestroy() {
        super.onDestroy()
        bluetoothGatt?.close()
        scope.cancel()
    }

    private fun startScanning() {
        if (bluetoothAdapter?.isEnabled != true) {
            Log.w(TAG, "Bluetooth not enabled")
            return
        }

        if (checkSelfPermission(android.Manifest.permission.ACCESS_FINE_LOCATION) != PackageManager.PERMISSION_GRANTED) {
            Log.w(TAG, "Location permission not granted")
            return
        }

        _connectionState.value = ConnectionState.SCANNING
        val scanFilter = ScanFilter.Builder()
            .setServiceUuid(ParcelUuid(BleConstants.SERVICE_UUID))
            .build()
        val scanSettings = ScanSettings.Builder()
            .setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY)
            .build()

        bluetoothLeScanner?.startScan(listOf(scanFilter), scanSettings, scanCallback)
        Log.d(TAG, "Started scanning for smartRemote")
    }

    private fun connectToDevice(device: BluetoothDevice) {
        _connectionState.value = ConnectionState.CONNECTING
        bluetoothGatt = device.connectGatt(this, false, gattCallback)
    }

    private fun mapValueToCommand(value: Int): WatchCommand? {
        return when (value) {
            1 -> WatchCommand(CommandType.OK)
            2 -> WatchCommand(CommandType.UP)
            3 -> WatchCommand(CommandType.DOWN)
            4 -> WatchCommand(CommandType.LEFT)
            5 -> WatchCommand(CommandType.RIGHT)
            6 -> WatchCommand(CommandType.VOLUME_UP)
            7 -> WatchCommand(CommandType.VOLUME_DOWN)
            8 -> WatchCommand(CommandType.MUTE)
            12 -> WatchCommand(CommandType.BACK)
            13 -> WatchCommand(CommandType.LAUNCH_APP, "YouTube")
            14 -> WatchCommand(CommandType.LAUNCH_APP, "Netflix")
            15 -> WatchCommand(CommandType.LAUNCH_APP, "Prime")
            16 -> WatchCommand(CommandType.LAUNCH_APP, "Zee5")
            17 -> WatchCommand(CommandType.LAUNCH_APP, "Hotstar")
            18 -> WatchCommand(CommandType.LAUNCH_APP, "JioTV")
            else -> null
        }
    }

    companion object {
        private const val TAG = "BleCommunicationService"
    }
}