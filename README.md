# Embedded Systems Projects Portfolio

A collection of embedded firmware and embedded Linux projects developed using Embedded C, Modern C++, and Linux.

## Projects

### 1. Industrial CAN Diagnostics & Control Node

**Platform:** Raspberry Pi Pico 2 (RP2350)  
**Language:** Embedded C  
**Protocols:** CAN 2.0A, SPI

- MCP2515 register-level driver implementation.
- CAN heartbeat, telemetry, diagnostics, and control messaging.
- Fault management, watchdog monitoring, and bus-off recovery.
- Host-side unit testing with mocked hardware interfaces.

[View Project](./Industrial-CAN-Diagnostics-Control-Node/)

### 2. IoT Industrial Condition & Calibration Monitor (ICCM)

**Platform:** BeagleBone Black  
**Language:** C++17, Embedded Linux  
**Protocols:** I2C, MQTT, TCP/IP

- Multi-sensor industrial condition monitoring.
- ADXL345, ADS1115, DS3231, SSD1306, and DHT11 integration.
- Sensor calibration, condition analysis, and threshold-based alarms.
- Local CSV logging and MQTT telemetry.
- Web-based monitoring dashboard and systemd integration.

[View Project](./IoT-Industrial-Condition-Calibration-Monitor/)

### 3. Wearable Health Monitoring System

[View Project](./Wearable-Health-Monitoring-System/)

### 4. Multi-Sensor Data Acquisition & Logging System

[View Project](./Multi-Sensor-Data-Acquisition-Logging-System/)

## Technologies

- **Languages:** C, Embedded C, C++17
- **Platforms:** Raspberry Pi Pico 2, BeagleBone Black
- **Protocols:** CAN, SPI, I2C, UART, MQTT, TCP/IP
- **Tools:** Linux, GCC, CMake, Git, CTest, Mosquitto
