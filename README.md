# IoT Smart Home Automation & Environmental Monitoring System (ESP32 + MQTT)

A bidirectional IoT smart home prototype built with an **ESP32** and the **MQTT** protocol over Wi-Fi. When a user sends commands from a mobile or desktop MQTT dashboard, the system fetches on-demand **DHT22** temperature/humidity and **MQ-2** gas readings, displays them live on a **0.96" I2C OLED (SSD1306)** screen, publishes plain-text telemetry to the broker, and remotely controls an **LED** and a **continuous servo-driven fan**.

---

## Features

- **On-Demand Environmental Telemetry:** Sending `READ` to `home/command` reads temperature and humidity (DHT22) plus combustible gas/smoke levels (MQ-2) and publishes a formatted string to `home/environment`.
- **Threshold-Based Gas Alerting:** Compares the 12-bit MQ-2 analog reading (`0–4095`) against a configurable threshold (`1800`) to flag `[OK]` or `[ALERT!]` on both the OLED and MQTT feed.
- **Live OLED Dashboard:** Renders real-time sensor readings, gas safety status, Wi-Fi/MQTT connection messages, and LED/Fan states on a 128×64 I2C SSD1306 display (`0x3C`).
- **Remote LED & Continuous Fan Control:** Independently toggles an LED (`home/led`) and runs a continuous SG90 servo fan (`home/fan`) using non-blocking `millis()` timing so incoming `OFF` commands are processed immediately.
- **Wi-Fi-Safe Analog Sensing:** Routes the MQ-2 analog output to an **ADC1** pin (`GPIO 34`) to prevent hardware conflicts while Wi-Fi is active on the ESP32.
- **Auto-Reconnect with Unique Client ID:** Automatically generates a randomized MQTT client ID (`ESP32_SmartHome_XXXX`) and reconnects automatically if the broker connection drops.

---

## Hardware Required

- **ESP32 Development Board** (30-pin or 38-pin)
- **DHT22** Temperature & Humidity Sensor
- **MQ-2** Gas / Smoke Sensor Module
- **0.96" I2C OLED Display** (SSD1306, 128×64, I2C Address `0x3C`)
- **SG90 Micro Servo Motor** *(fan actuator)*
- **LED + 220Ω Resistor**
- **Solderless Breadboard & Jumper Wires**
- **Micro-USB / USB-C Cable** *(and optional external 5V supply for heavy servo loads)*

---

## Circuit Connections

> **Important:** Keep the MQ-2 analog output on **GPIO 34 (ADC1)**—ESP32 ADC2 pins cannot be used reliably while Wi-Fi is active. If the ESP32 resets when the servo runs, power the servo from an external 5V supply and connect its **GND** to the ESP32 **GND**.

| Component | Component Pin | ESP32 Pin | Notes |
| :--- | :--- | :--- | :--- |
| **DHT22** | DATA | **GPIO 5** | Power with `3.3V` and `GND` |
| **MQ-2 Gas Sensor** | A0 (Analog Out) | **GPIO 34** | ADC1 pin (Wi-Fi safe); power with `5V (VIN)` and `GND` |
| **OLED (SSD1306)** | SDA | **GPIO 21** | Default I2C data pin; power with `3.3V` and `GND` |
| **OLED (SSD1306)** | SCL | **GPIO 22** | Default I2C clock pin |
| **SG90 Servo Motor** | Signal *(Orange / Yellow)* | **GPIO 18** | Red → `5V (VIN)`, Brown/Black → `GND` |
| **LED** | Anode (`+`) | **GPIO 4** | Connect in series with a 220Ω resistor; Cathode (`-`) → `GND` |

---

## MQTT Broker & Dashboard Setup

1. Install any MQTT client app on your phone (e.g., **IoT MQTT Panel**, **MQTT Dash**) or open the HiveMQ public web client.
2. Create a new broker connection using:
   - **Broker / Host:** `mqtt-dashboard.com`
   - **Port:** `1883`
3. Add dashboard controls mapped to the topics below:

| Topic | Direction | Payload | Action |
| :--- | :--- | :--- | :--- |
| `home/command` | Publish *(from app)* | `READ` | Reads DHT22 & MQ-2, updates OLED, and publishes telemetry |
| `home/led` | Publish *(from app)* | `ON` / `OFF` | Turns the LED on/off and updates OLED & MQTT status |
| `home/fan` | Publish *(from app)* | `ON` / `OFF` | Starts/stops continuous servo fan motion |
| `home/environment` | Subscribe *(in app)* | Plain Text | Receives telemetry (e.g., `Temp: 28.5C, Hum: 62.0%, Gas: 412 (OK)`) and status confirmations |

> **Security Note:** Never commit your real Wi-Fi SSID or password to a public repository. Keep placeholder strings in the committed `.ino` file.

---

## Software Setup (Arduino IDE)

1. Install the **ESP32 board package** (by Espressif Systems) via **Boards Manager** using the URL:
   ```text
   [https://espressif.github.io/arduino-esp32/package_esp32_index.json](https://espressif.github.io/arduino-esp32/package_esp32_index.json)
   ```
2. Install the required libraries via **Sketch → Include Library → Manage Libraries**:
   - `PubSubClient` *(by Nick O'Leary)*
   - `DHT sensor library` *(by Adafruit)*
   - `Adafruit SSD1306` & `Adafruit GFX Library`
   - `ESP32Servo` *(by Kevin Harrington)*
3. Open `firmware/ESP32_SmartHome_MQTT/ESP32_SmartHome_MQTT.ino` and replace the placeholder Wi-Fi credentials with your **2.4 GHz** network details:
   ```cpp
   const char* WIFI_SSID     = "YOUR_WIFI_SSID";      // Must be 2.4 GHz Wi-Fi
   const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
   ```
4. Under **Tools**, select:
   - **Board:** `ESP32 Dev Module` *(or your specific ESP32 board)*
   - **Port:** Your ESP32's COM port
5. Click **Upload** to flash the firmware.

---

## Running & Testing the System

1. Open the Arduino IDE **Serial Monitor** and set the baud rate to **115200**.
2. Press the **EN / RST** button on the ESP32 and confirm the OLED and Serial Monitor show `WiFi Connected` followed by `MQTT Connected!`.
3. From your MQTT dashboard:
   - Send `READ` to `home/command` to display live temperature, humidity, and gas readings on both the OLED and `home/environment`.
   - Send `ON` / `OFF` to `home/led` to toggle the LED.
   - Send `ON` / `OFF` to `home/fan` to start or stop the servo fan.

> **Note on Servo Type:** The default firmware sweeps a standard **180° SG90 servo** continuously back and forth. If you use a **360° continuous rotation servo**, remove the sweep block in `loop()` and write `180` for `ON` and `90` for `OFF`.

---

## Troubleshooting

- **OLED screen stays blank:** Verify `SDA` (`GPIO 21`) and `SCL` (`GPIO 22`) wiring and confirm your module's I2C address is `0x3C` (some displays use `0x3D`).
- **`Sensor Error: DHT22 read failed`:** Check the DHT22 `DATA` wire on `GPIO 5` and ensure the sensor is powered with `3.3V` and `GND`.
- **ESP32 resets when the servo turns ON:** The servo is drawing too much current from the USB port. Power the servo from an external 5V supply and tie both `GND` lines together.
- **Servo buzzes at the ends of its sweep:** Narrow the sweep limits in `loop()` from `0`–`180` to `15`–`165` to avoid hitting the internal mechanical stops.
- **Wi-Fi fails to connect:** The ESP32 only supports **2.4 GHz Wi-Fi** (not 5 GHz). Double-check your router/hotspot band and credentials.

---

## License

This project is licensed under the MIT License.
