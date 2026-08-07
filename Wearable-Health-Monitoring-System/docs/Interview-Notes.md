# Interview Notes

## Explain the Project

This project implements a wearable health monitoring system using the Raspberry Pi Pico and MAX30100 pulse oximeter. It acquires IR and Red LED sensor data over I2C, processes the samples to estimate heart rate and SpO₂, and displays the results through UART.

---

## Responsibilities

- Implemented I2C communication with MAX30100
- Configured sensor operating modes
- Developed heart rate detection logic
- Implemented SpO₂ estimation algorithm
- Tested firmware using Pico SDK

---

## Interview Questions

### Why MAX30100?

It integrates IR and Red LEDs with a photodetector for heart rate and oxygen saturation measurement.

### Why I2C?

The MAX30100 communicates using the I2C protocol.

### How is BPM calculated?

By detecting peaks in the IR waveform and measuring the time interval between consecutive heartbeats.

### How is SpO₂ estimated?

Using the ratio of AC and DC components of the Red and IR signals.

### Why Moving Average?

To smooth fluctuations and reduce measurement noise.
