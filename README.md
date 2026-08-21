# Motion 2350 Pro Advance Move Base 🤖

A professional-grade, highly advanced 4WD differential drive robotics base powered by the **Cytron Motion 2350 Pro**. Built on **PlatformIO**, this firmware utilizes the RP2350's true dual-core architecture to simultaneously handle real-time USB Host gamepad inputs and complex ROS2 autonomous driving commands without bottlenecking.

---
## 🤝 Acknowledgments & Credits

This project was developed with contributions and support from the following organizations:

* **Elvira Systems Sdn Bhd** – Initial version, early development, and foundational hardware testing.
* **SCUTTLE Robotics Asia** – Further system improvements, Virtual I2C Emulation feature integration, and comprehensive testing.
* **My University: UTHM** – For providing foundational engineering knowledge and academic training that made this project possible.
* **Ts. MOHAMAD FAUZI BIN ZAKARIA** – Special thanks to my Real-Time Embedded Systems lecturer, whose guidance was instrumental in mastering the foundational concepts of real-time system architecture.

## 1. ⚠️ CRITICAL: Flashing Firmware (BOOT Mode) & .uf2 Upload

> **PLEASE READ BEFORE FLASHING!**
> Once this custom firmware is flashed to the Cytron Motion 2350 Pro, **Windows will no longer detect the board as a standard USB CDC COM/Serial Port**. 

### Why does this happen?
This firmware reconfigures the primary USB port to emulate an **`i2c-tiny-usb` hardware interface** (Vendor ID `0x1C40`, Product ID `0x0534`) to create a low-latency bridge for ROS2 control. Because the RP2350 changes its USB descriptor class to an I2C controller, PlatformIO and Windows Device Manager cannot auto-detect a COM port for subsequent software updates.

### How to upload new code (Entering BOOT Mode):
To re-flash or update your code via PlatformIO/VS Code, you must force the RP2350 into its hardware bootloader:

1. **Disconnect or Power Off** the board (or hold down the **RESET** button).
2. Press and hold the **BOOT** (or **SELBOOT**) button on the Cytron Motion 2350 Pro.
3. While holding the button, connect the USB cable to your PC (or release the RESET button).
4. Windows will recognize the board as a mass-storage USB drive named `RPI-RP2`.
5. Copy your compiled `.uf2` file directly into the drive, or click **Upload** in PlatformIO.

---

## 2. 🛠️ PlatformIO Setup Instructions (For Modifications)

### Prerequisites
- **Git**: Installed and available in your system path.
- **PlatformIO Core (CLI)** or **VS Code with PlatformIO Extension**.

### Step-by-Step CLI Setup, Build, and Flash Process

1. **Create Working Directory & Clone Repository**
   Open your terminal (PowerShell, Command Prompt, or Linux/macOS Shell) and execute:
   ```bash
   # Create a working directory and enter it
   mkdir -p ~/projects
   cd ~/projects

   # Clone the repository
   git clone [https://github.com/ADMiNZ17/Motion-2350-Pro-Advance-Move-Base.git](https://github.com/ADMiNZ17/Motion-2350-Pro-Advance-Move-Base.git)
   cd Motion2350-USB-SoccerBot
2. PlatformIO will automatically read the `platformio.ini` file and install the Earle F. Philhower RP2350 core, the TinyUSB libraries, and configure the 240MHz CPU clock.
3. Make your modifications in the `src/` or `include/` folders.
4. Click **Build** to compile. To upload, follow the **BOOT Mode** instructions in Section 1.

---

## 3. 💡 Instructions and Status Indicators

### LED Troubleshooting Guide
The Cytron Motion 2350 Pro has onboard NeoPixels (WS2812B) on GP23. We use the first two LEDs as visual debugging tools so you don't need a laptop on the field:

| LED | Color & Pattern | Meaning / System Status |
| :--- | :--- | :--- |
| **LED 0** | 🔵 Quick Blue Pulse | **Core 0 is Healthy:** Motor physics loop is running smoothly. |
| **LED 1** | 🟢 Quick Green Pulse | **Core 1 is Healthy:** USB Host stack is actively polling. |
| **LED 1** | 🔴 Solid RED | **WARNING:** Core 1 has crashed / frozen! Heartbeat lost for >1 second. |
| **LED 1** | ⚪ Flash WHITE | **CRITICAL:** Hardware Watchdog is actively force-rebooting the robot. |
| **Both** | 🔴 Flash RED | **ERROR:** Board is running at the wrong CPU clock speed (Not 240MHz). |

### 🔊 Buzzer Audio Feedback
The onboard piezo buzzer provides immediate acoustic feedback for system events without relying on a serial terminal:

* **Startup Chirp (Single Short High Beep):** Plays upon successful dual-core boot, GPIO allocation, and IPC queue allocation.
* **Controller Enumerated (Ascending Double Beep):** Indicate the I2C triggered for the first time after boot up.
* **Controller Disconnected (Descending Double Beep):** Fired if the USB controller is unplugged or fails mid-operation.
* **Critical Watchdog Emergency (Rapid Continuous Beeping):** Sounded by Core 0 when Core 1 freezes for >1000ms.

---

## 4. 👨‍💻 Technical Support & Advanced Features

### About the Author & Support
* **Developer:** ADMINZ17 (Degree Student at UTHM)
* **Company / Team:** Elvira System
* **Interests:** Robotics, ROS2, Electronics, IoT, Advanced MCU, STEM

### ✨ Advanced Features & Architecture

* **True Dual-Core Processing & IPC:** Divides heavy workloads across both RP2350 CPU cores to guarantee zero latency. Core 0 handles motor kinematics, slew-rate, and safety. Core 1 runs the USB Host stack. They communicate via zero-copy hardware IPC queues.
* **ROS2 Multiplexer & Virtual I2C:** Emulates an `i2c-tiny-usb` adapter to intercept ROS2 I2C commands intended for a PCA9685 PWM driver, directly bridging ROS2 microcomputers (like Raspberry Pi) to motor vectors.
* **Hardware Watchdog Failsafe:** Core 0 tracks a heartbeat from Core 1. If unresponsive, it triggers a hardware `watchdog_reboot` to prevent runaway robots.
* **Advanced Motor Kinematics (Ackermann Emulation):** High-speed steering is dynamically reduced based on throttle input to prevent the robot from flipping or spinning out at max speed.
$$\text{Steer Reduction} = 1.0 - \left(\frac{|\text{Throttle}|}{255} \times 0.5\right)$$
* **Multi-Mode Kicker Controller:** Reconfigurable kicker on PIN 7 (Manual, Pulse, Latching).

### 🎮 Supported Gamepads
* Generic PS2 Controllers (9-byte packets)
* Standard XInput/Xbox Controllers (20-byte packets)
* Glink Controllers (27-byte packets with mapped analog triggers)
* Gulikit Hyperlink (Nintendo Switch Mode with custom 64-byte handshake)

### 🎛️ Tuning & Modifiable Parameters
* **`ACCEL_STEP` (Default: 15.0):** Controls the Slew Rate ramping speed.
* **`currentKickerMode`:** `KICK_MODE_MANUAL`, `KICK_MODE_PULSE`, or `KICK_MODE_LATCHING`.
* **`lastRosCommandMs < 1000`:** Failover window back to manual gamepad control.

### 📡 ROS2 / Virtual I2C Payload Specification

When writing a ROS2 hardware interface or Python script to control the robot, you must address the virtual I2C device (default `0x43`) and write to the specific registers outlined below. 

#### 🎛️ Virtual I2C Register Mapping

| Target Side | Function | Register Address | Data Type / Value Range | Notes |
| :--- | :--- | :--- | :--- | :--- |
| **Left (M1 & M3)** | PWM Low Byte (LSB) | `0x08` | `uint8` (0 - 255) | Lower 8 bits of the 12-bit speed (0-4095). |
| **Left (M1 & M3)** | PWM High Byte (MSB)| `0x09` | `uint8` (0 - 15) | Upper 4 bits of the 12-bit speed. |
| **Left (M1 & M3)** | Direction Flag | `0x0D` | `0` = Reverse, `>0` = Forward | *Note the inverted logic due to the Hardware Matrix Fix.* |
| **Right (M2 & M4)**| PWM Low Byte (LSB) | `0x10` | `uint8` (0 - 255) | Lower 8 bits of the 12-bit speed (0-4095). |
| **Right (M2 & M4)**| PWM High Byte (MSB)| `0x11` | `uint8` (0 - 15) | Upper 4 bits of the 12-bit speed. |
| **Right (M2 & M4)**| Direction Flag | `0x15` | `0` = Forward, `>0` = Reverse | *Standard logic behavior.* |

#### 🧠 Direction Truth Table (Hardware Matrix Fix)
Because the firmware mathematically inverts the left side to correct the hardware wiring matrix, developers must adhere to this truth table for proper movement:

| Intended Movement | Left Dir Register (`0x0D`) | Right Dir Register (`0x15`) |
| :--- | :--- | :--- |
| **Drive Forward** | `0x01` (or any `>0`) | `0x00` |
| **Drive Reverse** | `0x00` | `0x01` (or any `>0`) |
| **Turn Right (CW)** | `0x01` (or any `>0`) | `0x01` (or any `>0`) |
| **Turn Left (CCW)**| `0x00` | `0x00` |

#### 🐍 Python Implementation Example (smbus2)
```python
import smbus2

I2C_BUS = 1
I2C_ADDRESS = 0x43 # Virtual PCA9685 address

def set_motors(bus, left_speed, right_speed):
    # left_speed and right_speed should be from -4095 to 4095
    
    # 1. Determine direction flags based on the Hardware Matrix Fix
    left_dir = 1 if left_speed >= 0 else 0   # Left: >0 is Forward, 0 is Reverse
    right_dir = 0 if right_speed >= 0 else 1 # Right: 0 is Forward, >0 is Reverse
    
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

When utilizing both cores on the Motion 2350 Pro, you are sharing the exact same RAM, Flash memory, and hardware peripherals. To prevent silent memory corruption or hard hardware panics, keep these thread-safety rules in mind:

*   **The Serial Monitor is NOT Thread-Safe:** Never call `Serial.print()` or `Serial.printf()` from both Core 0 and Core 1 simultaneously. Designate one core (usually Core 0) to handle all Serial output, and pass debug messages to it using thread-safe queues or atomic variables.
*   **Use `std::atomic` for Shared States:** If Core 0 reads a variable while Core 1 writes to it, use `#include <atomic>` and declare it as `std::atomic<int>` or `std::atomic<bool>`. This prevents race conditions and data tearing.
*   **Isolate Hardware Buses:** Never attempt to read/write to the same physical peripheral (I2C, SPI, UART) from both cores at the same time. Dedicate external hardware control (like motor drivers or IMUs) strictly to one core.
*   **Avoid Dynamic Allocation:** Creating or destroying memory (`String`, `malloc`, `new`) on both cores simultaneously can corrupt the heap manager. Stick to static arrays and fixed-size buffers whenever possible.
*   **Use Pico SDK Queues for Complex Data:** For passing large structs (like Gamepad data) between cores, rely on the hardware-spinlock protected Pico SDK queues (e.g., `queue_try_add` and `queue_try_remove`).

### 🔍 Other Common Causes of Core Crashes

If your RP2350 board is still experiencing unexplained reboots or hard faults that aren't related to the Serial port or basic race conditions, check for these issues:

1.  **Stack Overflow on Core 1:** Core 1 often has a smaller allocated stack size depending on your core setup. Declaring massive local arrays (e.g., `uint8_t buffer[4096]`) inside `loop1()` or having overly deep recursive functions can blow past the stack boundary and instantly crash the chip.
2.  **Flash Memory Contention (XIP Locking):** The RP2350 runs its code directly from external flash memory (eXecute In Place). If you attempt to save data to the flash/EEPROM using one core, the flash chip locks. If the other core tries to read its next line of code during this lock, it triggers a fatal hard fault. You must pause execution on the secondary core before writing to flash.
3.  **Unpinned Interrupts (IRQs):** If an external interrupt (like an encoder pin change) fires, you must ensure you know which core is handling it. If both cores try to service overlapping IRQs without proper mutex locks, the system will panic.
4.  **Brownouts (Hardware Level):** If the MCU drives motors and a sudden stall draws massive current, the 3.3V rail may dip momentarily. This triggers the RP2350's hardware Brown-Out Detector (BOD), instantly resetting the board. Always ensure your motor power supply is properly isolated or decoupled from your logic circuitry!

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
