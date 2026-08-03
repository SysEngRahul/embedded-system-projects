# Interview Notes

## Explain the Project

The Mini OpenBMC Dashboard is a C++ application built using the sdbusplus library. It dynamically discovers software, inventory and sensor objects through ObjectMapper and generates a consolidated dashboard by reading D-Bus properties.

---

## Why ObjectMapper?

To dynamically discover objects without hardcoding paths.

---

## Why GetObject()?

To determine which service owns an object.

---

## Why Properties.Get()?

To read runtime properties such as Value and Unit.

---

## Why Templates?

To implement a generic property reader supporting multiple data types.

---

## Why std::variant?

D-Bus properties may have different types such as string, double or bool.

---

## Skills Demonstrated

- OpenBMC
- D-Bus
- sdbusplus
- ObjectMapper
- Modern C++
- ARM Cross Compilation
