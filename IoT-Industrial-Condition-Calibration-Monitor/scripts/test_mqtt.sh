#!/usr/bin/env bash
# Subscribes to every ICCM topic for a given device, for live demo/debugging.
# Usage: ./test_mqtt.sh <broker-host> [device_id]
set -euo pipefail

BROKER="${1:?Usage: $0 <broker-host> [device_id]}"
DEVICE_ID="${2:-bbb-iccm-01}"

echo "Subscribing to iccm/${DEVICE_ID}/# on ${BROKER}:1883 (Ctrl+C to stop)"
mosquitto_sub -h "${BROKER}" -t "iccm/${DEVICE_ID}/#" -v
