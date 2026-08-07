# Interview Notes

## Explain the Project

This project is a multi-sensor embedded data logger built on the Raspberry Pi Pico W. It periodically collects data from environmental and motion sensors, timestamps the readings using an RTC, displays the information on an OLED, and stores the results on external storage.

---

## Why Multiple Sensors?

To demonstrate integration of multiple peripherals using different communication interfaces.

---

## Why DS3231?

Provides accurate real-time timestamps independent of power cycles.

---

## Why SSD1306?

Allows local monitoring without requiring a serial terminal.

---

## Why ADS1115?

Provides higher resolution ADC measurements than the Pico's internal ADC.

---

## Why ADXL345?

Captures motion and acceleration data for monitoring applications.

---

## Skills Demonstrated

- Embedded C
- Sensor Driver Development
- I2C Protocol
- SPI Communication
- GPIO Programming
- Modular Firmware Design
