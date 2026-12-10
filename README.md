# Automated Multi-Crop Irrigation System (ESP32-CAM)

An embedded, automated multi-crop irrigation controller built on the **ESP32-CAM** (camera module disabled). The system monitors soil moisture, ambient/soil temperature, and rainfall to control a 3.7V submersible water pump via a 5V relay, using crop-specific moisture hysteresis thresholds and a compact **0.91" I2C OLED (`128×32`)** interface.

---

## Features
* **6 Predefined Crop Profiles:** Cycle through **Tomatoes**, **Onions**, **Potatoes**, **Chili/Pepper**, **Lettuce**, and **Cucumbers** using a tactile pushbutton (`GPIO 4`, `INPUT_PULLUP`).
* **Hysteresis Pump Control:** Automatically turns the pump **ON** when soil moisture drops below the active crop's minimum threshold and keeps it **ON** until moisture reaches the crop's target maximum.
* **Rain Override & Bench Simulation:** Immediately halts watering (`Pump: OFF`) when rain is detected. Includes a `USE_SIM_RAIN_SWITCH` flag in firmware for testing with a slide switch (`GPIO 27`) in Wokwi or on the bench before switching to the physical raindrop sensor (`GPIO 15`).
* **0.91" OLED (`128×32`) Telemetry:** Displays a 4-row live dashboard showing the selected crop, temperature (°C), current moisture (`%`), target moisture range (`%`), and pump/rain status.
* **Isolated Load Circuit:** The 3.7V water pump and its dedicated 3.7V battery are switched through the relay's `COM` and `NO` terminals, keeping motor current isolated from the ESP32-CAM logic supply.

---

## Crop Profiles & Moisture Thresholds

| Crop | Min Moisture (Pump ON) | Max Moisture (Pump OFF) |
| :--- | :---: | :---: |
| **Tomatoes** | 45% | 65% |
| **Onions** | 40% | 55% |
| **Potatoes** | 50% | 65% |
| **Chili/Pepper** | 45% | 60% |
| **Lettuce** | 55% | 70% |
| **Cucumbers** | 50% | 70% |

---

## Hardware Components
* **Controller:** ESP32-CAM (camera unused/disabled)
* **Soil & Weather Sensors:**
  * Resistive soil moisture sensor
  * DS18B20 waterproof temperature sensor (uses internal `INPUT_PULLUP` in code; no external 4.7kΩ resistor required for benchtop setup)
  * Raindrop sensor module (plus optional simulation switch on `GPIO 27` for bench/Wokwi testing)
* **User Interface & Controls:**
  * 0.91" I2C OLED display (`128×32`, SSD1306)
  * 1× Tactile pushbutton switch
* **Actuation & Power:**
  * 1-channel 5V relay module (`RELAY_ACTIVE_LOW = true`)
  * 3.7V submersible water pump / motor
  * Dedicated 3.7V battery
* **Programming & Prototyping:**
  * USB-to-TTL programmer module (CP2102 / CH340 / PL2303, set to 3.3V logic) + USB cable
  * 5V power supply (for ESP32-CAM & relay coil)
  * Breadboard and jumper wires

---

## Pinout & Wiring

| Component / Signal | ESP32-CAM Pin | Notes |
| :--- | :--- | :--- |
| **OLED `SDA` / `SCL`** | `GPIO 14` / `GPIO 13` | `VCC` → `3.3V`, `GND` → `GND` (check module pin order: often `GND - VCC - SCL - SDA`) |
| **Soil Moisture (`AO`)** | `GPIO 12` | Analog input calibrated via `ADC_DRY` and `ADC_WET` |
| **DS18B20 (`DQ`)** | `GPIO 2` | 1-Wire bus with internal `INPUT_PULLUP` |
| **Raindrop Sensor** | `GPIO 15` | Active when `USE_SIM_RAIN_SWITCH = false` |
| **Sim Rain Switch (Optional)** | `GPIO 27` | Active `LOW` (`INPUT_PULLUP`) when `USE_SIM_RAIN_SWITCH = true` |
| **Crop Cycle Button** | `GPIO 4` | Wired to `GND` (`INPUT_PULLUP`) |
| **5V Relay (`IN`)** | `GPIO 16` | Relay `VCC` → `5V`, `GND` → common `GND`; pump + 3.7V battery on `COM` / `NO` |
| **UART Flashing (`TXD` / `RXD`)** | `U0R` (`GPIO 3`) / `U0T` (`GPIO 1`) | Jumper `IO0` to `GND` during upload; remove before normal boot |

---

## Setup, Flashing & Calibration

1. **Install Arduino Libraries:**
   * `Adafruit GFX Library`
   * `Adafruit SSD1306`
   * `OneWire`
   * `DallasTemperature`
2. **Flash Firmware (`sketch.ino`):**
   * Set your USB-to-TTL programmer to **3.3V logic**.
   * Cross-wire `TXD → U0R (GPIO 3)` and `RXD → U0T (GPIO 1)`, connect `5V` and `GND`, and jumper `IO0` to `GND`.
   * Press `RST`, upload `sketch.ino` (select **AI Thinker ESP32-CAM**), then remove the `IO0` jumper and press `RST` to boot normally.
3. **Calibrate Soil Moisture (`ADC_DRY` / `ADC_WET`):**
   * Open the Serial Monitor at `115200` baud.
   * Record the raw ADC value (`soilRaw`) in dry soil (`ADC_DRY`) and saturated wet soil (`ADC_WET`).
   * Update both constants in `sketch.ino` and re-upload.
4. **Switch from Simulation to Physical Rain Sensor:**
   * In Wokwi or benchtop testing (using the `GPIO 27` slide switch and a potentiometer on `GPIO 12` to simulate soil moisture), keep `USE_SIM_RAIN_SWITCH = true`.
   * When deploying with the physical raindrop sensor on `GPIO 15`, set `USE_SIM_RAIN_SWITCH = false`.
