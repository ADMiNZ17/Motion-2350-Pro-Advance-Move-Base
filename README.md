# Motion 2350 Pro Advance Move Base 🤖

A 4WD differential drive robotics base powered by the **Cytron Motion 2350 Pro**. Built on **PlatformIO**, this firmware uses the RP2350's dual-core architecture to simultaneously run a native USB `i2c-tiny-usb` bridge for ROS2 autonomous navigation and a PIO-USB Host stack for wireless/wired gamepad control with failsafe disconnect handling.

---

## 🆕 Milestone Changelog (`stable` Branch)

Major stability and safety improvements included in this release:

* **USB Host Disconnect & Wireless Failsafe (`Gamepad.cpp`):**
  * Added `gamepadConnected` connection tracking and `overwriteControllerQueue()` so disconnect stop states always drain and overwrite the 1-slot IPC queue instead of leaving the robot stuck on the last motion command.
  * Added both HID-level (`tuh_hid_umount_cb`) and device-level (`tuh_umount_cb`) disconnect handlers calling `forceStopGamepad()`.
  * Added a `500 ms` stalled-report timeout (`REPORT_TIMEOUT_MS`) to stop the motors if a wireless controller powers off while its USB dongle stays connected.
  * Guarded `tuh_hid_receive_report()` return status so a busy NAK cycle does not stall HID polling.
* **Dual-Core Watchdog, NeoPixel & Startup Hardening (`main.cpp`):**
  * Isolated all `Adafruit_NeoPixel` calls exclusively to **Core 0** (removed cross-core `pixels.show()` calls from Core 1).
  * Added a `220 ms` settle window after the startup buzzer chirp so `tone()` finishes and releases PIO resources before Core 1 starts PIO-USB.
  * Moved `watchdog_enable(2000, 1)` to the end of `setup()` (after `initVirtualI2C()`) and synchronized initial heartbeats (`core0Heartbeat`, `core1Heartbeat`) before releasing Core 1.
  * Replaced blocking `delay(200)` LED reset buttons (`GP20` / `GP21`) with non-blocking 200 ms `millis()` debounce timers.
* **Smoother Motor Ramping (`Motors.cpp`):**
  * Tuned `ACCEL_STEP` to `0.25` for smoother acceleration and deceleration response.
* **Vendored Local `Pico PIO USB` Library (`/lib` & `platformio.ini`):**
  * Moved `Pico PIO USB` from remote `lib_deps` into the repository's local `/lib` folder (`lib_ldf_mode = deep+`, `lib_compat_mode = off`) so custom driver-level fixes to `pio_usb_host.c` are version-controlled and never overwritten by PlatformIO.

---

## ⚠️ Known Issues & Planned Improvements

Although stability has improved significantly in this milestone, **Core 1 can still crash randomly on rare occasions** (triggering LED 1 solid red and an automatic watchdog reboot). Planned work to resolve this completely:

1. **Modify `lib/Pico PIO USB/src/pio_usb_host.c` and PIO/DMA Allocation to Prevent Hardware Clashes:**
   * `Gamepad.cpp` currently initializes `Pico-PIO-USB` with `PIO_USB_DEFAULT_CONFIG`, which can contend with `Adafruit_NeoPixel` and `tone()` for `PIO0` state machines / instruction memory and DMA channel 0.
   * `pio_usb_host.c` needs driver-level hardening—revisiting `static bool timer_active` volatility and `start_timer()` ordering, Hardware Alarm 2 (`alarm_pool_create(2, 1)`) contention, `printf()` calls inside endpoint error paths, and clean PIO/DMA assignment away from Core 0 peripherals.
2. **Move Buzzer `tone()` Off PIO Hardware:** Replace PIO-backed `tone()` on `PIN_BUZZER` with a dedicated RP2350 hardware PWM slice helper so the USB insert jingle never competes with PIO-USB.
3. **Additional Failsafe & Thread-Safety Cleanup:** Add a redundant `!gamepadConnected` gate and `lastRosCommandMs != 0` startup guard in `Motors.cpp`, convert shared ROS2 motor targets in `VirtualI2C.cpp` to `std::atomic`, throttle `loopMotorTask()` with a 1 ms timer so `delay(1)` can be removed from `loop1()`, and remove unused `usb_lock` spinlock overhead.

---

## 🤝 Acknowledgments & Credits

This project was developed with contributions and support from the following organizations:

* **Elvira Systems Sdn Bhd** – Initial version, early development, and foundational hardware testing.
* **SCUTTLE Robotics Asia** – Further system improvements, Virtual I2C Emulation feature integration, and comprehensive testing.
* **My University: UTHM** – For providing foundational engineering knowledge and academic training that made this project possible.
* **Ts. MOHAMAD FAUZI BIN ZAKARIA** – Special thanks to my Real-Time Embedded Systems lecturer, whose guidance was instrumental in mastering the foundational concepts of real-time system architecture.

---

## 1. ⚠️ CRITICAL: Flashing Firmware (BOOT Mode) & `.uf2` Upload

> **PLEASE READ BEFORE FLASHING!**
> Once this custom firmware is flashed to the Cytron Motion 2350 Pro, **Windows will no longer detect the board as a standard USB CDC COM/Serial Port**.

### Why does this happen?
This firmware reconfigures the primary USB port (`-DUSB_CDC=0`) to emulate an **`i2c-tiny-usb` hardware interface** (Vendor ID `0x1C40`, Product ID `0x0534`) to create a low-latency bridge for ROS2 control. Because the RP2350 changes its USB descriptor class to a vendor I2C controller, PlatformIO and Windows Device Manager cannot auto-detect a COM port for subsequent software updates.

### How to upload new code (Entering BOOT Mode):
To re-flash or update your code via PlatformIO/VS Code, force the RP2350 into its hardware bootloader:

1. **Disconnect or Power Off** the board (or hold down the **RESET** button).
2. Press and hold the **BOOT** (or **SELBOOT**) button on the Cytron Motion 2350 Pro.
3. While holding the button, connect the USB cable to your PC (or release the **RESET** button).
4. Windows will recognize the board as a mass-storage USB drive named `RPI-RP2` (or `RP2350`).
5. Copy your compiled `.uf2` file directly into the drive, or click **Upload** in PlatformIO.

---

## 2. 🛠️ PlatformIO Setup Instructions (For Modifications)

### Prerequisites
* **Git**: Installed and available in your system path.
* **PlatformIO Core (CLI)** or **VS Code with PlatformIO Extension**.

### Step-by-Step CLI Setup, Build, and Flash Process

1. **Create Working Directory & Clone Repository**
   Open your terminal (PowerShell, Command Prompt, or Linux/macOS Shell) and execute:
   ```bash
   # Create a working directory and enter it
   mkdir -p ~/projects
   cd ~/projects

   # Clone the repository (checkout the stable branch)
   git clone -b stable [https://github.com/ADMiNZ17/Motion-2350-Pro-Advance-Move-Base.git](https://github.com/ADMiNZ17/Motion-2350-Pro-Advance-Move-Base.git)
   cd Motion-2350-Pro-Advance-Move-Base
   ```
2. PlatformIO reads `platformio.ini` to install the Earle F. Philhower RP2350 core, `Adafruit NeoPixel`, and `Adafruit TinyUSB Library`, while compiling the **vendored local `/lib/Pico PIO USB`** driver at **240 MHz** (`board_build.f_cpu = 240000000L`, `lib_ldf_mode = deep+`, `lib_compat_mode = off`).
3. Make firmware edits in `src/` or `include/`, or low-level USB Host edits in `lib/Pico PIO USB/src/`.
4. Click **Build** (or run `pio run`) to compile. To upload, follow the **BOOT Mode** instructions in Section 1.

---

## 3. 💡 Instructions and Status Indicators

### LED & Reset Button Troubleshooting Guide
The Cytron Motion 2350 Pro has two onboard NeoPixels (WS2812B) on `GP23`, managed exclusively by **Core 0** for thread safety. Two onboard buttons (`GP20` and `GP21`) clear latched status LEDs manually without blocking USB communication:

| LED / Control | State / Action | Meaning / System Status |
| :--- | :--- | :--- |
| **LED 0 & LED 1** | Off | Normal operation — both cores are running and feeding heartbeats. |
| **LED 1** | 🔴 Solid RED | **Core 1 Stall / Crash:** Core 1 heartbeat lost for >5 seconds. Core 0 latches LED 1 red and triggers `watchdog_reboot()`. *(WS2812B retains color across soft reboots until cleared or power-cycled.)* |
| **Core 0 Stall** | Automatic Reboot | Core 1 monitors `core0Heartbeat` (>1 second timeout) and triggers `watchdog_reboot()` directly without accessing NeoPixels. |
| **Button `GP20`** | Press (`BTN_LED0_RESET`) | Manually clears **LED 0** (200 ms non-blocking debounce). |
| **Button `GP21`** | Press (`BTN_LED1_RESET`) | Manually clears **LED 1** (200 ms non-blocking debounce). |

### 🔊 Buzzer Audio Feedback
The onboard piezo buzzer (`PIN_BUZZER`) provides immediate acoustic feedback without needing a serial terminal:

* **Startup Chirp (2000 Hz, 200 ms):** Plays on Core 0 after `initVirtualI2C()` completes and before Core 1 starts PIO-USB.
* **First Virtual I2C Activity (3-Note Ascending Jingle — 392 Hz → 587 Hz → 784 Hz):** Plays once when the host PC / ROS2 driver sends its first I2C transaction after boot.

---

## 4. 👨‍💻 Technical Support & Advanced Features

### About the Author & Support
* **Developer:** ADMINZ17 (Degree Student at UTHM)
* **Company / Team:** Elvira System
* **Interests:** Robotics, ROS2, Electronics, IoT, Advanced MCU, STEM

### ✨ Dual-Core Architecture & Features

* **Core 0 — Native USB Device (`VirtualI2C`), Watchdog & Peripherals:**
  * Runs `tud_task()` and emulates an `i2c-tiny-usb` adapter (`0x1C40:0x0534`), intercepting virtual PCA9685 motor commands at `0x43` while forwarding all other external I2C addresses (encoders, IMUs, OLEDs/LCDs) natively over hardware I2C on `GP16` (SDA) / `GP17` (SCL) at `100 kHz` (`10 ms` timeout).
  * Feeds the 2-second RP2350 hardware watchdog, monitors Core 1's heartbeat, and owns NeoPixels (`GP23`) and the buzzer exclusively.
* **Core 1 — PIO-USB Host (`Gamepad`) & Motor Kinematics (`Motors`):**
  * Runs `Pico-PIO-USB` Host (`DP` on `GP24`) at 250 Hz HID polling (`POLLING_INTERVAL_MS = 4`), passes latest gamepad states via a 1-slot hardware Pico SDK `queue_t`, and executes the ROS2/Gamepad multiplexer, Ackermann steering emulation, 20 kHz motor PWM output, and kicker logic.
  * Monitors Core 0's heartbeat and triggers a hardware watchdog reset if Core 0 stalls.
* **Advanced Motor Kinematics (Ackermann Emulation):** High-speed steering is dynamically reduced based on throttle input to prevent flipping or spinning out at high speed:
$$\text{Steer Reduction} = 1.0 - \left(\frac{\vert{}\text{Throttle}\vert{}}{255} \times 0.5\right)$$
* **Multi-Mode Kicker Controller:** Reconfigurable kicker output on `PIN_KICKER` (`KICK_MODE_MANUAL`, `KICK_MODE_PULSE`, `KICK_MODE_LATCHING`).

### 🎮 Supported Gamepads
* Generic PS2 Controllers (9-byte reports)
* Standard XInput / GuliKit XInput Controllers (20-byte reports)
* Glink Controllers (27-byte reports with mapped analog triggers)
* GuliKit Hyperlink / Nintendo Switch Mode (64-byte `0x30` reports with 4-step wake-up handshake for VID `0x057E`)

### 🎛️ Tuning & Modifiable Parameters
* **`ACCEL_STEP` (`Motors.cpp`, Default: `0.25`):** Slew-rate acceleration/deceleration step per loop tick (e.g., Hawa = `0.35`, Aira = `0.25`).
* **`currentKickerMode` (`Motors.cpp`, Default: `KICK_MODE_LATCHING`):** `KICK_MODE_MANUAL`, `KICK_MODE_PULSE` (`50 ms`), or `KICK_MODE_LATCHING`.
* **`POLLING_INTERVAL_MS` (`Gamepad.cpp`, Default: `4`):** HID polling interval (`4 ms` = 250 Hz).
* **`REPORT_TIMEOUT_MS` (`Gamepad.cpp`, Default: `500`):** Wireless dropout failsafe window in ms (set to `0` for wired change-only controllers).
* **`lastRosCommandMs < 1000` (`Motors.cpp`):** Failover timeout back to manual gamepad control when ROS2 stops publishing.

### 📡 ROS2 / Virtual I2C Payload Specification

When writing a ROS2 hardware interface or Python script to control the robot, address the virtual I2C device (`0x43`) and write to the registers below. All other I2C addresses pass straight through to physical I2C on `GP16` (SDA) / `GP17` (SCL).

#### 🎛️ Virtual I2C Register Mapping

| Target Side | Function | Register Address | Data Type / Value Range | Notes |
| :--- | :--- | :--- | :--- | :--- |
| **Left (M1 & M3)** | PWM Low Byte (LSB) | `0x08` | `uint8` (0 - 255) | Lower 8 bits of the 12-bit speed (0-4095). |
| **Left (M1 & M3)** | PWM High Byte (MSB)| `0x09` | `uint8` (0 - 15) | Upper 4 bits of the 12-bit speed. |
| **Left (M1 & M3)** | Direction Flag | `0x0D` | `0` = Reverse, `>0` = Forward | *Inverted logic due to the Hardware Matrix Fix.* |
| **Right (M2 & M4)**| PWM Low Byte (LSB) | `0x10` | `uint8` (0 - 255) | Lower 8 bits of the 12-bit speed (0-4095). |
| **Right (M2 & M4)**| PWM High Byte (MSB)| `0x11` | `uint8` (0 - 15) | Upper 4 bits of the 12-bit speed. |
| **Right (M2 & M4)**| Direction Flag | `0x15` | `0` = Forward, `>0` = Reverse | *Standard logic behavior.* |

#### 🧠 Direction Truth Table (Hardware Matrix Fix)
Because the firmware mathematically inverts the left side to correct the hardware wiring matrix, adhere to this truth table:

| Intended Movement | Left Dir Register (`0x0D`) | Right Dir Register (`0x15`) |
| :--- | :--- | :--- |
| **Drive Forward** | `0x01` (or any `>0`) | `0x00` |
| **Drive Reverse** | `0x00` | `0x01` (or any `>0`) |
| **Turn Right (CW)** | `0x01` (or any `>0`) | `0x01` (or any `>0`) |
| **Turn Left (CCW)**| `0x00` | `0x00` |

#### 🐍 Python Implementation Example (`smbus2`)
```python
import smbus2

I2C_BUS = 1
I2C_ADDRESS = 0x43  # Virtual PCA9685 address

def set_motors(bus, left_speed, right_speed):
    # left_speed and right_speed range: -4095 to 4095

    # 1. Determine direction flags based on the Hardware Matrix Fix
    left_dir = 1 if left_speed >= 0 else 0    # Left: >0 is Forward, 0 is Reverse
    right_dir = 0 if right_speed >= 0 else 1  # Right: 0 is Forward, >0 is Reverse

    # 2. Get absolute speeds (0 to 4095)
    abs_left = abs(left_speed)
    abs_right = abs(right_speed)

    # 3. Bitwise split into LSB (Low) and MSB (High)
    left_lsb = abs_left & 0xFF
    left_msb = (abs_left >> 8) & 0xFF

    right_lsb = abs_right & 0xFF
    right_msb = (abs_right >> 8) & 0xFF

    # 4. Write to Virtual Registers
    # Left Motor
    bus.write_byte_data(I2C_ADDRESS, 0x08, left_lsb)
    bus.write_byte_data(I2C_ADDRESS, 0x09, left_msb)
    bus.write_byte_data(I2C_ADDRESS, 0x0D, left_dir)

    # Right Motor
    bus.write_byte_data(I2C_ADDRESS, 0x10, right_lsb)
    bus.write_byte_data(I2C_ADDRESS, 0x11, right_msb)
    bus.write_byte_data(I2C_ADDRESS, 0x15, right_dir)
```

### ⚠️ Best Practices for Dual-Core Stability (RP2350)

When utilizing both cores on the Motion 2350 Pro, both cores share RAM, Flash memory, and hardware peripherals. Keep these thread-safety rules in mind:

* **Keep Peripherals Exclusive to One Core:** Never drive `Adafruit_NeoPixel`, `Serial`, or the same I2C/SPI/UART bus from both cores at once.
* **Use `std::atomic` for Shared States:** Use `#include <atomic>` for cross-core flags and counters (`core0Heartbeat`, `core1Heartbeat`, `coreZeroReady`) to prevent data tearing.
* **Avoid Blocking in USB IRQs:** Never lock a blocking mutex or call `Serial.print()` inside TinyUSB interrupt callbacks (`tud_vendor_control_xfer_cb`).
* **Avoid Dynamic Allocation:** Stick to static arrays and fixed-size buffers to avoid heap contention across cores.
* **Use Pico SDK Queues for Structs:** Pass multi-field structs (`ControllerState`) via hardware-spinlock protected Pico SDK queues (`queue_try_remove` / `queue_try_add`).

### 🔍 Other Common Causes of Core Crashes

1. **PIO & DMA Resource Contention:** `Pico-PIO-USB`, `Adafruit_NeoPixel`, and `tone()` all allocate RP2350 PIO state machines and/or DMA channels. Overlapping state machines or overflowing a PIO block's 32-instruction memory can stall Core 1.
2. **Stack Overflow on Core 1:** Avoid large local arrays or deep recursion inside `loop1()` and HID callbacks.
3. **Flash Memory Contention (XIP Locking):** Pause the secondary core before writing to Flash/EEPROM.
4. **Power Rail Brownouts:** Sudden motor stall currents can dip the 3.3V/5V rails and trigger the RP2350 Brown-Out Detector (BOD). Keep motor power properly decoupled from MCU logic power.

---

## 5. 📚 Board Documentation & Datasheets

All official hardware documentation can be found on the [Cytron Motion 2350 Pro Official Product Page](https://my.cytron.io/p-motion-2350-pro).

**Tutorials & Getting Started:**
* [Getting Started with MOTION 2350 Pro using CircuitPython, tutorial by Cytron Technologies](https://my.cytron.io/p-motion-2350-pro)
* [Getting Started with MOTION 2350 Pro using Arduino IDE, tutorial by Cytron Technologies](https://my.cytron.io/p-motion-2350-pro)

**Datasheets & CAD:**
* [MOTION 2350 Pro Datasheet Rev 1.0](https://my.cytron.io/p-motion-2350-pro)
* [MOTION 2350 Pro Datasheet Rev 2.0](https://my.cytron.io/p-motion-2350-pro)
* [MOTION 2350 Pro 3D CAD](https://my.cytron.io/p-motion-2350-pro)
* [RP2350 Datasheet (pdf), by Raspberry Pi](https://datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf)

**Firmware Environments:**
* [MOTION 2350 Pro CircuitPython](https://my.cytron.io/p-motion-2350-pro)
* [CircuitPython Mainpage](https://circuitpython.org/)
* [MicroPython Mainpage](https://micropython.org/)
* [SDK C/C++, from Raspberry Pi](https://github.com/raspberrypi/pico-sdk)

**Articles:**
* [Article by CNX Software](https://www.cnx-software.com/2024/08/09/cytron-motion-2350-pro-raspberry-pi-rp2350-robotics-controller-supports-4-dc-motors-8-servos/)