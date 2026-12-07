# ICCM Architecture (summary)

See the project README for the full system diagram. In one line: sensors
(I2C + one GPIO) feed a C++17 application on the BeagleBone Black that
calibrates, evaluates thresholds, drives local OLED + CSV logging, and
publishes telemetry/alarms over MQTT to a Mosquitto broker -- while
continuing local monitoring and logging if the network or broker is down.

Module ownership:
- `drivers/*`      -- register-level access only, no knowledge of MQTT/alarms
- `core/*`         -- calibration, threshold evaluation, alarm debouncing, CSV log
- `communication/*`-- MQTT transport + JSON encode/decode
- `application/*`  -- wiring everything together and the main sample loop
