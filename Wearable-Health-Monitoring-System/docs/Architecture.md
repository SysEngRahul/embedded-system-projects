# Architecture

## Objective

Acquire pulse sensor data using the MAX30100 over I2C, process the signal to estimate Heart Rate (BPM) and SpO₂, and display the results through UART.

---

## System Architecture

```
           MAX30100 Sensor
                  │
                  │ I2C
                  ▼
        Raspberry Pi Pico
                  │
        Signal Processing
        ├── BPM Detection
        ├── SpO₂ Estimation
        └── IR Monitoring
                  │
                  ▼
            UART Terminal
```

---

## Software Flow

```
Initialize Pico

↓

Initialize I2C

↓

Configure MAX30100

↓

Read FIFO Data

↓

Extract IR & RED Samples

↓

Heart Rate Detection

↓

SpO₂ Calculation

↓

Display Results

↓

Repeat
```
