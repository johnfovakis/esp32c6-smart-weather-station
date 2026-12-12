# ESP32-C6 Smart Weather Station

A smart weather station built with **ESP-IDF v6.1.1** for the **Waveshare ESP32-C6-Zero** development board. It reads temperature and humidity from a DHT22 sensor, displays live metrics and network status on a 1.5" SSD1327 SPI OLED, indicates temperature ranges on an 8-LED WS2812 RGB bar, and hosts a live auto-refreshing web dashboard over Wi-Fi.

## Features

- **DHT22 (AM2302) Sensor**: Reads temperature (°C) and humidity (%) every 2.5 seconds in a dedicated FreeRTOS task with microsecond timing and 40-bit checksum verification.
- **Waveshare 1.5" OLED (SSD1327, 128×128, 4-wire SPI)**: Displays live temperature, humidity, and the device's IP address (or `"Wi-Fi connecting..."`).
- **8-Bit WS2812 RGB LED Bar (RMT Driver)**: Driven at ~20% brightness for safe power draw:
  - `< 20°C`: Blue
  - `20°C – 26°C`: Green
  - `> 26°C`: Red
  - Number of lit LEDs (1–8) scales proportionally with temperature.
- **Wi-Fi (STA) & HTTP Web Server**: Serves a responsive web UI at `/` that polls `/api/data` (JSON) every 3 seconds for live updates.
- **USB Serial/JTAG Console**: Configured via `sdkconfig.defaults` (`CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y`).

## Hardware Pinout

| Peripheral | Signal | ESP32-C6 GPIO |
| :--- | :--- | :--- |
| **DHT22 (AM2302)** | DATA | GPIO 4 |
| **SSD1327 1.5" OLED** | CS | GPIO 0 |
| **SSD1327 1.5" OLED** | SCLK (CLK) | GPIO 1 |
| **SSD1327 1.5" OLED** | MOSI (DIN) | GPIO 2 |
| **SSD1327 1.5" OLED** | DC | GPIO 3 |
| **SSD1327 1.5" OLED** | RST | GPIO 5 |
| **WS2812 8-LED Bar** | DIN | GPIO 14 |

## Configuration (`.env`)

Wi-Fi credentials are loaded from a local `.env` file at build time and are excluded from Git via `.gitignore`.

1. Copy the example environment file:
   ```bash
   cp .env.example .env
   ```
2. Edit `.env` with your Wi-Fi credentials:
   ```env
   WIFI_SSID=your_wifi_ssid
   WIFI_PASS=your_wifi_password
   ```

## Build & Flash

Make sure **ESP-IDF v6.1.1** is activated in your terminal, then run:

```bash
idf.py set-target esp32c6
idf.py build
idf.py -p COMx flash monitor
```

*(Replace `COMx` with your ESP32-C6-Zero serial port, e.g. `COM3` on Windows or `/dev/ttyACM0` on Linux.)*

## API Endpoint

- `GET /` — Live web dashboard (auto-refreshes every 3 seconds)
- `GET /api/data` — Returns JSON:
  ```json
  {
    "temperature": 24.5,
    "humidity": 52.3,
    "valid": true
  }
  ```

## Project Structure

```text
esp32c6_weather_station/
├── .env.example          # Template for Wi-Fi credentials
├── .gitignore            # Ignores .env, build/, sdkconfig, etc.
├── CMakeLists.txt        # Root ESP-IDF CMake configuration
├── sdkconfig.defaults    # Default target (esp32c6) and USB Serial/JTAG console
├── README.md             # Project documentation
└── main/
    ├── CMakeLists.txt    # Component registration & .env loader
    ├── main.c            # Application entry point & FreeRTOS tasks
    ├── dht22.c / .h      # DHT22 1-wire driver
    ├── ssd1327.c / .h    # SSD1327 128x128 SPI OLED driver
    ├── ws2812.c / .h     # WS2812 RMT LED bar driver
    └── wifi_http.c / .h  # Wi-Fi STA & esp_http_server implementation
```
