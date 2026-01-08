# VescBigDash

A real-time telemetry dashboard for VESC motor controllers, built for the Waveshare ESP32-S3-Touch-LCD-4.3 display. Connects to your VESC via Bluetooth Low Energy and provides both an on-device touchscreen UI and a web-based dashboard accessible over WiFi.

![License](https://img.shields.io/badge/license-MIT-blue.svg)
![Platform](https://img.shields.io/badge/platform-ESP32--S3-orange.svg)
![Framework](https://img.shields.io/badge/framework-Arduino-teal.svg)

## Features

- **4.3" Touchscreen Display** - Beautiful LVGL-based UI optimized for 800x480 resolution
- **Bluetooth Low Energy** - Connects to VESC via Nordic UART Service (NUS)
- **Web Dashboard** - Real-time telemetry viewable from any browser on your network
- **WebSocket Updates** - Live data streaming at 10Hz to web clients
- **Auto-Reconnect** - Remembers and reconnects to your last VESC automatically
- **Dual WiFi Mode** - Connects to known networks or creates its own access point

### Telemetry Data

- Battery voltage and estimated percentage
- Motor and battery current (with peak tracking)
- Power consumption (Watts)
- ERPM (electrical RPM)
- FET and motor temperatures
- Duty cycle
- mAh and Wh consumed
- PPM/ADC throttle input values
- Fault detection and display

### Web Interface

- Real-time metrics dashboard
- Interactive charts (ERPM, current, voltage) via µPlot
- VESC configuration reading/writing (motor and app config)
- CSV data export
- Temperature warnings

## Hardware Requirements

- **Display**: [Waveshare ESP32-S3-Touch-LCD-4.3](https://www.waveshare.com/esp32-s3-touch-lcd-4.3.htm) (ESP32-S3-N16R8)
- **VESC**: Any VESC with Bluetooth module (tested with VESC 6, Flipsky, etc.)

## Architecture

The firmware uses a dual-core architecture for smooth performance:

| Core | Tasks |
|------|-------|
| **Core 0** | Application logic, BLE (NimBLE), WiFi, Web Server |
| **Core 1** | LVGL display rendering (dedicated for smooth UI) |

## Getting Started

### Prerequisites

- [PlatformIO](https://platformio.org/) (VS Code extension or CLI)
- USB-C cable for flashing

### Installation

1. Clone the repository:
   ```bash
   git clone https://github.com/yourusername/VescBigDash.git
   cd VescBigDash
   ```

2. Configure WiFi networks in `src/wifi_manager.cpp`:
   ```cpp
   const WiFiNetwork KNOWN_NETWORKS[] = {
       {"YourNetworkSSID", "YourPassword"},
       {"AnotherNetwork", "AnotherPassword"}
   };
   ```

3. Build and upload:
   ```bash
   pio run -t upload
   ```

4. Monitor serial output (optional):
   ```bash
   pio device monitor
   ```

### First Boot

1. Power on the display - you'll see the boot screen with initialization progress
2. If no known WiFi network is found, the device creates an access point:
   - **SSID**: `VESC-Dashboard-XXXX`
   - **Password**: `vescdash123`
3. The device scans for nearby VESC Bluetooth devices
4. Select your VESC from the list to connect
5. The dashboard will display real-time telemetry

### Web Dashboard Access

Once connected to WiFi (or the device's AP), open a browser and navigate to the IP address shown on the display's status bar.

## Configuration

Key settings can be found in `src/config.h`:

| Setting | Default | Description |
|---------|---------|-------------|
| `VESC_DATA_REFRESH_MS` | 100 | Telemetry polling interval (ms) |
| `BLE_SCAN_TIME_SECONDS` | 5 | BLE scan duration |
| `AP_PASSWORD` | `vescdash123` | Access point password |
| `FET_TEMP_WARNING_C` | 80°C | FET temperature warning threshold |
| `MOTOR_TEMP_WARNING_C` | 100°C | Motor temperature warning threshold |

## Project Structure

```
VescBigDash/
├── src/
│   ├── main.cpp           # Application entry point and state machine
│   ├── ble_vesc.*         # BLE connection and VESC communication
│   ├── vesc_protocol.*    # VESC UART packet encoding/decoding
│   ├── wifi_manager.*     # WiFi connection and AP management
│   ├── web_server.*       # HTTP server and WebSocket handling
│   ├── storage.*          # NVS persistent storage
│   ├── ui_dashboard.*     # Main dashboard screen
│   ├── ui_screens.*       # Screen management (boot, device select, etc.)
│   └── ui_styles.*        # LVGL styling and theming
├── data/                  # Web dashboard files (HTML, CSS, JS)
├── Docs/Arduino/          # Hardware documentation and examples
└── platformio.ini         # Build configuration
```

## Dependencies

Managed automatically by PlatformIO:

- [ESPAsyncWebServer](https://github.com/mathieucarbou/ESPAsyncWebServer) - Async HTTP/WebSocket server
- [ArduinoJson](https://arduinojson.org/) - JSON serialization
- [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino) - Lightweight BLE stack
- [LVGL](https://lvgl.io/) - Graphics library (v8)
- [ESP32_Display_Panel](https://github.com/esp-arduino-libs/ESP32_Display_Panel) - Display driver

## Troubleshooting

**VESC not appearing in scan results**
- Ensure your VESC Bluetooth module is powered and not connected to another device
- Check that the VESC is configured for UART over Bluetooth

**Connection drops frequently**
- Move closer to the VESC or check for interference
- The device will automatically attempt to reconnect

**Web dashboard not loading**
- Verify you're connected to the same network as the device
- Check the IP address displayed on the touchscreen status bar

## License

MIT License - see [LICENSE](LICENSE) for details.

## Acknowledgments

- [Benjamin Vedder](https://vesc-project.com/) for the VESC project
- [LVGL](https://lvgl.io/) team for the graphics library
- [Waveshare](https://www.waveshare.com/) for the excellent ESP32-S3 display
