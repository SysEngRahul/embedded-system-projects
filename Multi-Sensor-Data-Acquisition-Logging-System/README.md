# Multi Sensor Data Logger

A Raspberry Pi Pico W based embedded data acquisition system that interfaces with multiple sensors over I2C, OneWire, and GPIO. The firmware periodically collects environmental and motion data, displays it on an OLED, timestamps it using an RTC, and stores it on an SD card.

---

## Features

- Reads temperature and humidity using DHT11
- Reads 3-axis acceleration using ADXL345
- Reads gas concentration using ADS1115 ADC
- Reads date and time using DS3231 RTC
- Displays sensor data on SSD1306 OLED
- Logs sensor data to SD card
- Modular driver architecture
- Built using Raspberry Pi Pico SDK

---

## Hardware

- Raspberry Pi Pico W
- DHT11
- ADXL345
- ADS1115
- DS3231 RTC
- SSD1306 OLED
- MicroSD Card Module

---

## Technologies

- Embedded C
- Raspberry Pi Pico SDK
- I2C
- GPIO
- SPI
- FAT File System
- CMake

---

## Project Structure

```text
Multi-Sensor-Data-Logger

├── src
│   ├── main.c
│   ├── adxl345.c
│   ├── ads1115.c
│   ├── ds3231.c
│   ├── dht11.c
│   ├── ssd1306.c
│   └── w25qxx.c
│
├── docs
│   ├── Architecture.md
│   └── Interview-Notes.md
│
├── images
│
├── output
│   └── sample_output.txt
│
├── README.md
└── Makefile
```

---

## System Architecture

```text
          Sensors
 ┌──────────────────────────┐
 │ DHT11                    │
 │ ADXL345                  │
 │ ADS1115                  │
 │ DS3231 RTC               │
 └──────────────┬───────────┘
                │
                ▼
        Raspberry Pi Pico W
                │
     ┌──────────┴───────────┐
     │                      │
     ▼                      ▼
 SSD1306 OLED          SD Card Storage
```

---

## Skills Demonstrated

- Embedded C
- Driver Development
- I2C Communication
- GPIO Programming
- Embedded Data Logging
- Sensor Integration
- Modular Firmware Design

---

## Future Improvements

- Wi-Fi data upload
- MQTT support
- BLE monitoring
- Sensor calibration
- Cloud dashboard
