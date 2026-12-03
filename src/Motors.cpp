#include "Motors.h"
#include "Config.h"
#include "VirtualI2C.h" // Needed for the ROS2 override variables

// --- MOTOR CONTROL VARIABLES ---
const float ACCEL_STEP = 0.25; // 1 Maximum change in speed per loop iteration (tune for responsiveness < ACCEL_STEP < smoothness)
                            // Note: Hawa = 0.35, Aira = 0.25
float currentLeft = 0, currentRight = 0; 

// --- Kicker Mode Configuration Option ---
enum KickerMode {
    KICK_MODE_MANUAL,   // Momentary: HIGH when held, LOW when released
    KICK_MODE_PULSE,    // One-Shot: Fires HIGH for exactly 50ms per button click
    KICK_MODE_LATCHING  // Toggle: Click once for HIGH, click again for LOW
};

// CHANGE THIS LINE to switch your robot's kicker behavior:
KickerMode currentKickerMode = KICK_MODE_LATCHING; 

const unsigned long KICK_PULSE_DURATION = 50; // Pulse duration in milliseconds

void setMotor(int pinA, int pinB, int speed) {
  if (speed > 0) {
    analogWrite(pinA, speed);
    analogWrite(pinB, 0);
  } else if (speed < 0) {
    analogWrite(pinA, 0);
    analogWrite(pinB, abs(speed));
  } else {
    analogWrite(pinA, 0);
    analogWrite(pinB, 0);
  }
}

void initMotorTask() {
  pinMode(PIN_M1_PWM, OUTPUT); pinMode(PIN_M1_DIR, OUTPUT);
  pinMode(PIN_M2_PWM, OUTPUT); pinMode(PIN_M2_DIR, OUTPUT);
  pinMode(PIN_M3_PWM, OUTPUT); pinMode(PIN_M3_DIR, OUTPUT);
  pinMode(PIN_M4_PWM, OUTPUT); pinMode(PIN_M4_DIR, OUTPUT);
  pinMode(PIN_KICKER, OUTPUT);
  digitalWrite(PIN_KICKER, HIGH);
  
  analogWriteFreq(20000); 
}

void loopMotorTask() {
  ControllerState localState = {0, 0, 0, false, false};
  queue_try_peek(&controllerQueue, &localState);

  int targetLeft = 0;
  int targetRight = 0;

  // ==============================================================
  // --- MULTIPLEXER: WHO IS DRIVING? ROS2 OR GAMEPAD? ---
  // ==============================================================
  if (millis() - lastRosCommandMs < 1000) {
      // ----------------------------------------------------------
      // ROS2 IS IN CONTROL (Bypass gamepad physics)
      // ----------------------------------------------------------
      targetLeft = rosTargetLeft;
      targetRight = rosTargetRight;
      
      // NOTE: If ROS2 commands make the robot spin when telling it 
      // to go straight, uncomment the line below to apply the 
      // Physical Fix to ROS2 as well!
      // targetRight = -targetRight; 

  } else {
      // ----------------------------------------------------------
      // GAMEPAD IS IN CONTROL (Apply your custom physics)
      // ----------------------------------------------------------
      // 1. ACKERMANN EMULATION (High-Speed Steering Reduction)
      float throttleFactor = abs(localState.throttle) / 255.0; 
      float steerReduction = 1.0 - (throttleFactor * 0.5); 
      int adjustedSteer = localState.steer * steerReduction;

      // 2. KINEMATIC DIFFERENTIAL MIXING
      targetLeft = localState.throttle + adjustedSteer;
      targetRight = localState.throttle - adjustedSteer;

      // 3. KINEMATIC NORMALIZATION
      int maxSpeed = max(abs(targetLeft), abs(targetRight));
      if (maxSpeed > 255) {
          targetLeft = (targetLeft * 255) / maxSpeed;
          targetRight = (targetRight * 255) / maxSpeed;
      }

      // 4. THE PHYSICAL FIX: Invert the Right Motors!
      targetRight = -targetRight; 

      // 5. 50% SPEED LIMIT / R2 TURBO BOOST
      float speedMultiplier = localState.turbo ? 1.0 : 0.5;
      targetLeft = (int)(targetLeft * speedMultiplier);
      targetRight = (int)(targetRight * speedMultiplier);

      // 6. CLUTCH LOGIC (L2) 
      float clutchFactor = map(localState.clutch, 0, 255, 100, 20) / 100.0;
      targetLeft = constrain(targetLeft * clutchFactor, -255, 255);
      targetRight = constrain(targetRight * clutchFactor, -255, 255);
  }

  // ==============================================================
  // COMMON EXECUTION (Applies smoothly to BOTH ROS2 and Gamepad)
  // ==============================================================

  // 7. PSEUDO-PID SLEW RATE 
  if (targetLeft > currentLeft) currentLeft = min(currentLeft + ACCEL_STEP, (float)targetLeft);
  else if (targetLeft < currentLeft) currentLeft = max(currentLeft - ACCEL_STEP, (float)targetLeft);

  if (targetRight > currentRight) currentRight = min(currentRight + ACCEL_STEP, (float)targetRight);
  else if (targetRight < currentRight) currentRight = max(currentRight - ACCEL_STEP, (float)targetRight);

  // 8. DRIVE HARDWARE
  setMotor(PIN_M1_PWM, PIN_M1_DIR, (int)currentLeft); 
  setMotor(PIN_M3_PWM, PIN_M3_DIR, (int)currentLeft); 
  setMotor(PIN_M2_PWM, PIN_M2_DIR, (int)currentRight);
  setMotor(PIN_M4_PWM, PIN_M4_DIR, (int)currentRight);

  // 9. KICKER Behaviour (Multi-Mode Configuration)
  static unsigned long kickTimer = 0;
  static bool lastKickButtonState = false;
  static bool latchState = false; // Default state is structural LOW (false)

  bool kickPressedNow = localState.kick;
  
  // Edge Detection: True only on the exact loop cycle the button transitions from UP to DOWN
  bool kickJustPressed = (kickPressedNow && !lastKickButtonState); 
  lastKickButtonState = kickPressedNow; // Track button state history

  switch (currentKickerMode) {
      
      case KICK_MODE_MANUAL:
          // Simple momentary execution
          if (kickPressedNow) {
              digitalWrite(PIN_KICKER, HIGH);
          } else {
              digitalWrite(PIN_KICKER, LOW);
          }
          break;

      case KICK_MODE_PULSE:
          // Triggers a fixed-length execution burst on the leading edge down
          if (kickJustPressed) {
              digitalWrite(PIN_KICKER, HIGH);
              kickTimer = millis() + KICK_PULSE_DURATION;
          }
          // Turn off safe-guard automatically once the window expires
          if (millis() >= kickTimer) {
              digitalWrite(PIN_KICKER, LOW);
          }
          break;

      case KICK_MODE_LATCHING:
          // Toggles the locked boolean memory slot every individual click
          if (kickJustPressed) {
              latchState = !latchState; 
          }
          digitalWrite(PIN_KICKER, latchState ? HIGH : LOW);
          break;
  }
}