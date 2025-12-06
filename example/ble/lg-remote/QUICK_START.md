# Watch to TV Control - Quick Start Guide

## Step 1: Update Android App

The Android app has been updated with watch integration. Build and install:

```bash
cd lg-remote
./gradlew assembleDebug
adb install app/build/outputs/apk/debug/app-debug.apk
```

## Step 2: Update Watch Firmware

### Apply UART Integration to Watch Code

1. Open `smartRemote/src/main.c`
2. Add the UART initialization and send functions from `smartRemote/src/main_uart_integration.c`
3. Key changes:
   - Add `uart_device` global variable
   - Add `init_uart_for_android()` function
   - Add `send_to_android()` function
   - Update `btn_event_handler()` to send UART commands
   - Call `init_uart_for_android()` in `main()`

### Configure UART Device Name

Find your UART device name:
```bash
# In RT-Thread console:
list_device
```

Look for UART devices like:
- `uart1`
- `uart2`
- `lpuart1`

Update this line in `init_uart_for_android()`:
```c
uart_device = rt_device_find("uart1");  // Change to your UART
```

### Build and Flash Watch Firmware

```bash
cd smartRemote/project
scons --board=eh-lb563  # or your board name
cd build_eh-lb563
./download.bat  # or uart_download.bat for UART flashing
```

## Step 3: Hardware Connection

### Option A: Direct UART Connection
If your Android device has exposed UART pins:

```
Watch UART TX  →  Android RX
Watch UART RX  →  Android TX (optional, for bidirectional)
Watch GND      →  Android GND
```

### Option B: USB-Serial Adapter (Recommended)

```
Watch UART TX  →  USB Adapter RX
Watch UART RX  →  USB Adapter TX
Watch GND      →  USB Adapter GND
USB Adapter    →  Android Phone (via OTG cable)
```

**Recommended adapters:**
- FTDI FT232RL
- CP2102
- CH340G

## Step 4: Configure USB Device

### Find Your USB Device ID

1. Connect USB adapter to computer
2. Find VID (Vendor ID) and PID (Product ID):

**Windows:**
```
Device Manager → Ports (COM & LPT) → Right-click adapter → Properties → Details → Hardware Ids
```

**Linux:**
```bash
lsusb
# Example output: Bus 001 Device 005: ID 0403:6001 FTDI
# VID=0403 (1027 decimal), PID=6001 (24577 decimal)
```

### Update Device Filter

Edit `app/src/main/res/xml/device_filter.xml`:

```xml
<!-- For FTDI FT232 -->
<usb-device vendor-id="1027" product-id="24577" />

<!-- For CH340 -->
<usb-device vendor-id="6790" product-id="29987" />

<!-- For CP2102 -->
<usb-device vendor-id="4292" product-id="60000" />

<!-- Add your device here if different -->
<usb-device vendor-id="YOUR_VID" product-id="YOUR_PID" />
```

Rebuild app:
```bash
./gradlew assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

## Step 5: Test Connection

### On Watch
After firmware boots, check console:
```
UART initialized for Android communication
```

Press a button, should see:
```
Remote: VOLUME_UP pressed
Sent to Android: VOLUME_UP
```

### On Android
Connect watch via USB OTG and monitor logs:

```bash
adb logcat | grep -E "WatchComm|WatchController"
```

Expected output:
```
D/WatchCommService: Connected to watch via UART
D/WatchCommService: Received from watch: VOLUME_UP
D/WatchControllerBridge: Executing watch command: VOLUME_UP
```

## Step 6: Pair and Control TV

1. **Open Android App** on your phone
2. **Search for TVs** - App will discover LG TVs on your network
3. **Pair TV** - Follow pairing instructions (PIN may appear on TV)
4. **Press Watch Buttons** - They should now control the TV!

## Common Commands from Watch

| Watch Button | Command Sent | TV Action |
|--------------|--------------|-----------|
| Volume Up | `VOLUME_UP` | Increase volume |
| Volume Down | `VOLUME_DOWN` | Decrease volume |
| Mute | `MUTE` | Toggle mute |
| D-Pad Up | `UP` | Navigate up |
| D-Pad Down | `DOWN` | Navigate down |
| D-Pad Left | `LEFT` | Navigate left |
| D-Pad Right | `RIGHT` | Navigate right |
| OK | `OK` | Confirm |
| Power | `POWER` | Turn TV on/off |
| Apps | `MENU` | Open menu |
| Netflix | `NETFLIX` | Launch Netflix |
| YouTube | `YOUTUBE` | Launch YouTube |

## Troubleshooting

### Watch Not Sending Commands
```bash
# Check UART initialization in watch console
# Should see: "UART initialized for Android communication"

# Try manual test in watch console:
send_to_android("POWER")
```

### Android Not Receiving
```bash
# Check if USB device is detected
adb shell "ls /dev/tty*"

# Check app logs
adb logcat | grep Watch

# Verify USB permissions
adb logcat | grep -i usb
```

### TV Not Responding
1. Ensure TV is powered on
2. Check TV and phone are on same WiFi network
3. Test control from app UI first (not watch)
4. Check TV is paired in app settings

### Wrong Commands Sent
- Verify UART baud rate: 115200
- Check TX/RX wiring (not swapped)
- Ensure newline terminator is sent (`\n`)

## Advanced Configuration

### Change Baud Rate
If 115200 doesn't work, try 9600:

**Watch (`main.c`):**
```c
struct serial_configure config = RT_SERIAL_CONFIG_DEFAULT;
config.baud_rate = BAUD_RATE_9600;
rt_device_control(uart_device, RT_DEVICE_CTRL_CONFIG, &config);
```

**Android (`WatchCommunicationService.kt`):**
```kotlin
companion object {
    private const val BAUD_RATE = 9600
}
```

### Custom Button Mapping
Edit button mappings in `main_uart_integration.c`:

```c
else if (rt_strcmp(btn_text, "YOUR_BUTTON") == 0) {
    send_to_android("YOUR_COMMAND");
}
```

### Test Without Hardware
For testing Android app without physical watch:

```bash
# Use ADB to simulate UART input
adb shell
echo "POWER" > /dev/ttyUSB0
echo "VOLUME_UP" > /dev/ttyUSB0
```

## Next Steps

- ✅ Watch buttons control TV
- 📱 Add status feedback to watch display
- 🔋 Implement battery monitoring
- 🎨 Customize UI themes
- 📡 Add Bluetooth alternative to UART
- 🔊 Add voice control via watch mic

## Support

Check the detailed integration guide: [WATCH_INTEGRATION.md](WATCH_INTEGRATION.md)

Log files locations:
- Watch: RT-Thread console output
- Android: `adb logcat | grep Watch`
