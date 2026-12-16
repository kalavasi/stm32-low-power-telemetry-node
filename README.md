# Low-Power STM32 Telemetry Node

Modular, event-driven embedded firmware developed in C for the **STM32F411RE (ARM Cortex-M4)** microcontroller. The system periodically wakes up from deep sleep (**STOP Mode**), samples calibrated internal analog sensors, transmits a **16-byte binary telemetry packet** over UART, and returns to low-power sleep.

---

## Architecture Overview

The firmware decouples hardware peripherals from application state logic into dedicated modules:

* **`app_fsm` (Finite State Machine):** Manages node lifecycle transitions (`INIT` $\rightarrow$ `SENSE` $\rightarrow$ `PROCESS_AND_TRANSMIT` $\rightarrow$ `PREPARE_SLEEP` $\rightarrow$ `SLEEP` / `ERROR`) driven by asynchronous RTC and external button (`EXTI13`) interrupts.
* **`power_mgr` (Power Management & Sensing):**
  * Samples the internal temperature sensor and `VREFINT` via multi-channel ADC, computing accurate supply voltage ($V_{DDA}$) and die temperature ($^\circ\text{C}$) using factory ROM calibration constants (`VREFINT_CAL`, `TS_CAL1`, `TS_CAL2`).
  * Implements STM32 **STOP Mode** (`HAL_PWR_EnterSTOPMode`) with `SysTick` suspension, periodic **RTC wake-up** (10s interval), and **100 MHz PLL** system clock restoration upon wake-up.
  * Profiles active wake-up execution time at sub-microsecond resolution using the ARM Cortex-M4 **DWT Cycle Counter** (`DWT->CYCCNT`).
* **`telemetry_proto` (Binary UART Framing):**
  * Packs sensor measurements and profiling metrics into a compiler-packed (`__attribute__((packed))`) **16-byte binary frame** (`0xAA55` SOF) protected by a **CRC-16 (Modbus/IBM)** checksum.
* **`telemetry_monitor.py` (Host Serial Decoder):**
  * Python CLI utility (`pyserial`, `struct`) that synchronizes on `0xAA55` headers, validates CRC-16 checksums, and displays real-time temperature, $V_{DDA}$, active duty cycle, and CR2032 battery life estimation.

---

## Telemetry Frame Layout (16 Bytes, Little-Endian)

| Offset | Field | Type | Size | Description |
| :--- | :--- | :--- | :--- | :--- |
| `0x00` | `sof` | `uint16_t` | 2 B | Start-of-Frame marker (`0xAA55`) |
| `0x02` | `wakeup_id` | `uint32_t` | 4 B | Sequential wake-up counter |
| `0x06` | `temp_c_x100` | `int16_t` | 2 B | Calibrated temperature ($^\circ\text{C} \times 100$) |
| `0x08` | `vdda_mv` | `uint16_t` | 2 B | Measured analog supply voltage ($\text{mV}$) |
| `0x0A` | `active_time_us` | `uint32_t` | 4 B | Active wake-to-sleep duration ($\mu\text{s}$) |
| `0x0E` | `crc16` | `uint16_t` | 2 B | CRC-16 checksum over bytes `0x00..0x0D` |

---

## Project Structure

```text
├── App/
│   ├── Inc/
│   │   ├── app_fsm.h             # State definitions & application context struct
│   │   ├── power_mgr.h           # Power management, ADC & DWT interfaces
│   │   └── telemetry_proto.h     # Packed 16-byte binary frame definition
│   └── Src/
│       ├── app_fsm.c             # Event-driven state machine logic
│       ├── power_mgr.c           # ADC ROM calibration, STOP mode, DWT profiler
│       └── telemetry_proto.c     # Binary framing & CRC-16 generation
├── Core/
│   ├── Inc/
│   │   └── main.h                # MCU pinout & peripheral handle declarations
│   └── Src/
│       ├── main.c                # Hardware initialization & FSM execution loop
│       └── stm32f4xx_it.c        # NVIC interrupt handlers (RTC Wake-up & EXTI13)
├── CMakeLists.txt                # CMake build configuration (arm-none-eabi-gcc)
├── low_power_temprature.ioc      # STM32CubeMX hardware & clock configuration
└── telemetry_monitor.py          # Python host serial parser & duty-cycle monitor
```

> **Build Note:** Vendor HAL/CMSIS driver directories (`Drivers/`) are intentionally excluded from version control to keep the repository focused on application logic. To build locally, open `low_power_temprature.ioc` in **STM32CubeMX** to regenerate the vendor drivers, then compile via **CMake**.

---

## Host Monitor Usage

1. Connect the **Nucleo-F411RE** via USB (ST-Link Virtual COM Port @ `115200 baud`).
2. Install `pyserial` and launch the monitor script:
   ```bash
   pip install pyserial
   python telemetry_monitor.py
   ```
3. Press the blue **User Button (B1)** on the board for an immediate EXTI wake-up or wait 10 seconds for the periodic RTC wake-up interrupt.
