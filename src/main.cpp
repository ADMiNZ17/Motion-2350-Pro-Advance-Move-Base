#include "Config.h"
#include "Gamepad.h"
#include "Motors.h"
#include "VirtualI2C.h"
#include "hardware/clocks.h"
#include "hardware/watchdog.h" 
#include <Adafruit_NeoPixel.h>
#include <atomic> 

// --- DEBUG MODE TOGGLE ---
// Set to 'true' to disable VirtualI2C and enable Serial profiling
bool debugmode = true; 

queue_t controllerQueue;
std::atomic<bool> coreZeroReady{false}; 
std::atomic<unsigned long> core1Heartbeat{0};
std::atomic<unsigned long> usbTaskTime{0};

// NEW: Startup synchronization flag to prevent false-positive watchdogs!
std::atomic<bool> core1Active{false}; 

// Setup 2 LEDs on GP23 using the LED_PIN name
Adafruit_NeoPixel pixels(2, LED_PIN, NEO_GRB + NEO_KHZ800);

// ==========================================
// CORE 0: Motor Physics & Watchdog LEDs
// ==========================================
void setup() {
  Serial.begin(115200);

  if (debugmode) {
    // Wait up to 3 seconds for the PC Serial Monitor to connect
    unsigned long startWait = millis();
    while (!Serial && millis() - startWait < 3000) { delay(10); }
    Serial.println("\n[SYSTEM] DEBUG MODE ENABLED. Profiling Started.");
  } else {
    initVirtualI2C();
  }
  
  pixels.begin();
  pixels.setBrightness(30); 
  pixels.clear();
  pixels.show();

  pinMode(PIN_BUZZER, OUTPUT);
  tone(PIN_BUZZER, 2000, 200);

  queue_init(&controllerQueue, sizeof(ControllerState), 1);
  
  uint32_t cpu_hz = clock_get_hz(clk_sys);
  if (cpu_hz != 120000000UL && cpu_hz != 240000000UL) {
    while (1) {
      pixels.fill(pixels.Color(255, 0, 0)); 
      pixels.show(); delay(100);
      pixels.clear(); pixels.show(); delay(100);
    }
  }

  initMotorTask();
  
  // Signal Core 1 to start its boot process
  coreZeroReady = true; 
}

void loop() {
  // 1. Profile Motor Task
  unsigned long startMotor = micros();
  loopMotorTask();
  unsigned long motorTime = micros() - startMotor;

  // 2. Profile LED / Watchdog Logic
  unsigned long startLed = micros();
  unsigned long currentMillis = millis();

  // LED 0 (Core 0 Status)
  if (currentMillis % 1000 < 5) {
    pixels.setPixelColor(0, pixels.Color(0, 0, 255)); 
  } else {
    pixels.setPixelColor(0, pixels.Color(0, 0, 0)); 
  }

  // LED 1 (Core 1 Watchdog)
  // FIX: Only evaluate the watchdog AFTER Core 1 has fully initialized!
  if (!core1Active) {
    // Solid Yellow: Waiting for USB Host stack to mount
    pixels.setPixelColor(1, pixels.Color(100, 100, 0)); 
  } else {
    unsigned long timeSinceLastHeartbeat = currentMillis - core1Heartbeat;
    
    if (timeSinceLastHeartbeat > 2000) {
      pixels.setPixelColor(1, pixels.Color(255, 255, 255)); 
      pixels.show();
      
      if (debugmode) {
          Serial.println("\n[CRITICAL] CORE 1 WATCHDOG TIMEOUT! REBOOTING...");
          delay(100);
      }
      
      watchdog_reboot(0, 0, 0);
      while (true); 
    } else if (timeSinceLastHeartbeat > 1000) {
      pixels.setPixelColor(1, pixels.Color(255, 0, 0)); 
    } else {
      if (currentMillis % 1000 < 5) {
        pixels.setPixelColor(1, pixels.Color(0, 255, 0)); 
      } else {
        pixels.setPixelColor(1, pixels.Color(0, 0, 0)); 
      }
    }
  }
  
  pixels.show();
  unsigned long ledTime = micros() - startLed;

  // Jingle Logic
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

  // --- PRINT DEBUG METRICS SAFELY FROM CORE 0 ---
  if (debugmode && core1Active) {
    static unsigned long lastPrint = 0;
    if (currentMillis - lastPrint > 500) {
      Serial.println("\n--- Profiler Data ---");
      Serial.print("loopMotorTask:   "); Serial.print(motorTime); Serial.println(" us");
      Serial.print("loopGamepadTask: "); Serial.print(usbTaskTime); Serial.println(" us");
      Serial.print("ledWatchdogTask: "); Serial.print(ledTime); Serial.println(" us");
      lastPrint = currentMillis;
    }
  }
  
  // Keep loop breathing
  delay(1); 
}

// ==========================================
// CORE 1: Dedicated USB Host
// ==========================================
void setup1() {
  while (!coreZeroReady) {
    delay(10);
  }
  // Do NOT set heartbeat here, otherwise startup delays cause a false timeout!
  initGamepadTask();
}

void loop1() {
  core1Heartbeat = millis(); 
  
  // Signal Core 0 that initialization is completely done and it is safe to run the watchdog
  if (!core1Active) core1Active = true; 
  
  // 3. Profile Gamepad / TinyUSB Polling
  unsigned long startUsb = micros();
  loopGamepadTask();
  usbTaskTime = micros() - startUsb;

  yield(); 
}