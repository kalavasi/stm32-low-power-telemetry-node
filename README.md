# stm32-low-power-telemetry-node
Event-driven low-power telemetry firmware for STM32F4 using STOP mode, internal ADC calibration, and CRC-16 UART framing.

# Low-Power STM32 Telemetry Node

Modular, event-driven embedded firmware developed in C for the **STM32F411** (ARM Cortex-M4) microcontroller. The system periodically wakes up from deep sleep, samples calibrated internal analog sensors, transmits a binary telemetry packet over UART, and returns to low-power `STOP` mode.

## Architecture Overview

The firmware is decoupled into three hardware-agnostic/HAL modules:

* **`app_fsm` (Finite State Machine):** Manages node lifecycle transitions (`INIT` $\rightarrow$ `SENSE` $\rightarrow$ `PROCESS_AND_TRANSMIT` $\rightarrow$ `PREPARE_SLEEP` $\rightarrow$ `SLEEP` / `ERROR`) driven by asynchronous RTC and external button interrupts.
* **`power_mgr` (Power Management & Sensing):**
  * Samples the internal temperature sensor and `VREFINT` via multi-channel ADC, computing accurate supply voltage ($V_{\text{DDA}}$) and temperature using factory ROM calibration constants (`VREFINT_CAL`, `TS_CAL1`, `TS_CAL2`).
  * Implements **STM32 STOP mode** (`HAL_PWR_EnterSTOPMode`) with `SysTick` suspension, periodic RTC wake-up (10s interval), and $100\text{ MHz}$ PLL clock restoration upon wake-up.
  * Profiles active wake-up execution time at sub-microsecond resolution using the ARM Cortex-M4 **DWT Cycle Counter** (`DWT->CYCCNT`).
* **`telemetry_proto` (Binary UART Framing):**
  * Packs sensor measurements and profiling metrics into a compiler-packed (`__attribute__((packed))`) **16-byte binary frame** (`0xAA55` SOF) protected by a **CRC-16 (Modbus/IBM)** checksum.

## Project Structure

```text
├── app_fsm.h / app_fsm.c             # Event-driven state machine logic
├── power_mgr.h / power_mgr.c         # ADC ROM calibration, STOP mode, DWT profiler
└── telemetry_proto.h / telemetry_proto.c # Packed binary frame & CRC-16 generation
