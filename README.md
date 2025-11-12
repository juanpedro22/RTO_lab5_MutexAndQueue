# 🧩 LAB-5 — Queue + Mutex: Task Synchronization and Exclusive LED Access (FreeRTOS)

## ⚙️ SYSML Diagram

![alt text](sysml_queue.png)

## 📘 Overview
System running **FreeRTOS** on **FRDM-KL25Z (MKL25Z128VLK4)** with two concurrent tasks controlling an RGB LED via `ledrgb_hal`.

| Task | Priority | Role | LED |
|------|-----------|------|-----|
| **Task1** | 1 (lower) | Sends messages to a queue every 500 ms and toggles **RED** | 🔴 |
| **Task2** | 2 (higher) | Waits for queue messages and toggles **GREEN** | 🟢 |

Synchronization and protection are achieved through:  
- **Message Queue (`msgqHandle`)** → coordinates execution order (Task1 → Task2).  
- **Mutex (`xLedMutex`)** → ensures exclusive access to the LED hardware.

Result: **strict alternation between RED and GREEN**, with **no overlap** (no orange color).

---

## ⚙️ System Behavior

1. **Task1 (Producer)**
   - Acquires the mutex → turns **RED ON** for 500 ms.  
   - Turns **RED OFF**, posts a message to the queue (`OSA_MsgQPut`).  
   - Waits another 500 ms before repeating.

2. **Task2 (Consumer)**
   - Waits indefinitely for a message (`OSA_MsgQGet`).  
   - When a message arrives, acquires the mutex → turns **GREEN ON** for 300 ms.  
   - Turns **GREEN OFF**, releases the mutex, then waits for the next message.

---

## 🕒 Timing (Queue + Mutex — alternating RED ↔ GREEN)

| Time (ms) | Active Task | Action / State | LEDs |
|-----------:|-------------|----------------|------|
| 0 – 500   | Task1      | lock → RED ON → delay | 🔴 |
| ≈500      | Task1 → Task2 | posts message → Task2 wakes | 🔴🟢 (handover) |
| 500 – 800 | Task2      | lock → GREEN ON → delay | 🟢 |
| ≈800      | Task2 → Task1 | releases mutex → Task1 ready | 🟢🔴 (handover) |
| 800 – 1300 | Task1      | next RED ON cycle | 🔴 |

The LEDs **alternate continuously** — as soon as one task finishes its ON period,
the other begins. There is **no full OFF interval**, only smooth oscillation between red and green states.

---

## 💡 Why use a Queue if we already have a Mutex?

The **mutex** alone only prevents concurrent access to the same hardware (the LED driver),  
but it does **not define when** each task should run.  
The **message queue** adds a temporal and logical link between the tasks:

| Mechanism | Purpose | Behavior |
|------------|----------|-----------|
| **Mutex** | Protects shared resources | Guarantees only one task accesses the LED driver at a time |
| **Queue** | Coordinates task order | Task2 only runs after Task1 posts a message |
| **Combined (Queue + Mutex)** | Synchronization + Protection | Tasks execute in sequence (Task1 → Task2), with exclusive LED access |

### ✅ Advantages added by the Queue
- **Deterministic ordering:** Task2 always runs **after** Task1 completes its cycle.  
- **Decoupled timing:** Task2 waits on the queue instead of busy-polling.  
- **Scalability:** more tasks can later consume the same event type (multi-consumer setup).  
- **Responsiveness:** Task2 wakes instantly on message arrival — no unnecessary delays.  
- **Clear event semantics:** the queue explicitly conveys “RED cycle complete” events.

---

## ✅ Summary

| Feature | Description |
|----------|--------------|
| **Synchronization** | Message queue (Task1 → Task2) |
| **Mutual exclusion** | Mutex protects `ledrgb_hal` |
| **Overlap** | ❌ None — LEDs alternate cleanly |
| **Determinism** | ✅ High (serial execution) |
| **Added value of Queue** | Event-driven coordination on top of safe mutex access |
| **Best for** | Real-time cooperative systems with ordered task execution |

---

### ✅ Conclusion
> The **Queue + Mutex** design provides both *coordination* and *protection*.  
> Task1 produces events, Task2 consumes them — each holding the mutex when driving LEDs.  
> The result is a deterministic, flicker-free sequence of **RED → GREEN** with no color overlap.
