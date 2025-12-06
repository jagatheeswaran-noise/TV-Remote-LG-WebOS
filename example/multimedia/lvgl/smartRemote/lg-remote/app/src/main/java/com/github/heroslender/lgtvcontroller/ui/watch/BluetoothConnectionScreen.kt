package com.github.heroslender.lgtvcontroller.ui.watch

import android.Manifest
import android.app.Activity
import android.bluetooth.BluetoothAdapter
import android.content.Intent
import android.content.pm.PackageManager
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.*
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.ChevronRight
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import androidx.core.app.ActivityCompat
import androidx.core.content.ContextCompat
import androidx.lifecycle.viewmodel.compose.viewModel
import com.github.heroslender.lgtvcontroller.watch.BleCommunicationService

@Composable
fun BluetoothConnectionScreen(
    onConnected: () -> Unit,
    viewModel: BluetoothConnectionViewModel = viewModel()
) {
    val context = LocalContext.current
    val activity = context as? Activity

    val connectionState by viewModel.connectionState.collectAsState()
    val permissionGranted by viewModel.permissionGranted.collectAsState()
    val bluetoothEnabled by viewModel.bluetoothEnabled.collectAsState()
    val discoveredDevices by viewModel.discoveredDevices.collectAsState()

    // Check permissions and Bluetooth status when screen is first shown
    LaunchedEffect(Unit) {
        activity?.let { viewModel.checkPermissionsAndBluetooth(it) }
    }

    // Permission request launcher
    val permissionLauncher = rememberLauncherForActivityResult(
        contract = ActivityResultContracts.RequestMultiplePermissions()
    ) { permissions ->
        val allGranted = permissions.values.all { it }
        viewModel.onPermissionResult(allGranted)
    }

    // Bluetooth enable launcher
    val bluetoothLauncher = rememberLauncherForActivityResult(
        contract = ActivityResultContracts.StartActivityForResult()
    ) { result ->
        val enabled = result.resultCode == Activity.RESULT_OK
        viewModel.onBluetoothResult(enabled)
    }

    LaunchedEffect(connectionState) {
        if (connectionState == BleCommunicationService.ConnectionState.CONNECTED) {
            onConnected()
        }
    }

    Column(
        modifier = Modifier
            .fillMaxSize()
            .padding(16.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
        verticalArrangement = Arrangement.Center
    ) {
        Text(
            text = "Smart Remote Watch Connection",
            style = MaterialTheme.typography.headlineMedium,
            modifier = Modifier.padding(bottom = 32.dp)
        )

        Card(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 16.dp)
        ) {
            Column(
                modifier = Modifier.padding(24.dp),
                horizontalAlignment = Alignment.CenterHorizontally
            ) {
                // Check Bluetooth and permissions first
                if (!bluetoothEnabled) {
                    Text(
                        text = "Bluetooth Required",
                        style = MaterialTheme.typography.bodyLarge,
                        color = MaterialTheme.colorScheme.error,
                        modifier = Modifier.padding(bottom = 8.dp)
                    )
                    Text(
                        text = "Please enable Bluetooth to connect to smart watch",
                        style = MaterialTheme.typography.bodyMedium,
                        modifier = Modifier.padding(bottom = 16.dp)
                    )
                    Button(
                        onClick = {
                            val enableBtIntent = Intent(BluetoothAdapter.ACTION_REQUEST_ENABLE)
                            bluetoothLauncher.launch(enableBtIntent)
                        }
                    ) {
                        Text("Enable Bluetooth")
                    }
                } else if (!permissionGranted) {
                    Text(
                        text = "Permissions Required",
                        style = MaterialTheme.typography.bodyLarge,
                        color = MaterialTheme.colorScheme.error,
                        modifier = Modifier.padding(bottom = 8.dp)
                    )
                    Text(
                        text = "Location and Bluetooth permissions are needed to scan for devices",
                        style = MaterialTheme.typography.bodyMedium,
                        modifier = Modifier.padding(bottom = 16.dp)
                    )
                    Button(
                        onClick = {
                            permissionLauncher.launch(
                                arrayOf(
                                    Manifest.permission.ACCESS_FINE_LOCATION,
                                    Manifest.permission.BLUETOOTH_SCAN,
                                    Manifest.permission.BLUETOOTH_CONNECT
                                )
                            )
                        }
                    ) {
                        Text("Grant Permissions")
                    }
                } else {
                    // Permissions granted and Bluetooth enabled, show device list
                    when (connectionState) {
                        BleCommunicationService.ConnectionState.SCANNING -> {
                            Column(horizontalAlignment = Alignment.CenterHorizontally) {
                                Text(
                                    text = "Scanning for Devices",
                                    style = MaterialTheme.typography.bodyLarge,
                                    color = MaterialTheme.colorScheme.primary
                                )
                                Text(
                                    text = "${discoveredDevices.size} device(s) found",
                                    style = MaterialTheme.typography.bodyMedium,
                                    modifier = Modifier.padding(top = 8.dp)
                                )
                                CircularProgressIndicator(
                                    modifier = Modifier.padding(top = 16.dp, bottom = 16.dp)
                                )
                                
                                if (discoveredDevices.isNotEmpty()) {
                                    Text(
                                        text = "Select Your Smart Watch",
                                        style = MaterialTheme.typography.titleMedium,
                                        modifier = Modifier.padding(bottom = 8.dp)
                                    )
                                    Column(
                                        modifier = Modifier.fillMaxWidth(),
                                        verticalArrangement = Arrangement.spacedBy(8.dp)
                                    ) {
                                        discoveredDevices.forEach { device ->
                                            Card(
                                                modifier = Modifier.fillMaxWidth(),
                                                onClick = { viewModel.connectToDevice(device) }
                                            ) {
                                                Row(
                                                    modifier = Modifier
                                                        .fillMaxWidth()
                                                        .padding(16.dp),
                                                    horizontalArrangement = Arrangement.SpaceBetween,
                                                    verticalAlignment = Alignment.CenterVertically
                                                ) {
                                                    Column {
                                                        Text(
                                                            text = device.name ?: "Unknown Device",
                                                            style = MaterialTheme.typography.bodyLarge
                                                        )
                                                        Text(
                                                            text = device.address,
                                                            style = MaterialTheme.typography.bodySmall,
                                                            color = MaterialTheme.colorScheme.onSurfaceVariant
                                                        )
                                                    }
                                                    Icon(
                                                        imageVector = Icons.Default.ChevronRight,
                                                        contentDescription = "Connect"
                                                    )
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                        BleCommunicationService.ConnectionState.CONNECTING -> {
                            Text(
                                text = "Connecting",
                                style = MaterialTheme.typography.bodyLarge,
                                color = MaterialTheme.colorScheme.primary
                            )
                            Text(
                                text = "Connecting to smart watch...",
                                style = MaterialTheme.typography.bodyMedium,
                                modifier = Modifier.padding(top = 8.dp)
                            )
                            CircularProgressIndicator(
                                modifier = Modifier.padding(top = 16.dp)
                            )
                        }
                        BleCommunicationService.ConnectionState.CONNECTED -> {
                            Text(
                                text = "Connected",
                                style = MaterialTheme.typography.bodyLarge,
                                color = MaterialTheme.colorScheme.primary
                            )
                            Text(
                                text = "Smart watch connected successfully!",
                                style = MaterialTheme.typography.bodyMedium,
                                modifier = Modifier.padding(top = 8.dp)
                            )
                        }
                        BleCommunicationService.ConnectionState.DISCONNECTED -> {
                            Text(
                                text = "Disconnected",
                                style = MaterialTheme.typography.bodyLarge,
                                color = MaterialTheme.colorScheme.error
                            )
                            Text(
                                text = "Starting scan...",
                                style = MaterialTheme.typography.bodyMedium,
                                modifier = Modifier.padding(top = 8.dp)
                            )
                        }
                    }
                }
            }
        }

        if (permissionGranted && bluetoothEnabled && connectionState == BleCommunicationService.ConnectionState.DISCONNECTED) {
            TextButton(
                onClick = { viewModel.retryConnection() },
                modifier = Modifier.padding(top = 16.dp)
            ) {
                Text("Retry Scan")
            }
        }
    }
}