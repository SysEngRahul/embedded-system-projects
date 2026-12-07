#!/usr/bin/env bash
# Installs and starts an Eclipse Mosquitto broker.
# Run this on whichever machine will act as the IoT backend (e.g. the
# Ubuntu laptop in the reference topology, or the BBB itself for a
# single-box demo).
set -euo pipefail

echo "== Installing Mosquitto broker =="
sudo apt-get update
sudo apt-get install -y mosquitto mosquitto-clients

echo "== Writing a permissive local-network config (demo only) =="
sudo tee /etc/mosquitto/conf.d/iccm.conf > /dev/null <<'CONF'
listener 1883 0.0.0.0
allow_anonymous true
CONF

echo "NOTE: allow_anonymous true is for bench/demo use only. For a real"
echo "deployment, configure mosquitto_passwd-based auth and TLS before"
echo "exposing the broker beyond a trusted local network."

sudo systemctl enable --now mosquitto
sudo systemctl restart mosquitto
sudo systemctl status mosquitto --no-pager || true
