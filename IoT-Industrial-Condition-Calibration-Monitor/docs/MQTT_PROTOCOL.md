# ICCM MQTT Protocol

Topics (device_id from `[system] device_id` in iccm.conf, default `bbb-iccm-01`):

| Topic                         | Direction   | QoS | Retained | Purpose               |
|--------------------------------|-------------|-----|----------|------------------------|
| `iccm/<id>/telemetry`          | BBB -> broker | 0   | No       | Periodic sensor sample |
| `iccm/<id>/alarm`               | BBB -> broker | 1   | No       | Alarm raised/cleared   |
| `iccm/<id>/status`               | BBB -> broker | 1   | Yes      | `online` / `offline` (LWT) |
| `iccm/<id>/command`               | broker -> BBB | 1   | No       | Remote commands        |

## Telemetry payload
```json
{
  "device_id": "bbb-iccm-01",
  "timestamp": 1794470142,
  "timestamp_iso": "2026-09-11T10:35:42",
  "accel_x_g": 0.120,
  "accel_y_g": 0.980,
  "accel_z_g": -0.050,
  "vibration_peak_g": 0.980,
  "voltage_v": 3.310,
  "temperature_c": 28.400,
  "humidity_percent": 51.000,
  "alarm": false,
  "alarm_type": "NONE",
  "alarm_severity": "NORMAL",
  "sample_count": 128
}
```

## Alarm payload
```json
{
  "device_id": "bbb-iccm-01",
  "timestamp": 1794470533,
  "timestamp_iso": "2026-09-11T10:42:13",
  "alarm": true,
  "type": "HIGH_VIBRATION",
  "value": 2.140,
  "threshold": 1.500
}
```

## Commands
```json
{"command": "clear_alarm"}
{"command": "sample_now"}
```

## Status / Last Will and Testament

The client connects with an LWT configured on `iccm/<id>/status` (payload
`offline`, QoS 1, retained). If the process dies or the network drops
uncleanly, the broker publishes that LWT on the node's behalf. On a clean
connect/disconnect, the client explicitly publishes `online` / `offline`
itself.
