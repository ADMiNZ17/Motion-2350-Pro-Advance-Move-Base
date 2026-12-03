#include "Config.h"
#include "Gamepad.h"
#include "Motors.h"
#include "VirtualI2C.h"
#include "hardware/clocks.h"
#include "hardware/watchdog.h"
#include <Adafruit_NeoPixel.h>
#include <atomic>
#include "pico/mutex.h"

#define BTN_LED0_RESET 20
#define BTN_LED1_RESET 21

// Kept intact until VirtualI2C.cpp is audited
mutex_t usb_lock;
queue_t controllerQueue;

std::atomic<bool> coreZeroReady{false};
std::atomic<unsigned long> core0Heartbeat{0};
std::atomic<unsigned long> core1Heartbeat{0};

// Setup 2 LEDs on GP23 using the LED_PIN name (Core 0 exclusive)
Adafruit_NeoPixel pixels(2, LED_PIN, NEO_GRB + NEO_KHZ800);

// ==========================================
// CORE 0: Native USB Device (ROS) & Watchdog
// ==========================================
void setup() {
  mutex_init(&usb_lock);

  pinMode(BTN_LED0_RESET, INPUT_PULLUP);
  pinMode(BTN_LED1_RESET, INPUT_PULLUP);

  initVirtualI2C();

  pixels.begin();
  pixels.setBrightness(30);
  pinMode(PIN_BUZZER, OUTPUT);
  tone(PIN_BUZZER, 2000, 200);
  delay(220); // Let boot tone finish and release PIO before Core 1 starts PIO-USB

  queue_init(&controllerQueue, sizeof(ControllerState), 1);

  unsigned long bootMs = millis();
  core0Heartbeat = bootMs;
  core1Heartbeat = bootMs;

  watchdog_enable(2000, 1);
  coreZeroReady = true;
}

void loop() {
  #if defined(USE_TINYUSB)
    tud_task();
  #endif

  unsigned long currentMillis = millis();
  core0Heartbeat = currentMillis;

  // Feed the hardware watchdog
  watchdog_update();

  // --- LED 1 (CORE 1 STATUS) MONITORED BY CORE 0 ---
  unsigned long lastHb1 = core1Heartbeat.load();
  if (currentMillis > lastHb1 && (currentMillis - lastHb1 > 5000)) {
    pixels.setPixelColor(1, pixels.Color(255, 0, 0));
    pixels.show();
    delay(10);
    watchdog_reboot(0, 0, 10);
    while (1);
  }

  // --- MANUAL CLEAR FOR LED 1 (DEBOUNCED, NON-BLOCKING) ---
  static unsigned long lastBtn1Time = 0;
  if (digitalRead(BTN_LED1_RESET) == LOW && (currentMillis - lastBtn1Time >= 200)) {
    lastBtn1Time = currentMillis;
    pixels.setPixelColor(1, pixels.Color(0, 0, 0));
    pixels.show();
  }

  // --- MANUAL CLEAR FOR LED 0 (DEBOUNCED, NON-BLOCKING) ---
  static unsigned long lastBtn0Time = 0;
  if (digitalRead(BTN_LED0_RESET) == LOW && (currentMillis - lastBtn0Time >= 200)) {
    lastBtn0Time = currentMillis;
    pixels.setPixelColor(0, pixels.Color(0, 0, 0));
    pixels.show();
  }

  // --- NON-BLOCKING WINDOWS INSERT JINGLE ---
  static int toneStep = 0;
  static unsigned long toneStartTime = 0;

  if (playInsertTone) {
    playInsertTone = false;
    toneStep = 1;
    toneStartTime = currentMillis;
  }

  if (toneStep == 1) {
    tone(PIN_BUZZER, 392, 100);
    toneStep = 2;
  } else if (toneStep == 2 && (currentMillis - toneStartTime > 120)) {
    tone(PIN_BUZZER, 587, 100);
    toneStep = 3;
  } else if (toneStep == 3 && (currentMillis - toneStartTime > 240)) {
    tone(PIN_BUZZER, 784, 150);
    toneStep = 0;
  }

  delay(1);
}

// ==========================================
// CORE 1: PIO USB Host (Gamepad) & Motor Kinematics
// ==========================================
void setup1() {
  while (!coreZeroReady) {
    delay(10);
  }
  initMotorTask();
  initGamepadTask();
  core1Heartbeat = millis();
}

void loop1() {
  unsigned long currentMillis = millis();
  core1Heartbeat = currentMillis;

  uint32_t owner;
  if (mutex_try_enter(&usb_lock, &owner)) {
    loopGamepadTask();
    loopMotorTask();
    mutex_exit(&usb_lock);
  }

  // --- CORE 0 STALL MONITOR (NO NEOPIXEL ACCESS FROM CORE 1) ---
  unsigned long lastHb0 = core0Heartbeat.load();
  if (currentMillis > lastHb0 && (currentMillis - lastHb0 > 1000)) {
    watchdog_reboot(0, 0, 10);
    while (1);
  }

  delay(1);
}