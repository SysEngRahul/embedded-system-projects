# Inventory & Health Monitor

A phosphor-style hardware inventory and health monitoring application built using Modern C++ and the OpenBMC D-Bus infrastructure. The application dynamically discovers Field Replaceable Units (FRUs), reads inventory properties, evaluates hardware presence, and generates a consolidated health report.

---

## Features

- Dynamic inventory discovery using ObjectMapper
- Reads FRU properties through D-Bus
- Detects hardware presence and absence
- Displays Manufacturer, Model and Pretty Name
- Generates inventory health summary
- Generic templated property reader
- Graceful handling of optional properties
- Cross-compiled for ARM and tested on OpenBMC QEMU

---

## Technologies

- C++20
- OpenBMC
- D-Bus
- sdbusplus
- ObjectMapper
- ARM Cross Compilation

---

## Project Structure

```
Inventory-Health-Monitor
│
├── src
│   └── inventory_health_monitor.cpp
│
├── docs
│   ├── Architecture.md
│   └── Interview-Notes.md
│
├── output
│   └── sample_output.txt
│
├── images
│
├── Makefile
│
└── README.md
```

---

## Architecture

```text
Inventory Health Monitor
          │
          ▼
ObjectMapper
          │
          ▼
Inventory Objects
          │
          ▼
GetObject()
          │
          ▼
Properties.Get()
          │
          ▼
Health Report
```

---

## Build

```bash
make
```

or

```bash
arm-linux-gnueabi-g++ \
src/inventory_health_monitor.cpp \
-o inventory_health_monitor_arm \
-std=c++20 \
-I$HOME/sdbusplus/include \
-L$HOME/arm-sysroot/lib \
-lsdbusplus_arm \
-lsystemd \
-Wl,-rpath,/usr/lib \
-Wl,--dynamic-linker=/lib/ld-linux.so.3
```

---

## Deploy

```bash
scp inventory_health_monitor_arm \
root@127.0.0.1:/var/lib/dbus_prog/

chmod +x inventory_health_monitor_arm

./inventory_health_monitor_arm
```

---

## Skills Demonstrated

- OpenBMC D-Bus Programming
- Inventory Management
- ObjectMapper
- Generic Programming (Templates)
- Exception Handling
- Modern C++
- ARM Cross Compilation

---

## Future Improvements

- Continuous monitoring daemon
- Threshold-based alerts
- Fault LED integration
- phosphor-logging support
- Redfish health mapping
