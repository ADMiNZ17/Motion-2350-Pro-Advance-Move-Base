#include "Gamepad.h"
#include "Config.h"
#include "pio_usb.h"
#include <Adafruit_TinyUSB.h>

Adafruit_USBH_Host USBHost;

// --- GULIKIT / NINTENDO HANDSHAKE VARIABLES ---
volatile bool needsHandshake = false;
uint8_t hs_dev_addr = 0;
uint8_t hs_instance = 0;
int handshakeStep = 0;
unsigned long lastHsTime = 0;

void initGamepadTask() {
  pio_usb_configuration_t pio_cfg = PIO_USB_DEFAULT_CONFIG;
  pio_cfg.pin_dp = 24; 
  USBHost.configure_pio_usb(1, &pio_cfg);
  USBHost.begin(1);
}

void loopGamepadTask() {
  USBHost.task(); 

  // --- THE 4-STEP NINTENDO WAKE-UP SEQUENCE ---
  if (needsHandshake) {
    if (millis() - lastHsTime > 50) {
       if (handshakeStep == 0) {
           uint8_t hs1[1] = {0x02};
           tuh_hid_send_report(hs_dev_addr, hs_instance, 0x80, hs1, 1);
           handshakeStep = 1;
       } else if (handshakeStep == 1) {
           uint8_t hs2[1] = {0x03};
           tuh_hid_send_report(hs_dev_addr, hs_instance, 0x80, hs2, 1);
           handshakeStep = 2;
       } else if (handshakeStep == 2) {
           uint8_t hs3[1] = {0x04};
           tuh_hid_send_report(hs_dev_addr, hs_instance, 0x80, hs3, 1);
           handshakeStep = 3;
       } else if (handshakeStep == 3) {
           uint8_t modeCommand[11] = {0x00, 0x00, 0x01, 0x40, 0x40, 0x00, 0x01, 0x40, 0x40, 0x03, 0x30};
           tuh_hid_send_report(hs_dev_addr, hs_instance, 0x01, modeCommand, 11);
           needsHandshake = false; 
           handshakeStep = 0;
       }
       lastHsTime = millis();
    }
  }
}

void tuh_hid_mount_cb(uint8_t dev_addr, uint8_t instance, uint8_t const* desc_report, uint16_t desc_len) {
  uint16_t vid, pid;
  tuh_vid_pid_get(dev_addr, &vid, &pid);
  Serial.printf("\n[USB CONNECTED] Address: %d | VID: 0x%04X | PID: 0x%04X\n", dev_addr, vid, pid);

  if (vid == 0x057E) {
    hs_dev_addr = dev_addr;
    hs_instance = instance;
    needsHandshake = true;
    handshakeStep = 0;
    lastHsTime = millis();
  }
  tuh_hid_receive_report(dev_addr, instance);
}

void tuh_hid_umount_cb(uint8_t dev_addr, uint8_t instance) {
  Serial.printf("\n[USB DISCONNECTED] Address: %d\n", dev_addr);
  needsHandshake = false; 
  
  ControllerState deadState = {0, 0, 0, false, false};
  queue_try_add(&controllerQueue, &deadState);
}

void tuh_hid_report_received_cb(uint8_t dev_addr, uint8_t instance, uint8_t const* report, uint16_t len) {
  ControllerState newState = {0, 0, 0, false, false};
  bool validData = false;

  // 1. GENERIC PS2 PARSER
  if (len == 9) {
    int leftStickX  = report[3]; 
    int leftStickY  = report[4]; 
    int rightStickX = report[5]; 
    
    int mappedThrottle = 0, mappedSpin = 0, mappedCorner = 0;
    
    if (abs(leftStickY - 128) > 10)  mappedThrottle = map(leftStickY, 0, 255, -255, 255); 
    if (abs(leftStickX - 128) > 10)  mappedSpin   = map(leftStickX, 0, 255, -255, 255); 
    if (abs(rightStickX - 128) > 10) mappedCorner = map(rightStickX, 0, 255, -255, 255); 

    // --- PS2 STRICT D-PAD OVERRIDE (Based on sniffed hex data) ---
    uint8_t hat = report[2];
    if (hat == 0x00) mappedThrottle = -255;      // Up (Negative goes forward)
    else if (hat == 0x04) mappedThrottle = 255;  // Down (Positive goes backward)
    else if (hat == 0x06) mappedSpin = -255;     // Left
    else if (hat == 0x02) mappedSpin = 255;      // Right

    newState.throttle = mappedThrottle;
    newState.steer    = constrain(mappedSpin + mappedCorner, -255, 255);
    
    newState.kick   = (report[0] == 0x80); 
    newState.turbo  = (report[7] > 128);   
    newState.clutch = report[8];           
    validData = true;
  } 
  
  // 2. GULIKIT / XINPUT PARSER 
  else if (len == 20) {
    int16_t leftStickX  = (int16_t)(report[6] | (report[7] << 8)); 
    int16_t leftStickY  = (int16_t)(report[8] | (report[9] << 8)); 
    int16_t rightStickX = (int16_t)(report[10] | (report[11] << 8)); 

    int mappedThrottle = 0, mappedSpin = 0, mappedCorner = 0;

    if (abs(leftStickY) > 4000)  mappedThrottle = map(leftStickY, -32768, 32767, 255, -255); 
    if (abs(leftStickX) > 4000)  mappedSpin   = map(leftStickX, -32768, 32767, -255, 255);
    if (abs(rightStickX) > 4000) mappedCorner = map(rightStickX, -32768, 32767, -255, 255); 
    
    // --- GULIKIT XINPUT D-PAD OVERRIDE ---
    if (report[2] & 0x01) mappedThrottle = -255; 
    if (report[2] & 0x02) mappedThrottle = 255;  
    if (report[2] & 0x04) mappedSpin = -255;     
    if (report[2] & 0x08) mappedSpin = 255;      

    newState.throttle = mappedThrottle;
    newState.steer    = constrain(mappedSpin + mappedCorner, -255, 255);
    
    //newState.kick   = (report[3] & 0x02) != 0;
    newState.kick   = ((report[3] & 0x02) != 0) && ((report[3] & 0x01) != 0);
    newState.clutch = report[4];               
    newState.turbo  = (report[5] > 128);       
    
    validData = true;
  }

  // 3. GULIKIT HYPERLINK / NINTENDO SWITCH PARSER 
  else if (len == 64 && report[0] == 0x30) {
    uint16_t leftX  = report[6] | ((report[7] & 0x0F) << 8);
    uint16_t leftY  = ((report[7] & 0xF0) >> 4) | (report[8] << 4);
    uint16_t rightX = report[9] | ((report[10] & 0x0F) << 8);

    int mappedThrottle = 0, mappedSpin = 0, mappedCorner = 0;

    if (abs((int)leftY - 2048) > 200)  mappedThrottle = map(leftY, 0, 4095, 255, -255); 
    if (abs((int)leftX - 2048) > 200)  mappedSpin   = map(leftX, 0, 4095, -255, 255);
    if (abs((int)rightX - 2048) > 200) mappedCorner = map(rightX, 0, 4095, -255, 255); 

    // --- GULIKIT SWITCH TRUE D-PAD OVERRIDE ---
    if (report[5] & 0x02) mappedThrottle = -255; 
    if (report[5] & 0x01) mappedThrottle = 255;  
    if (report[5] & 0x08) mappedSpin = -255;     
    if (report[5] & 0x04) mappedSpin = 255;      

    newState.throttle = mappedThrottle;
    newState.steer    = constrain(mappedSpin + mappedCorner, -255, 255);
    
    //newState.kick   = (report[3] & 0x40) != 0;
    //newState.kick   = ((report[3] & 0x40) != 0) && ((report[5] & 0x40) != 0);
    newState.kick   = ((report[4] & 0x01) != 0) && ((report[4] & 0x02) != 0);  
    newState.clutch = (report[5] & 0x80) ? 255 : 0;  
    newState.turbo  = (report[3] & 0x80) != 0;       
    
    validData = true;
  }

  // 4. Glink_Controller PARSER (LEN: 27)
  else if (len == 27) {
    int leftStickX  = report[3]; 
    int leftStickY  = report[4]; 
    int rightStickX = report[5]; 
    
    int mappedThrottle = 0, mappedSpin = 0, mappedCorner = 0;
    
    if (abs(leftStickY - 128) > 10)  mappedThrottle = map(leftStickY, 0, 255, -255, 255); 
    if (abs(leftStickX - 128) > 10)  mappedSpin   = map(leftStickX, 0, 255, -255, 255); 
    if (abs(rightStickX - 128) > 10) mappedCorner = map(rightStickX, 0, 255, -255, 255); 

    // --- Glink_Controller D-PAD OVERRIDE ---
    uint8_t hat = report[2];
    if (hat == 0x00) mappedThrottle = -255;      // Up (Negative goes forward)
    else if (hat == 0x04) mappedThrottle = 255;  // Down (Positive goes backward)
    else if (hat == 0x06) mappedSpin = -255;     // Left
    else if (hat == 0x02) mappedSpin = 255;      // Right

    newState.throttle = mappedThrottle;
    newState.steer    = constrain(mappedSpin + mappedCorner, -255, 255);
    
    // --- Glink_Controller ACTION MAPPINGS ---
    newState.kick   = (report[16] > 128);  // R1 Analog trigger operates the kicker
    newState.turbo  = (report[18] > 128);  // R2 Analog trigger operates Turbo Boost
    newState.clutch = report[17];          // L2 Analog trigger handles the Clutch speed reduction
    
    validData = true;
  }

  // --- HARDWARE QUEUE OVERWRITE ---
  if (validData) {
    ControllerState dummy;
    while(queue_try_remove(&controllerQueue, &dummy)); 
    queue_try_add(&controllerQueue, &newState);        
  }

  tuh_hid_receive_report(dev_addr, instance);
}
