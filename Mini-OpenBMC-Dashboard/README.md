# Mini OpenBMC Dashboard

A lightweight OpenBMC monitoring application written in Modern C++ using the **sdbusplus** library. The application dynamically discovers software images, inventory objects, and sensors through the OpenBMC ObjectMapper and presents a consolidated health dashboard.

---

## Features

- Dynamic discovery of OpenBMC objects using ObjectMapper
- Displays software images
- Displays inventory objects
- Reads live sensor values
- Reads sensor units
- Generic property reader using C++ templates
- Cross-compiled for ARM and tested on OpenBMC QEMU

---

## Technologies

- C++20
- OpenBMC
- sdbusplus
- D-Bus
- ObjectMapper
- ARM Cross Compilation

---

## Project Structure

```
Mini-OpenBMC-Dashboard
│
├── src
│   └── dashboard.cpp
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
└── README.md
```

---

## Architecture

```mermaid
flowchart TD

A[Dashboard Application]

A --> B[sdbusplus]

B --> C[System D-Bus]

C --> D[ObjectMapper]

D --> E[Inventory]

D --> F[Sensors]

D --> G[Software]

E --> H[Dashboard Output]

F --> H

G --> H
```

---

## Build

```bash
arm-linux-gnueabi-g++ \
src/dashboard.cpp \
-o dashboard_arm \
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
scp dashboard_arm root@127.0.0.1:/var/lib/dbus_prog/

chmod +x dashboard_arm

./dashboard_arm
```

---

## Sample Output

```
=========================
OPENBMC DASHBOARD
=========================

Software Images : 6
Inventory Items : 9
Sensors         : 4

=========================
SENSOR SUMMARY
=========================

fan0      -110 RPM
fan1      -110 RPM
fan2      -110 RPM
vbat      1.8765 V
```

---

## Skills Demonstrated

- Dynamic D-Bus Object Discovery
- ObjectMapper
- Properties Interface
- Generic Programming using Templates
- Modern C++
- ARM Cross Compilation
- OpenBMC Service Communication

---

## Future Improvements

- JSON output support
- Ncurses dashboard
- Periodic sensor polling
- Threshold-based alerts
- Redfish integration
