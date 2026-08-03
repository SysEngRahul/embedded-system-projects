# Architecture

## Objective

Receive CAN frames, serialize them into JSON, and forward them over UART and TCP while maintaining a scalable event-driven architecture.

---

## Workflow

```text
CAN Frame
    │
    ▼
SocketCAN Driver
    │
    ▼
read()
    │
    ▼
struct can_frame
    │
    ▼
JSON Conversion
    │
    ▼
select()
    │
 ┌──┴────────────┐
 ▼               ▼
UART           TCP
 │               │
 ▼               ▼
Serial      Remote Client

        │
        ▼
D-Bus Notification
```

---

## Components

- SocketCAN
- Gateway Application
- UART Driver
- TCP Server
- cJSON
- D-Bus Skeleton

---

## Design Choice

A single-threaded `select()` loop monitors CAN, UART, and TCP sockets simultaneously, reducing synchronization overhead while keeping latency low.
