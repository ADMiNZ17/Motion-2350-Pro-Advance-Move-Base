#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>
#include "pico/util/queue.h"
#include <atomic>

// --- CYTRON MOTION 2350 PRO 4WD PINOUT ---
const int PIN_M1_PWM = 8;  const int PIN_M1_DIR = 9;  
const int PIN_M2_PWM = 10; const int PIN_M2_DIR = 11; 
const int PIN_M3_PWM = 12; const int PIN_M3_DIR = 13; 
const int PIN_M4_PWM = 14; const int PIN_M4_DIR = 15; 
const int PIN_KICKER = 7; 
//const int PIN_BUZZER = 22; //Dont need to re-define this, as it is already defined in the Cytron library.

// Rename to avoid conflict with Cytron's built-in macros
const int LED_PIN = 23; 

struct ControllerState {
    int throttle;
    int steer;    
    int clutch;
    bool kick;
    bool turbo;   
};

// --- IPC SHARED MEMORY ---
extern queue_t controllerQueue;  
extern std::atomic<bool> coreZeroReady; //extern volatile bool coreZeroReady; 
extern std::atomic<unsigned long> core1Heartbeat; //extern volatile unsigned long core1Heartbeat;
extern volatile bool playInsertTone;

//#include <pico/mutex.h>
//extern mutex_t usb_lock;
#endif

