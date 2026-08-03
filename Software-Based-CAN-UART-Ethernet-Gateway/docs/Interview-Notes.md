# Interview Notes

## Explain the Project

This project implements a Linux-based communication gateway on the BeagleBone Black. It receives CAN frames through SocketCAN, converts them into JSON using cJSON, and forwards them simultaneously over UART and TCP. A D-Bus service skeleton was added to demonstrate IPC integration similar to OpenBMC phosphor services.

---

## Why BeagleBone Black?

The BBB serves as the embedded Linux gateway, providing:

- ARM Cortex-A8 processor
- Linux OS
- UART controller
- Ethernet controller
- TCP/IP stack
- POSIX APIs
- D-Bus support

During development, CAN traffic was simulated using `vcan0`, allowing the same application code to run later on real CAN hardware (`can0`) without modification.

---

## Why SocketCAN?

Provides a standard Linux socket interface for CAN communication.

---

## Why vcan0?

To simulate CAN hardware during development while preserving the production software architecture.

---

## Why select()?

A single thread efficiently monitors CAN, UART, and TCP file descriptors, avoiding thread synchronization overhead.

---

## Important APIs

- socket()
- bind()
- read()
- write()
- send()
- recv()
- select()
- FD_SET()
- FD_ISSET()

---

## Interview Questions

- Difference between can0 and vcan0
- Why use select() instead of threads?
- Explain SocketCAN
- How does TCP communication work?
- Why JSON serialization?
- What role does the BeagleBone Black play?
