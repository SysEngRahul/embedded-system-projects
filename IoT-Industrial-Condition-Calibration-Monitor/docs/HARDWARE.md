# ICCM Hardware Reference

## BeagleBone Black I2C2 pinout (shared bus)

| BBB pin     | Function |
|-------------|----------|
| P9_19       | I2C2 SCL |
| P9_20       | I2C2 SDA |
| P9_1 / P9_2 | GND      |
| P9_3 / P9_4 | 3.3V     |

All four I2C devices (ADXL345, ADS1115, DS3231, SSD1306) parallel onto this
single bus at their fixed addresses:

| Device  | Address | Purpose               |
|---------|---------|------------------------|
| SSD1306 | 0x3C    | Local HMI (OLED)       |
| ADS1115 | 0x48    | Analog telemetry (ADC) |
| ADXL345 | 0x53    | 3-axis vibration       |
| DS3231  | 0x68    | RTC / timestamp source |

Verify wiring with:
```
i2cdetect -y 2
```
Expected output includes `3c`, `48`, `53`, `68`.

## DHT11 (single-wire, not I2C)

DHT11 uses one dedicated GPIO line, driven via `libgpiod`. Update
`dht11_gpio_chip` / `dht11_gpio_line` in `config/iccm.conf` to match your
wiring -- use `gpioinfo` to find the correct chip/offset for whichever P8/P9
pin you route the DATA line to. A pull-up resistor is required if the DHT11
breakout board does not already include one.

## ADS1115 analog input safety note

Do not feed a raw 4-20 mA industrial loop or any voltage above VDD directly
into an ADS1115 input. For the initial bench prototype, use a safe
low-voltage source (e.g. a potentiometer divider from 3.3V). A genuine
4-20 mA loop needs a precision shunt resistor and input protection ahead of
the ADC.
