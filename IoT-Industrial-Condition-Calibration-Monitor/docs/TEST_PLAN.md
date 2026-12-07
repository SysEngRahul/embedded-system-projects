# ICCM Test Plan

| Test                | Expected result            |
|----------------------|------------------------------|
| BBB boot             | ICCM service starts          |
| I2C scan              | 3C, 48, 53, 68 detected      |
| RTC read              | Valid timestamp              |
| ADXL345 stationary    | Stable values                |
| ADXL345 movement      | Values change                |
| ADS1115 known input   | Expected voltage             |
| DHT11                 | Temperature/humidity         |
| OLED                  | Telemetry displayed          |
| Normal conditions     | No alarm                     |
| High vibration        | Alarm raised                 |
| Low voltage            | Alarm raised                 |
| High voltage            | Alarm raised                 |
| High temperature        | Alarm raised                 |
| MQTT connected          | Telemetry published          |
| MQTT disconnected       | Local monitoring continues   |
| MQTT reconnect           | Publishing resumes           |
| Invalid/failed sensor    | Sensor fault reported        |
| Command received          | Command executed             |
| Application restart        | System recovers              |
