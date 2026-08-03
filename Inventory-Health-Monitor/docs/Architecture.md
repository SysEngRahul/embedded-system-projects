# Architecture

## Objective

Discover all inventory objects published by OpenBMC, inspect their properties, determine hardware presence, and generate a consolidated inventory health report.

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
Discover Inventory Objects
      │
      ▼
Resolve Service Owner
      │
      ▼
Read Inventory Properties
      │
      ▼
Evaluate Hardware Presence
      │
      ▼
Generate Inventory Health Report
```

---

## D-Bus Communication Flow

```text
Inventory Health Monitor
          │
          ▼
ObjectMapper
          │
          ▼
GetSubTreePaths()
          │
          ▼
GetObject()
          │
          ▼
Properties.Get()
          │
          ▼
Inventory Health Report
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
- Inventory Item Interface
- Asset Decorator
- D-Bus Properties Service
