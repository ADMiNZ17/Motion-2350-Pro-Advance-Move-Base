#include "Config.h"
#include "Gamepad.h"
#include "Motors.h"
#include "VirtualI2C.h"
#include "hardware/clocks.h"
#include "hardware/watchdog.h" 
#include <Adafruit_NeoPixel.h>
#include <atomic> // <-- New optimization for dual-core synchronization

queue_t controllerQueue;
/*volatile bool coreZeroReady = false; 
volatile unsigned long core1Heartbeat = 0; */ //Un-optimize for dual-core synchronization
// Use std::atomic to create a hardware-safe memory barrier between cores
std::atomic<bool> coreZeroReady{false}; 
std::atomic<unsigned long> core1Heartbeat{0};

// Setup 2 LEDs on GP23 using the LED_PIN name
Adafruit_NeoPixel pixels(2, LED_PIN, NEO_GRB + NEO_KHZ800);

// ==========================================
// CORE 0: Motor Physics & Watchdog LEDs
// ==========================================
void setup() {
  Serial.begin(115200);

  initVirtualI2C();
  
  pixels.begin();
  pixels.setBrightness(30); 
  pixels.clear();
  pixels.show();

  pinMode(PIN_BUZZER, OUTPUT);
  // Play a quick 2000Hz beep for 200ms on startup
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
  coreZeroReady = true; 
}

void loop() {
  loopMotorTask();

  // --- ARGB WATCHDOG INDICATORS ---
  unsigned long currentMillis = millis();
  unsigned long timeSinceLastHeartbeat = currentMillis - core1Heartbeat;

  // LED 0 (Core 0 Status) - Quick Blue pulse 
  if (currentMillis % 1000 < 5) {
    pixels.setPixelColor(0, pixels.Color(0, 0, 255)); 
  } else {
    pixels.setPixelColor(0, pixels.Color(0, 0, 0)); 
  }

  // LED 1 (Core 1 Status) - Watchdog & Auto-Reset Logic
  if (timeSinceLastHeartbeat > 2000) {
    // CRITICAL: 2 seconds have passed. Force a hardware reset!
    pixels.setPixelColor(1, pixels.Color(255, 255, 255)); 
    pixels.show();
    delay(50); 
    
    // Trigger the RP2350 Hardware Watchdog Reboot
    watchdog_reboot(0, 0, 0);
    while (true); 
    
  } else if (timeSinceLastHeartbeat > 1000) {
    // 1 second has passed: Core 1 crashed! Solid Red warning.
    pixels.setPixelColor(1, pixels.Color(255, 0, 0)); 
  } else {
    // Healthy Core 1 Pulse 
    if (currentMillis % 1000 < 5) {
      pixels.setPixelColor(1, pixels.Color(0, 255, 0)); 
    } else {
      pixels.setPixelColor(1, pixels.Color(0, 0, 0)); 
    }
  }
  
  pixels.show();
  delay(10); 

  // --- NON-BLOCKING WINDOWS INSERT JINGLE ---
  static int toneStep = 0;
  static unsigned long toneStartTime = 0;

  if (playInsertTone) {
      playInsertTone = false;
      toneStep = 1;
      toneStartTime = currentMillis;
  }

  if (toneStep == 1) {
      tone(PIN_BUZZER, 392, 100); // Note 1: G4
      toneStep = 2;
  } else if (toneStep == 2 && (currentMillis - toneStartTime > 120)) {
      tone(PIN_BUZZER, 587, 100); // Note 2: D5
      toneStep = 3;
  } else if (toneStep == 3 && (currentMillis - toneStartTime > 240)) {
      tone(PIN_BUZZER, 784, 150); // Note 3: G5
      toneStep = 0; // Sequence finished
  }
}

// ==========================================
// CORE 1: Dedicated USB Host
// ==========================================
void setup1() {
  while (!coreZeroReady) {
    delay(10);
  }
  
  // Initialize the heartbeat so we don't trigger a reset on startup
  core1Heartbeat = millis(); 
  initGamepadTask();
}

void loop1() {
  // Directly update the atomic heartbeat
  core1Heartbeat = millis(); 
  loopGamepadTask(); 
  yield(); 
}
