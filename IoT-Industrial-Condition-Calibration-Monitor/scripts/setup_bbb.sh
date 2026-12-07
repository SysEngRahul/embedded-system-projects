#!/usr/bin/env bash
# Prepares a fresh BeagleBone Black (Debian) for building/running ICCM.
set -euo pipefail

echo "== ICCM: BeagleBone Black setup =="

sudo apt-get update
sudo apt-get install -y \
    build-essential \
    cmake \
    git \
    gdb \
    valgrind \
    cppcheck \
    pkg-config \
    i2c-tools \
    libmosquitto-dev \
    mosquitto-clients \
    libgpiod-dev \
    gpiod

echo "== Enabling I2C2 (P9_19/P9_20) =="
# On modern BeagleBoard.org Debian images, I2C2 is typically already enabled
# via the default device tree overlay. Verify with:
#   ls /dev/i2c-*
# If /dev/i2c-2 is missing, enable the BB-I2C2 overlay via /boot/uEnv.txt
# (uncomment the appropriate cape overlay line for your image) and reboot.
ls /dev/i2c-* || echo "WARNING: no /dev/i2c-* devices found -- check uEnv.txt overlays"

echo "== Scanning I2C2 bus for expected addresses (3C, 48, 53, 68) =="
i2cdetect -y 2 || true

echo "== Creating service user/directories =="
sudo useradd --system --no-create-home --shell /usr/sbin/nologin iccm || true
sudo usermod -aG i2c,gpio iccm || true
sudo mkdir -p /etc/iccm /var/lib/iccm/logs
sudo chown -R iccm:iccm /var/lib/iccm

echo "== Done. Next steps =="
echo "  1. cmake -S . -B build -DCMAKE_BUILD_TYPE=Release"
echo "  2. cmake --build build -j\$(nproc)"
echo "  3. sudo cp build/iccm /usr/local/bin/iccm"
echo "  4. sudo cp config/iccm.conf /etc/iccm/iccm.conf"
echo "  5. sudo cp systemd/iccm.service /etc/systemd/system/"
echo "  6. sudo systemctl daemon-reload && sudo systemctl enable --now iccm"
