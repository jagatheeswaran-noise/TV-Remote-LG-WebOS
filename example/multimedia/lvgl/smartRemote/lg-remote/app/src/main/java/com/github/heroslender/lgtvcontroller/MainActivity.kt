package com.github.heroslender.lgtvcontroller

import android.content.Intent
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.material3.Surface
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.navigation.compose.rememberNavController
import com.github.heroslender.lgtvcontroller.ui.navigation.ControllerNavHost
import com.github.heroslender.lgtvcontroller.ui.theme.LGTVControllerTheme
import com.github.heroslender.lgtvcontroller.watch.BleCommunicationService
import dagger.hilt.android.AndroidEntryPoint
import javax.inject.Inject

@AndroidEntryPoint
class MainActivity : ComponentActivity() {
    @Inject
    lateinit var deviceManager: DeviceManager

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        
        // Start BLE communication service
        startBleService()
        
        setContent {
            LGTVControllerTheme {
                Surface(modifier = Modifier.fillMaxSize()) {
                    ControllerApp()
                }
            }
        }
    }

    override fun onResume() {
        super.onResume()

        deviceManager.resume()
    }

    override fun onPause() {
        super.onPause()

        deviceManager.pause()
    }
    
    override fun onDestroy() {
        super.onDestroy()
        
        // Stop BLE service when activity is destroyed
        stopBleService()
    }
    
    /**
     * Start the BLE communication service
     */
    private fun startBleService() {
        val serviceIntent = Intent(this, BleCommunicationService::class.java)
        startService(serviceIntent)
    }
    
    /**
     * Stop the BLE service
     */
    private fun stopBleService() {
        val serviceIntent = Intent(this, BleCommunicationService::class.java)
        stopService(serviceIntent)
    }
}

@Composable
fun ControllerApp(navController: androidx.navigation.NavHostController = rememberNavController()) {
    ControllerNavHost(navController)
}

