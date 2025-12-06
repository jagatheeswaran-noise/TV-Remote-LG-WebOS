# Watch Interface Integration Guide

## Overview

This integration connects the Sifli UART watch interface with the LG TV Remote Android app. Button presses on the watch trigger commands that are sent via UART to the Android app, which then controls the TV.

## Architecture

```
┌─────────────────┐         UART         ┌──────────────────────┐
│  Sifli Watch    │ ──────────────────→  │  Android App         │
│  (smartRemote)  │   Serial Commands    │  (LG Remote)         │
└─────────────────┘                      └──────────────────────┘
       ↓                                            ↓
  Button Press                              WatchCommunicationService
       ↓                                            ↓
  main.c sends                              WatchCommandParser
  "COMMAND\n"                                       ↓
                                           WatchControllerBridge
                                                    ↓
                                              DeviceManager
                                                    ↓
                                              TV Control
```

## Components Created

### 1. **WatchCommand.kt**
- Defines command types (POWER, VOLUME_UP, etc.)
- Parser for converting string commands from watch to command objects
- Supports all remote control buttons and app launches

### 2. **WatchControllerBridge.kt**
- Bridges watch commands to TV controller
- Maps watch button presses to `DeviceControllerButton` actions
- Handles app launching and remote selection

### 3. **WatchCommunicationService.kt**
- Android service that manages UART communication
- Uses `usb-serial-for-android` library
- Automatically connects to USB serial devices
- Listens for commands and forwards to bridge

### 4. **AndroidManifest.xml Updates**
- Added USB permissions
- Registered `WatchCommunicationService`
- USB device attachment intent filter

### 5. **MainActivity.kt Updates**
- Starts/stops watch service on activity lifecycle

## Command Protocol

### Format
Commands sent from watch to Android via UART:

```
COMMAND_NAME\n
```

or with data:

```
COMMAND_NAME:DATA\n
```

### Supported Commands

#### Basic Remote Control
- `POWER` - Power on/off TV
- `VOLUME_UP` or `VOL_UP` - Increase volume
- `VOLUME_DOWN` or `VOL_DOWN` - Decrease volume
- `MUTE` - Toggle mute
- `CHANNEL_UP` or `CH_UP` - Next channel
- `CHANNEL_DOWN` or `CH_DOWN` - Previous channel

#### Navigation
- `UP` - Navigate up
- `DOWN` - Navigate down
- `LEFT` - Navigate left
- `RIGHT` - Navigate right
- `OK` or `ENTER` - Confirm selection
- `BACK` - Go back
- `EXIT` - Exit current app
- `HOME` - Go to home screen

#### Additional Controls
- `INFO` - Show info
- `SOURCE` - Change input source
- `MENU` - Open menu
- `QMENU` - Quick menu

#### App Launching
- `YOUTUBE` - Launch YouTube
- `NETFLIX` - Launch Netflix
- `PRIME` - Launch Prime Video
- `HOTSTAR` - Launch Hotstar
- `ZEE5` - Launch Zee5
- `JIOTV` - Launch JioTV

Or use format:
```
LAUNCH_APP:AppName
```

#### Remote Selection
```
SELECT_REMOTE:Living Room TV
```

## Watch C Code Integration

### Update main.c Button Handler

Modify the `btn_event_handler` function in `smartRemote/src/main.c` to send UART commands:

```c
/* UART device handle (declare globally) */
static rt_device_t uart_device = RT_NULL;

/* Initialize UART (call in main before UI creation) */
static void init_uart_for_android(void)
{
    uart_device = rt_device_find("uart1");  // Change to your UART device name
    if (uart_device != RT_NULL) {
        rt_device_open(uart_device, RT_DEVICE_FLAG_RDWR);
        rt_kprintf("UART initialized for Android communication\n");
    } else {
        rt_kprintf("Failed to find UART device\n");
    }
}

/* Send command to Android app via UART */
static void send_to_android(const char *command)
{
    if (uart_device != RT_NULL) {
        rt_device_write(uart_device, 0, command, rt_strlen(command));
        rt_device_write(uart_device, 0, "\n", 1);  // Add newline
        rt_kprintf("Sent to Android: %s\n", command);
    }
}

/* Updated button event handler */
static void btn_event_handler(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    
    if (code == LV_EVENT_CLICKED) {
        lv_obj_t *btn = lv_event_get_target(e);
        const char *btn_text = (const char *)lv_obj_get_user_data(btn);
        
        if (btn_text) {
            rt_kprintf("Button pressed: %s\n", btn_text);
            
            // Map button text to command and send to Android
            if (rt_strcmp(btn_text, LV_SYMBOL_VOLUME_MAX) == 0) {
                send_to_android("VOLUME_UP");
            } else if (rt_strcmp(btn_text, LV_SYMBOL_VOLUME_MID) == 0) {
                send_to_android("VOLUME_DOWN");
            } else if (rt_strcmp(btn_text, LV_SYMBOL_MUTE) == 0) {
                send_to_android("MUTE");
            } else if (rt_strcmp(btn_text, "⯅") == 0) {
                send_to_android("UP");
            } else if (rt_strcmp(btn_text, "⯆") == 0) {
                send_to_android("DOWN");
            } else if (rt_strcmp(btn_text, "⯇") == 0) {
                send_to_android("LEFT");
            } else if (rt_strcmp(btn_text, "⯈") == 0) {
                send_to_android("RIGHT");
            } else if (rt_strcmp(btn_text, "OK") == 0) {
                send_to_android("OK");
            } else if (rt_strcmp(btn_text, "POWER") == 0) {
                send_to_android("POWER");
            } else if (rt_strcmp(btn_text, "BACK") == 0) {
                send_to_android("BACK");
            } else {
                // For app names and other buttons
                send_to_android(btn_text);
            }
            
            // Keep existing screen switching logic
            if (rt_strcmp(btn_text, "\xEF\x80\x9C") == 0) {
                show_screen(screen_apps);
            } else if (rt_strcmp(btn_text, "\xEF\x83\x89") == 0) {
                show_screen(screen_remotes);
            } else if (rt_strcmp(btn_text, "BACK") == 0) {
                show_screen(screen_main);
            }
        }
    }
}

/* In main() function, add UART initialization */
int main(void)
{
    rt_err_t ret = RT_EOK;
    rt_uint32_t ms;

    /* init littlevGL */
    ret = littlevgl2rtt_init("lcd");
    if (ret != RT_EOK)
    {
        return ret;
    }
    
    /* Initialize UART for Android communication */
    init_uart_for_android();
    
    /* CRITICAL: Initialize LVGL data pool */
    lv_ex_data_pool_init();
    
    /* Create the TV remote UI */
    create_remote_ui();

    while (1)
    {
        ms = lv_task_handler();
        rt_thread_mdelay(ms);
    }
    return RT_EOK;
}
```

## Hardware Connection

### UART Connection
1. Connect the Sifli watch UART TX pin to Android device RX
2. Connect the Sifli watch UART RX pin to Android device TX (for future bidirectional communication)
3. Connect GND between devices
4. Ensure voltage levels are compatible (3.3V or 5V depending on devices)

### USB-Serial Adapter
If using a USB-Serial adapter:
1. Connect adapter to Android via OTG cable
2. Configure adapter baud rate: **115200**
3. Data bits: 8, Stop bits: 1, Parity: None

## Configuration

### Update USB Device Filter
Edit `app/src/main/res/xml/device_filter.xml` with your actual USB device VID/PID:

```xml
<!-- Add your Sifli watch's VID/PID -->
<usb-device vendor-id="XXXX" product-id="XXXX" />
```

To find your device VID/PID:
1. Connect device to computer
2. On Windows: Device Manager → USB Controllers
3. On Linux: `lsusb` command
4. On Android: Use a USB device info app

### Baud Rate
Default: **115200**

To change, modify `WatchCommunicationService.kt`:
```kotlin
companion object {
    private const val BAUD_RATE = 115200  // Change here
}
```

And in watch code:
```c
// Configure UART baud rate in your UART initialization
```

## Testing

### 1. Test UART Communication
```c
// In watch code, add test function
void test_uart(void)
{
    send_to_android("POWER");
    rt_thread_mdelay(1000);
    send_to_android("VOLUME_UP");
}
```

### 2. Monitor Android Logs
```bash
adb logcat | grep "WatchComm\|WatchController"
```

Expected output:
```
D/WatchCommService: Received from watch: POWER
D/WatchControllerBridge: Executing watch command: POWER
```

### 3. Test Commands
From watch, press buttons in sequence:
1. Power button → TV should turn on/off
2. Volume buttons → Volume should change
3. Navigation buttons → TV menu should navigate
4. App buttons → Apps should launch

## Troubleshooting

### No USB Device Found
- Check USB permissions
- Verify USB device is connected
- Check `device_filter.xml` has correct VID/PID
- Try different USB cable/OTG adapter

### Commands Not Working
- Check baud rate matches on both sides
- Verify UART TX/RX are not swapped
- Check GND connection
- Monitor logs for parsing errors

### TV Not Responding
- Ensure TV is paired with Android app first
- Check TV is connected to same network
- Verify TV is powered on
- Test commands manually from app first

## Future Enhancements

### Bidirectional Communication
- Send TV status back to watch (volume level, current app, etc.)
- Display notifications on watch
- Battery status synchronization

### Configuration UI
- Add settings screen in Android app to configure watch
- Adjust sensitivity and button mappings
- Custom command sequences

### Multiple Remotes
- Quick switching between multiple TVs from watch
- Profile management

## Files Modified/Created

### New Files
- `app/src/main/java/com/github/heroslender/lgtvcontroller/watch/WatchCommand.kt`
- `app/src/main/java/com/github/heroslender/lgtvcontroller/watch/WatchControllerBridge.kt`
- `app/src/main/java/com/github/heroslender/lgtvcontroller/watch/WatchCommunicationService.kt`
- `app/src/main/res/xml/device_filter.xml`
- `WATCH_INTEGRATION.md` (this file)

### Modified Files
- `app/src/main/AndroidManifest.xml` - Added permissions and service
- `app/src/main/java/com/github/heroslender/lgtvcontroller/MainActivity.kt` - Service lifecycle
- `app/build.gradle.kts` - USB serial library dependency

### Watch Files to Modify
- `smartRemote/src/main.c` - Add UART commands to button handlers

## Support

For issues or questions:
1. Check logs: `adb logcat | grep Watch`
2. Verify hardware connections
3. Test with USB serial terminal first
4. Review command protocol above

## License

Same as parent project (LG TV Controller)
