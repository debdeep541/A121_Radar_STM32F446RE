# A121 60 GHz Radar Firmware & Verification (STM32F446RE + XE121)

Embedded C firmware and bench verification suite for the **Acconeer A121 60 GHz Pulsed Coherent Radar (XE121)** interfaced with an **STM32F446RE** (Nucleo-F446RE) using STM32CubeIDE.

This repository covers Milestones **M1 through M4**: hardware/SPI bring-up, continuous distance tracking, debounced distance-threshold trigger logic with fault-safe GPIO control, and 60 GHz PLA radome/cover characterization.

---

## Repository Structure

```text
A121_M1_Bringup/
├── Core/
│   ├── Inc/                         # Application & HAL headers (main.h, etc.)
│   └── Src/                         # Application source (main.c with M3/M4 trigger state machine)
├── Drivers/                         # STM32F4xx HAL & CMSIS drivers
├── Acconeer/
│   ├── include/                     # Acconeer A121 RSS & Distance Detector headers
│   ├── lib/                         # Static libraries (libacc_detector_distance_a121.a, libacconeer_a121.a)
│   └── src/                         # STM32 HAL integration layer (acc_hal_integration_stm32.c)
├── docs/
│   └── A121_M1_M4_Test_Report.pdf   # Consolidated 1-page M1–M4 verification report
├── A121_M1_Bringup.ioc              # STM32CubeMX hardware configuration
├── STM32F446RETX_FLASH.ld           # Linker script (_Min_Heap_Size = 0x8000)
└── README.md
```

---

## Hardware Configuration & Pinout

* **MCU:** STM32F446RE (Cortex-M4 @ 84 MHz, FPU enabled)
* **Radar Module:** Acconeer XE121 (A121 60 GHz Radar)
* **Serial Telemetry:** `USART2` @ `115200` baud, 8N1 (ST-Link Virtual COM Port)

| Signal | STM32 Pin | Function / Notes |
| :--- | :--- | :--- |
| `SPI1_SCK` | `PA5` | SPI Clock (Prescaler 16, Mode 0) — *Note: shares pin with Nucleo LD2* |
| `SPI1_MISO` | `PA6` | SPI Master In Slave Out |
| `SPI1_MOSI` | `PA7` | SPI Master Out Slave In |
| `SPI_SS` | `PB6` | Software-controlled Chip Select (Active LOW) |
| `ENABLE` | `PB0` | XE121 Sensor Enable |
| `INTERRUPT` | `PB1` | XE121 Data Ready / Interrupt Input |
| `DETR_EN` | `PC0` | Trigger Output 1 (Active HIGH; forced LOW on boot & fault) |
| `RELAY_EN` | `PC1` | Trigger Output 2 (Active HIGH; forced LOW on boot & fault) |

---

## Build & Flash Requirements (STM32CubeIDE)

1. **Linker Libraries:**  
   In **Project Properties → C/C++ Build → Settings → MCU/MPU GCC Linker → Libraries**, ensure the library search path points to `${workspace_loc:/${ProjName}/Acconeer/lib}` and the libraries are linked in this exact order:
   * `acc_detector_distance_a121`
   * `acconeer_a121`
   * `m`
2. **Float Printing:**  
   Add `-u _printf_float` under **MCU/MPU GCC Linker → Miscellaneous → Other flags** so distance (`m`) and strength (`dB`) print over `USART2`.
3. **Heap Allocation:**  
   `_Min_Heap_Size` in `STM32F446RETX_FLASH.ld` is set to **`0x8000` (32 KB)** to accommodate the Distance Detector working buffer and static calibration buffer. *(Increase to `0xC000` if raising `signal_quality` or extending range.)*
4. **Build & Run:**  
   Import the project into STM32CubeIDE, build the `Debug` configuration, flash to the Nucleo-F446RE, and open a serial terminal at `115200` baud.

---

## Firmware Architecture (Test M3 / M4 State Machine)

The active firmware in `Core/Src/main.c` (`run_m3_trigger()`) runs the Acconeer Distance Detector at ~5 Hz with the following configuration:

* **Detection Range:** `0.20 m` to `3.00 m`
* **Peak Sorting:** `ACC_DETECTOR_DISTANCE_PEAK_SORTING_CLOSEST` (prioritizes nearest target over stronger background clutter)
* **Sensitivity & Leakage:** `signal_quality = 20.0f`, `threshold_sensitivity = 0.3f`, close-range leakage cancellation enabled
* **Trigger Window:** `0.25 m` to `0.80 m` (minimum return strength `-25.0 dB`)
* **Release Hysteresis:** `0.90 m` (prevents chattering at the `0.80 m` boundary)
* **Debouncing:**
  * **Confirm:** `3` consecutive valid frames inside the window → asserts `TRIGGERED [OUT=1]` (`PC0`/`PC1` = `3.3 V`)
  * **Release:** `2` consecutive missed/out-of-range frames → returns to `IDLE [OUT=0]` (`PC0`/`PC1` = `0.0 V`)
* **Fault-Safe Guard:** Immediately forces `DETR_EN` and `RELAY_EN` **LOW** if an SPI/interrupt I/O error occurs or if the A121 die temperature reads outside `-10 °C` to `85 °C`.

### Sample UART Output
```text
F0223 | T:15C | D0:0.000m (-100.0dB) | Hit:0 | State:IDLE      [OUT=0]
F0224 | T:15C | D0:0.632m ( -7.2dB)  | Hit:1 | State:IDLE      [OUT=0]
F0225 | T:14C | D0:0.635m ( -9.9dB)  | Hit:2 | State:IDLE      [OUT=0]
F0226 | T:15C | D0:0.636m ( -4.1dB)  | Hit:3 | State:TRIGGERED [OUT=1]
```

---

## Verification Summary (Milestones M1–M4)

Full test logs and analysis are documented in [`docs/A121_M1_M4_Test_Report.pdf`](docs/A121_M1_M4_Test_Report.pdf).

| Milestone | Scope | Key Measurements | Status |
| :--- | :--- | :--- | :---: |
| **M1** | Hardware & SPI Bring-Up | `SPI1` & `USART2` verified; single-sensor calibration passing | **PASS** |
| **M2** | Distance Detector Logging | 878+ continuous frames (`0.20–3.00 m`), steady `15 °C` die temp, `±5 mm` repeatability | **PASS** |
| **M3** | Trigger & Fault-Safe Logic | `0.25–0.80 m` window, 3-frame confirm, 2-frame release, `0.90 m` hysteresis, single-frame drop immunity, fault-safe GPIOs | **PASS** |
| **M4** | Radome / Cover Test (**PLA**) | `~2.5–5 mm` air gap: **`-0.8 dB`** attenuation (`-10.7` → `-11.5 dB`), **`-6 mm`** offset (`0.407` → `0.401 m`), **0** open-path false triggers after recalibration | **PASS** |

---

## 60 GHz Radome Material Guidelines

For enclosure integration, maintain a **`1.0–1.5 mm`** wall thickness and a **`2.5 mm`** ($\lambda/2$) or **`5.0 mm`** ($\lambda$) air gap between the A121 package and the inner radome surface. Always run detector calibration with the radome installed.

* **Compatible (60 GHz Transparent):** Plain PLA *(verified in M4)*, ABS, PETG, Polycarbonate (PC), Polypropylene (PP), Polyethylene (PE), Acrylic (PMMA), PTFE (Teflon), PEEK, and unclad fiberglass.
* **Incompatible (Avoid in Front of Sensor):** Carbon fiber (CFRP), carbon-filled 3D filaments (PLA-CF, PETG-CF, PA-CF), ESD-safe/conductive plastics, metals, metallic/pearl paints, and standing water.
