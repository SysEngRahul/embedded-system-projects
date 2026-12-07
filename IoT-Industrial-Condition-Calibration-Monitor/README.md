# ICCM -- IoT Industrial Condition & Calibration Monitor

Edge condition-monitoring node on BeagleBone Black: C++17, I2C sensors
(ADXL345, ADS1115, DS3231, SSD1306), a single-wire DHT11, MQTT telemetry via
Eclipse Mosquitto, local calibration/threshold/alarm logic, local CSV
logging, and an OLED status display.

```
Sensors (I2C + GPIO) -> BeagleBone Black (C++17) -> MQTT -> Mosquitto -> Dashboard
```

Local safety/diagnostics (calibration, threshold checks, alarms, CSV
logging, OLED) run entirely on-device and do not depend on network or
broker availability; MQTT publishing resumes automatically on reconnect.

## Directory layout
```
iccm/
├── CMakeLists.txt
├── config/iccm.conf        # thresholds, calibration, MQTT settings
├── include/, src/          # drivers/ core/ communication/ application/
├── systemd/iccm.service
├── scripts/                # setup_bbb.sh, setup_mqtt.sh, test_mqtt.sh
├── dashboard/               # static MQTT-over-WebSockets dashboard
├── docs/                    # HARDWARE.md, MQTT_PROTOCOL.md, TEST_PLAN.md
└── tests/                   # hardware-free unit tests
```

## Build (on the BBB, or any Linux box with the same dev packages)
```bash
./scripts/setup_bbb.sh                 # installs toolchain + libmosquitto/libgpiod
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

## Run
```bash
./build/iccm config/iccm.conf
```

## Install as a systemd service
```bash
sudo cp build/iccm /usr/local/bin/iccm
sudo cp config/iccm.conf /etc/iccm/iccm.conf
sudo cp systemd/iccm.service /etc/systemd/system/
sudo systemctl daemon-reload
sudo systemctl enable --now iccm
journalctl -u iccm -f
```

## Broker
```bash
./scripts/setup_mqtt.sh                # on the broker host (laptop or BBB)
./scripts/test_mqtt.sh <broker-host>   # mosquitto_sub -t 'iccm/#' -v
```

## Hardware wiring, MQTT topic schema, and test matrix
See `docs/HARDWARE.md`, `docs/MQTT_PROTOCOL.md`, and `docs/TEST_PLAN.md`.

## Config
All thresholds and calibration coefficients live in `config/iccm.conf` --
no recompilation needed to retune the system:
```ini
[vibration]
peak_limit_g=1.50

[voltage]
minimum_v=1.00
maximum_v=4.50

[temperature]
maximum_c=50.0
```
