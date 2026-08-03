# Interview Notes

## Explain the Project

The Inventory & Health Monitor is a phosphor-style monitoring application built using Modern C++ and sdbusplus. It dynamically discovers inventory objects using the OpenBMC ObjectMapper, identifies the owning D-Bus service, reads inventory properties, and generates a consolidated hardware health report.

---

## What is a FRU?

A Field Replaceable Unit (FRU) is a hardware component that can be individually replaced without replacing the entire system, such as a motherboard, power supply, fan, DIMM, or storage device.

---

## Why ObjectMapper?

ObjectMapper dynamically discovers inventory objects and removes the need to hardcode object paths or service names.

---

## Why GetObject()?

Each inventory object may belong to a different D-Bus service. GetObject() identifies which service owns the object before reading its properties.

---

## Why Properties.Get()?

Inventory information such as Present, Manufacturer, Model, and PrettyName is exposed as D-Bus properties.

---

## Why Templates?

A generic templated property reader allows the same function to read different property types such as bool, string, and double.

---

## Skills Demonstrated

- OpenBMC Architecture
- D-Bus Programming
- ObjectMapper
- Inventory Management
- Generic Programming
- Exception Handling
- ARM Cross Compilation
