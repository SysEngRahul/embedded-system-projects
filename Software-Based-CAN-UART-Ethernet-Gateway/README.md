# Software-Based CAN-UART-Ethernet Gateway

A Linux-based gateway application developed on the BeagleBone Black that receives CAN frames using SocketCAN, serializes them into JSON, and forwards them simultaneously over UART and TCP. The project also demonstrates a D-Bus service skeleton for future IPC integration similar to OpenBMC phosphor services.

---

## Features

- SocketCAN interface (vcan0 / can0)
- Concurrent I/O using select()
- CAN to JSON conversion using cJSON
- UART forwarding
- TCP server forwarding
- D-Bus service skeleton
- Linux POSIX APIs
- Easily portable to real CAN hardware

---

## Technologies

- C
- SocketCAN
- Linux
- BeagleBone Black
- TCP/IP
- UART
- cJSON
- D-Bus
- POSIX

---

## Folder Structure

```text
Software-Based-CAN-UART-Ethernet-Gateway
│
├── src
│   └── gateway.c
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

```text
        CAN Network (vcan0/can0)
                 │
                 ▼
        SocketCAN Interface
                 │
                 ▼
        Gateway Application
         ┌───────────────┐
         │  select()     │
         └──────┬────────┘
                │
      ┌─────────┴─────────┐
      ▼                   ▼
 UART Transmission    TCP Server
      │                   │
      ▼                   ▼
 Serial Device       Remote Client

           │
           ▼
     D-Bus Notification
```

---

## Build

```bash
gcc src/gateway.c -o gateway -lcjson
```

---

## Run

```bash
./gateway
```

---

## Demonstration Setup

Terminal 1

```bash
candump vcan0
```

Terminal 2

```bash
./gateway
```

Terminal 3

```bash
nc localhost 8080
```

Terminal 4

```bash
cansend vcan0 321#DEADBEEF
```

---

## Skills Demonstrated

- SocketCAN
- select()
- TCP Socket Programming
- UART Communication
- JSON Serialization
- Linux File Descriptors
- IPC Concepts
- Gateway Design
- Embedded Linux
