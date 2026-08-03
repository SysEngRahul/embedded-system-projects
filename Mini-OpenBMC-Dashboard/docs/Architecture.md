# Architecture

## Objective

Collect software, inventory and sensor information from OpenBMC through D-Bus and present it in a single dashboard.

---

## Workflow

```text
Program Starts
      │
      ▼
Connect to System D-Bus
      │
      ▼
Query ObjectMapper
      │
      ▼
Discover Software Objects
      │
      ▼
Discover Inventory Objects
      │
      ▼
Discover Sensor Objects
      │
      ▼
Read Sensor Properties
      │
      ▼
Generate Dashboard
```

---

## D-Bus Communication Flow

```text
Dashboard

↓

ObjectMapper

↓

GetSubTreePaths()

↓

GetObject()

↓

Properties.Get()

↓

Console Output
```

---

## Important APIs

- GetSubTreePaths()
- GetObject()
- org.freedesktop.DBus.Properties.Get()

---

## Major Components

- ObjectMapper
- Inventory Manager
- Sensor Services
- Software Manager
