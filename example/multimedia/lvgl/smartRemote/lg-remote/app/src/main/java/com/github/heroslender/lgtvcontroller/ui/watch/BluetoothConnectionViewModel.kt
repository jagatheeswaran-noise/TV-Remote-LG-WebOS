package com.github.heroslender.lgtvcontroller.ui.watch

import android.Manifest
import android.app.Activity
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothDevice
import android.content.Intent
import android.content.pm.PackageManager
import androidx.core.app.ActivityCompat
import androidx.core.content.ContextCompat
import androidx.lifecycle.ViewModel
import com.github.heroslender.lgtvcontroller.watch.BleCommunicationService
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow

class BluetoothConnectionViewModel : ViewModel() {

    val connectionState: StateFlow<BleCommunicationService.ConnectionState> = BleCommunicationService.sharedConnectionState
    val discoveredDevices: StateFlow<List<BluetoothDevice>> = BleCommunicationService.sharedDiscoveredDevices

    private val _permissionGranted = MutableStateFlow(false)
    val permissionGranted = _permissionGranted.asStateFlow()

    private val _bluetoothEnabled = MutableStateFlow(false)
    val bluetoothEnabled = _bluetoothEnabled.asStateFlow()

    fun checkPermissionsAndBluetooth(activity: Activity) {
        // Check if Bluetooth is enabled
        val bluetoothAdapter = BluetoothAdapter.getDefaultAdapter()
        _bluetoothEnabled.value = bluetoothAdapter?.isEnabled == true

        // Check permissions
        val hasLocationPermission = ContextCompat.checkSelfPermission(
            activity, Manifest.permission.ACCESS_FINE_LOCATION
        ) == PackageManager.PERMISSION_GRANTED

        val hasBluetoothScanPermission = ContextCompat.checkSelfPermission(
            activity, Manifest.permission.BLUETOOTH_SCAN
        ) == PackageManager.PERMISSION_GRANTED

        val hasBluetoothConnectPermission = ContextCompat.checkSelfPermission(
            activity, Manifest.permission.BLUETOOTH_CONNECT
        ) == PackageManager.PERMISSION_GRANTED

        _permissionGranted.value = hasLocationPermission && hasBluetoothScanPermission && hasBluetoothConnectPermission

        // If both are ready, start scanning
        if (_permissionGranted.value && _bluetoothEnabled.value) {
            startScanning()
        }
    }

    fun requestPermissions(activity: Activity) {
        ActivityCompat.requestPermissions(
            activity,
            arrayOf(
                Manifest.permission.ACCESS_FINE_LOCATION,
                Manifest.permission.BLUETOOTH_SCAN,
                Manifest.permission.BLUETOOTH_CONNECT
            ),
            PERMISSION_REQUEST_CODE
        )
    }

    fun enableBluetooth(activity: Activity) {
        val enableBtIntent = Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE)
        activity.startActivityForResult(enableBtIntent, BLUETOOTH_REQUEST_CODE)
    }

    fun onPermissionResult(granted: Boolean) {
        _permissionGranted.value = granted
        if (granted && _bluetoothEnabled.value) {
            startScanning()
        }
    }

    fun onBluetoothResult(enabled: Boolean) {
        _bluetoothEnabled.value = enabled
        if (enabled && _permissionGranted.value) {
            startScanning()
        }
    }

    private fun startScanning() {
        BleCommunicationService.startScanningIfReady()
    }

    fun connectToDevice(device: BluetoothDevice) {
        BleCommunicationService.connectToSelectedDevice(device)
    }

    fun retryConnection() {
        startScanning()
    }

    companion object {
        const val PERMISSION_REQUEST_CODE = 1001
        const val BLUETOOTH_REQUEST_CODE = 1002
    }
}