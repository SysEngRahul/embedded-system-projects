# Wearable Health Monitoring System

A wearable-style embedded health monitoring system developed using the Raspberry Pi Pico and Embedded C. The system continuously monitors heart rate (BPM), estimates blood oxygen saturation (SpO₂), and displays physiological data in real time.

---

## Features

- Heart Rate (BPM) Measurement using MAX30100
- SpO₂ Estimation
- Infrared Signal Monitoring
- I2C Communication
- Raspberry Pi Pico SDK
- Real-time UART Debug Output
- Modular Embedded C Design

---

## Hardware Used

- Raspberry Pi Pico
- MAX30100 Pulse Oximeter Sensor
- USB UART

---

## Software Stack

- Embedded C
- Pico SDK
- CMake
- I2C Driver
- GPIO
- Timer APIs

---

## Project Structure

```
Wearable-Health-Monitoring-System
│
├── src
│   ├── main.c
│   ├── main_BPM.c
│   ├── main_BPSPO2.c
│   └── main_IR.c
│
├── include
│   ├── max30100.h
│   ├── heart_rate.h
│   ├── spo2.h
│   └── i2c_utils.h
│
├── docs
├── images
├── output
├── CMakeLists.txt
├── Makefile
└── README.md
```

---

## Skills Demonstrated

- Embedded C
- Raspberry Pi Pico
- Sensor Interfacing
- I2C Communication
- Digital Signal Processing
- Heart Rate Detection
- SpO₂ Estimation
- Embedded Firmware Development
