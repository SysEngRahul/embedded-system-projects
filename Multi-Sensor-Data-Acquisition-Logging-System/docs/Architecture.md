# Architecture

## Objective

Acquire data from multiple sensors, display the readings locally, and store them persistently on an SD card.

---

## Workflow

```text
Power On
    │
    ▼
Initialize Pico SDK
    │
    ▼
Initialize I2C, SPI and GPIO
    │
    ▼
Initialize Sensors
    │
    ▼
Read RTC Time
    │
    ▼
Read Sensor Values
    │
    ▼
Display on OLED
    │
    ▼
Write Data to SD Card
    │
    ▼
Repeat
```

---

## Sensor Interfaces

| Sensor | Interface |
|---------|-----------|
| ADXL345 | I2C |
| ADS1115 | I2C |
| DS3231 | I2C |
| SSD1306 | I2C |
| DHT11 | GPIO |
| SD Card | SPI |

---

## Software Modules

- main.c
- adxl345.c
- ads1115.c
- ds3231.c
- dht11.c
- ssd1306.c
- w25qxx.c
