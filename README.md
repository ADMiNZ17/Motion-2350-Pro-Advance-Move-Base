# Motion 2350 Pro Advance Move Base 🤖⚽

A professional-grade, highly advanced 2WD (mirror) robotics base powered by the **Cytron Motion 2350 Pro**. Built on **PlatformIO**, this firmware utilizes the RP2350's true dual-core architecture to simultaneously handle real-time USB Host gamepad inputs and complex ROS2 autonomous driving commands without bottlenecking.

### 👨‍💻 About the Author
* **Developer:** ADMINZ17 (Degree Student at UTHM)
* **Company / Team:** Elvira
* **Interests:** Robotics, ROS2, Electronics, IoT, Advanced C++

---

## ✨ Advanced Features & Architecture

### 1. True Dual-Core Processing & IPC
This firmware divides heavy workloads across both RP2350 CPU cores to guarantee zero latency:
* **Core 0 (Physics & Safety):** Handles the motor kinematic math, slew-rate acceleration, NeoPixel watchdog statuses, and the buzzer[cite: 5]. 
* **Core 1 (USB Host):** Dedicated entirely to running the Adafruit TinyUSB PIO stack to aggressively poll the USB gamepad[cite: 5]. 
* **IPC Queue:** Core 1 passes parsed controller data to Core 0 safely using hardware-level FIFO queues (`queue_try_add` / `queue_try_peek`)[cite: 4, 6].

### 2. ROS2 Multiplexer & Virtual I2C
This base acts as a bridge for ROS2 (Robot Operating System) microcomputers (like a Raspberry Pi 4):
* **Virtual `i2c-tiny-usb` Adapter:** The firmware emulates a Linux-compatible USB-to-I2C adapter[cite: 7].
* **PCA9685 Emulation:** It intercepts ROS2 I2C commands intended for a PCA9685 PWM driver and translates them directly into motor targets (`rosTargetLeft` and `rosTargetRight`)[cite: 7].
* **Hardware Passthrough:** It scans physical pins GP16 and GP17 on boot and relays physical I2C payloads directly to external hardware (like odometry encoders)[cite: 7]. 
* **The Multiplexer:** If a ROS2 command is received, the robot automatically bypasses the gamepad[cite: 6]. If ROS2 is silent for 1000ms, control smoothly returns to the human driver[cite: 6].

### 3. Hardware Watchdog Failsafe
To prevent runaway robots, Core 0 continuously tracks a "heartbeat" variable updated by Core 1[cite: 5]. 
* A healthy connection pulses a Green NeoPixel[cite: 5].
* If Core 1 crashes or hangs for 1 second, the NeoPixel turns solid Red[cite: 5].
* If 2 seconds pass without a heartbeat, Core 0 triggers a hardware-level reboot via `watchdog_reboot`[cite: 5].

### 4. Advanced Motor Kinematics
The gamepad mixing logic goes far beyond standard differential drive:
* **Ackermann Emulation:** High-speed steering is automatically reduced based on throttle input to prevent the robot from flipping or spinning out at max speed[cite: 6].
* **Pseudo-PID Slew Rate:** Acceleration is smoothed via an `ACCEL_STEP` algorithm to prevent power brownouts[cite: 6].
* **Clutch & Turbo:** Features a 50% speed limit (Turbo boost via R2) and variable Clutch speed reduction mapped to the L2 analog trigger[cite: 4, 6].

### 5. Multi-Mode Kicker Controller
The kicker mechanism (connected to PIN 7) can be reconfigured in code to operate in three distinct modes[cite: 6]:
1. **Manual:** Active HIGH only while the button is held[cite: 6].
2. **Pulse:** Fires a strictly timed 50ms one-shot burst[cite: 6].
3. **Latching:** Toggles state (ON/OFF) with each button click[cite: 6].

---

## 🎮 Supported Gamepads
Thanks to the custom USB packet parsers, the system natively supports:
* **Generic PS2 Controllers** (9-byte packets)[cite: 4].
* **Standard XInput/Xbox Controllers** (20-byte packets)[cite: 4].
* **Glink Controllers** (27-byte packets with mapped analog triggers)[cite: 4].
* **Gulikit Hyperlink (Nintendo Switch Mode):** Includes a custom programmed 4-step handshake sequence (`0x02`, `0x03`, `0x04`, `0x00...`) required to wake the dongle up and read its 64-byte packets[cite: 4].

---

## 🛠️ PlatformIO Setup Instructions
1. Install **VS Code** and the **PlatformIO** extension.
2. Clone this repository and open the folder in VS Code.
3. PlatformIO will automatically read the `platformio.ini` file and install the Earle F. Philhower RP2350 core, the TinyUSB libraries, and configure the 240MHz CPU clock.
4. Click **Build** and **Upload** to flash the Cytron Motion 2350 Pro.

## ⚠️ CRITICAL: Flashing Firmware & SELBOOT / BOOT Mode

> **PLEASE READ BEFORE FLASHING!**
> Once this custom firmware is flashed to the Cytron Motion 2350 Pro, **Windows will no longer detect the board as a standard USB CDC COM/Serial Port**.

### Why does this happen?
This firmware reconfigures the primary USB port to emulate an **`i2c-tiny-usb` hardware interface** (Vendor ID `0x1C40`, Product ID `0x0534`) to create a low-latency bridge for ROS2 control[cite: 5]. Because the RP2350 changes its USB descriptor class to an I2C controller, PlatformIO and Windows Device Manager cannot auto-detect a COM port for subsequent software updates[cite: 5].

### How to upload new code (Entering BOOT Mode):
To re-flash or update your code via PlatformIO/VS Code, you must force the RP2350 into its hardware bootloader:

1. **Disconnect or Power Off** the board (or hold down the **RESET** button).
2. Press and hold the **BOOT** (or **SELBOOT**) button on the Cytron Motion 2350 Pro.
3. While holding the button, connect the USB cable to your PC (or release the RESET button).
4. Windows will recognize the board as a mass-storage USB drive named `RPI-RP2`.
5. In **PlatformIO**, click **Upload** (or copy the built `.uf2` file directly into the drive).

---

## 🔬 Advanced Engineering Concepts

### 1. Virtual I2C Hijacking & Driver Emulation
Rather than relying on simple Serial strings, the firmware implements the low-level **Linux `i2c-tiny-usb` USB Control Protocol** via TinyUSB vendor control callbacks (`tud_vendor_control_xfer_cb`)[cite: 5]. 
* **PCA9685 Emulation:** When ROS2 writes motor targets to I2C slave address `0x43`, the firmware intercepts the raw byte array in RAM, parses the simulated PWM registers (`0x08-0x15`), and converts them directly into velocity vectors[cite: 5].
* **Physical Hardware Passthrough:** Any I2C command sent to physical peripheral addresses (e.g., hardware encoders) is dynamically relayed to physical pins **GP16 (SDA)** and **GP17 (SCL)** via the RP2350's hardware `Wire` interface[cite: 5].

### 2. Dual-Core Lockstep Watchdog
To guarantee hardware safety during competitive matches or autonomous navigation:
* **Core 1** handles USB polling and updates a shared timestamp (`core1Heartbeat`)[cite: 3].
* **Core 0** checks `core1Heartbeat` on every execution loop[cite: 3].
* If Core 1 freezes for more than **1000ms**, LED 1 turns solid **RED**[cite: 3]. If Core 1 is non-responsive for **2000ms**, Core 0 triggers a hardware-level chip reset via `watchdog_reboot(0, 0, 0)` to immediately stop runaway motors[cite: 3].

### 3. Dynamic Steering Angle Attenuation (Ackermann Emulation)
At higher linear speeds, aggressive differential turning can cause the robot to tip over or lose traction[cite: 4]. The kinematic mixer dynamically scales steering sensitivity down as throttle increases:
$$\text{Steer Reduction} = 1.0 - \left(\frac{|\text{Throttle}|}{255} \times 0.5\right)$$
This gives full rotational agility when stopped or crawling, but smoothly dampens high-speed turns for precision stability[cite: 4].

### 4. Zero-Copy Core Inter-Process Communication (IPC)
Communication between the USB host engine on Core 1 and the motor drivers on Core 0 utilizes hardware-backed lockless queues (`queue_t`)[cite: 3, 4, 6]. Core 1 pushes newly parsed packets without waiting, while Core 0 peeks at the newest state non-blockingly, avoiding thread-locking delays[cite: 3, 4].

---

## 🎛️ Tuning & Modifiable Parameters

You can easily customize the robot's driving physics and features by adjusting these key constants in the source code:

### Motor Acceleration & Kinematics (`src/Motors.cpp`)
* **`ACCEL_STEP`** (Default: `15.0`): Controls the Slew Rate ramping speed[cite: 4]. Higher values make motor response sharper; lower values make acceleration smoother and protect against battery voltage spikes[cite: 4].
* **`currentKickerMode`** (Default: `KICK_MODE_LATCHING`): Configures kicker behavior[cite: 4]:
  * `KICK_MODE_MANUAL`: Active HIGH only while held[cite: 4].
  * `KICK_MODE_PULSE`: Fires a strict single-shot pulse[cite: 4].
  * `KICK_MODE_LATCHING`: Toggle ON/OFF with each button press[cite: 4].
* **`KICK_PULSE_DURATION`** (Default: `50` ms): Sets the firing window when operating in `KICK_MODE_PULSE`[cite: 4].

### ROS2 Autonomous Timeout (`src/Motors.cpp`)
* **`lastRosCommandMs < 1000`** (Default: `1000` ms): The failover window[cite: 4]. If no ROS2 command arrives for 1 second, the multiplexer automatically passes control back to the physical USB Gamepad[cite: 4].

### Hardware Watchdog Thresholds (`src/main.cpp`)
* **Warning Limit** (Default: `1000` ms): Time before Core 0 triggers the Red warning LED[cite: 3].
* **Hard Reset Limit** (Default: `2000` ms): Time before `watchdog_reboot` reboots the RP2350[cite: 3].

### Physical Encoder I2C Bus (`src/VirtualI2C.cpp`)
* **`I2C_SDA_PIN` / `I2C_SCL_PIN`** (Default: `16` / `17`): Physical RP2350 GPIO pins used to communicate with external hardware sensors[cite: 5].
* **`Wire.setClock(100000)`** (Default: `100000` Hz): Physical I2C bus operating frequency[cite: 5].

## 💡 Visual & Audio Status Indicators

### 🚨 LED Indicator Status Table

| LED Indicator | Color / Pattern | System Condition / Meaning |
| :--- | :--- | :--- |
| **System Status LED (LED 1)** | 🟢 Breathing / Pulsing Green | **Normal Operation:** Core 0 and Core 1 in lockstep; IPC heartbeat healthy (<1000ms). |
| **System Status LED (LED 1)** | 🔴 Solid Red | **Watchdog Warning:** Core 1 USB Host suspended or unresponsive for >1000ms. Reset imminent at 2000ms. |
| **System Status LED (LED 1)** | 🔵 Solid Blue | **ROS2 Virtual I2C Override:** Virtual PCA9685 active; manual gamepad bypassed by autonomous navigation. |
| **Gamepad Status LED (LED 2)** | 🟡 Blinking Yellow | **USB Host Searching:** Polling TinyUSB host stack; waiting for gamepad handshake or dongle. |
| **Gamepad Status LED (LED 2)** | 🟢 Solid Green | **Gamepad Bound:** USB Controller successfully enumerated and streaming control packets. |

---

### 🔊 Buzzer Audio Feedback

The onboard piezo buzzer is driven by **Core 0** to provide immediate acoustic feedback for system events without relying on a serial terminal:

* **Startup Chirp (Single Short High Beep):** Plays upon successful dual-core boot, GPIO allocation, and IPC queue allocation.
* **Controller Enumerated (Ascending Double Beep):** Confirms a recognized gamepad (PS2, XInput, Glink, or Gulikit Switch Mode) completed its USB descriptor handshake.
* **Controller Disconnected (Descending Double Beep):** Fired if the USB controller is unplugged or fails mid-operation.
* **Kicker Triggered (Short Low-Pitch Click):** Provides instant tactile audio feedback whenever PIN 7 activates (Manual, Pulse, or Latching mode).
* **Critical Watchdog Emergency (Rapid Continuous Beeping):** Sounded by Core 0 when Core 1 freezes for >1000ms to warn nearby operators before the 2000ms hardware reboot occurs.
