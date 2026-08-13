#include "VirtualI2C.h"
#include "Config.h"
#include "tusb.h"
#include <Wire.h>
#include <Adafruit_TinyUSB.h>

Adafruit_USBD_WebUSB usb_vendor; 

// Pins for Hardware Encoders
#define I2C_SDA_PIN 16 //Gray - Blue
#define I2C_SCL_PIN 17 //White - Yellow

volatile int rosTargetLeft = 0;
volatile int rosTargetRight = 0;
volatile unsigned long lastRosCommandMs = 0;

uint8_t pca9685_regs[256] = {0};

// --- i2c-tiny-usb protocol commands (Matched to attinymain.c) ---
#define CMD_ECHO            0
#define CMD_GET_FUNC        1
#define CMD_SET_DELAY       2
#define CMD_GET_STATUS      3
#define CMD_I2C_IO          4
#define CMD_I2C_BEGIN       1
#define CMD_I2C_END         2

#define I2C_M_RD            0x01

// Strict Linux Kernel Protocol Statuses
#define STATUS_IDLE         0
#define STATUS_ADDRESS_ACK  1  
#define STATUS_ADDRESS_NAK  2  

// Global persistent state buffers
static uint8_t i2c_cmd_buf[256];
static uint8_t current_i2c_addr = 0;
static uint16_t current_i2c_len = 0;
static uint8_t last_status = STATUS_ADDRESS_NAK;

static uint16_t echo_val = 0;
static uint32_t func_flags = 0x0EFF0001; 

// Buzzer flags
volatile bool playInsertTone = false;
static bool hasConnectedOnce = false;

// =====================================================================
// NEW: ON-START PHYSICAL I2C DIAGNOSTIC SCANNER
// =====================================================================
void scanPhysicalI2C() {
    Serial.println("\n=============================================");
    Serial.println("[BOOT] SCANNING PHYSICAL I2C BUS (GP16 & GP17)");
    Serial.println("=============================================");
    
    int devicesFound = 0;
    for (byte address = 1; address < 127; address++) {
        Wire.beginTransmission(address);
        byte error = Wire.endTransmission();
        
        if (error == 0) {
            Serial.print("   -> Found physical device at Address: 0x");
            if (address < 16) Serial.print("0");
            Serial.println(address, HEX);
            devicesFound++;
        }
    }
    
    if (devicesFound == 0) {
        Serial.println("   [ERROR] NO PHYSICAL DEVICES FOUND!");
        Serial.println("   Please check 3.3V/5V power and SDA/SCL wiring.");
    } else {
        Serial.print("   -> Total Devices Found: ");
        Serial.println(devicesFound);
    }
    Serial.println("=============================================\n");
}

void initVirtualI2C() {
    USBDevice.setID(0x1C40, 0x0534);
    USBDevice.setManufacturerDescriptor("Till Harbaum");
    USBDevice.setProductDescriptor("i2c-tiny-usb");

    usb_vendor.begin();
    
    // Initialize actual hardware I2C on GP16 & GP17 for the Encoders
    pinMode(I2C_SDA_PIN, INPUT_PULLUP);
    pinMode(I2C_SCL_PIN, INPUT_PULLUP);
    
    Wire.setSDA(I2C_SDA_PIN);
    Wire.setSCL(I2C_SCL_PIN);
    Wire.begin();
    Wire.setClock(100000);
    Wire.setTimeout(50);

    // Give external encoders 200ms to power up before querying them
    delay(200); 
    scanPhysicalI2C();
}

void parsePCA9685Write(uint8_t* data, uint16_t len) {
    if (len < 2) return;
    uint8_t start_reg = data[0];
    
    for (uint16_t i = 1; i < len; i++) {
        pca9685_regs[(start_reg + i - 1) % 256] = data[i];
    }
    
    // Extract raw payload data
    uint16_t left_pwm = pca9685_regs[0x08] | (pca9685_regs[0x09] << 8);
    uint8_t left_dir  = pca9685_regs[0x0D]; 
    uint16_t right_pwm = pca9685_regs[0x10] | (pca9685_regs[0x11] << 8);
    uint8_t right_dir  = pca9685_regs[0x15]; 

    int mappedLeft = map(left_pwm, 0, 4095, 0, 255);
    int mappedRight = map(right_pwm, 0, 4095, 0, 255);

    // 1. Calculate the raw intent from the ROS2 commands
    int rosCommandLeft = (left_dir > 0) ? -mappedLeft : mappedLeft;
    int rosCommandRight = (right_dir > 0) ? -mappedRight : mappedRight;

    // 2. Apply the Hardware Matrix Fix (Flip Forward/Back, Keep Left/Right)
    rosTargetLeft = -rosCommandLeft;
    rosTargetRight = rosCommandRight;
    
    lastRosCommandMs = millis();
}

// =====================================================================
// TINYUSB VENDOR REQUEST HANDLER
// =====================================================================
extern "C" {
bool tud_vendor_control_xfer_cb(uint8_t rhport, uint8_t stage, tusb_control_request_t const * request) {
    uint8_t cmd = request->bRequest;

    if (stage == CONTROL_STAGE_SETUP) {
        
        // Trigger sound on first active I2C connection
        if (!hasConnectedOnce && (cmd >= CMD_I2C_IO && cmd <= CMD_I2C_IO + CMD_I2C_BEGIN + CMD_I2C_END)) {
            playInsertTone = true;
            hasConnectedOnce = true;
        }
        
        switch (cmd) {
            case CMD_ECHO:
                echo_val = request->wValue;
                return tud_control_xfer(rhport, request, (void*)&echo_val, 2);
                
            case CMD_GET_FUNC:
                return tud_control_xfer(rhport, request, (void*)&func_flags, 4);
                
            case CMD_GET_STATUS:
                return tud_control_xfer(rhport, request, (void*)&last_status, 1);
                
            case CMD_SET_DELAY:
                return tud_control_status(rhport, request);
                
            // THE FIX: Catch all 4 combined bitmask variations of the I2C command!
            case CMD_I2C_IO:
            case CMD_I2C_IO + CMD_I2C_BEGIN:
            case CMD_I2C_IO                 + CMD_I2C_END:
            case CMD_I2C_IO + CMD_I2C_BEGIN + CMD_I2C_END: {
                
                current_i2c_addr = request->wIndex & 0x7F; 
                uint16_t flags = request->wValue;          
                current_i2c_len = request->wLength;
                bool send_stop = (cmd & CMD_I2C_END) != 0; // Extract STOP bit flag

                if (flags & I2C_M_RD) {
                    // --- HANDLE INCOMING I2C READ REQUESTS ---
                    if (current_i2c_addr == 0x43 /*|| current_i2c_addr == 0x44*/) {
                        memset(i2c_cmd_buf, 0, current_i2c_len);
                        last_status = STATUS_ADDRESS_ACK;
                    } else {
                        // Query the physical hardware encoder lines
                        size_t read_bytes = Wire.requestFrom((uint8_t)current_i2c_addr, (size_t)current_i2c_len, send_stop);
                        if (read_bytes == current_i2c_len && current_i2c_len > 0) {
                            for (int i = 0; i < current_i2c_len; i++) {
                                i2c_cmd_buf[i] = Wire.read();
                            }
                            last_status = STATUS_ADDRESS_ACK;
                        } else {
                            memset(i2c_cmd_buf, 0, current_i2c_len);
                            last_status = STATUS_ADDRESS_NAK;
                        }
                    }
                    return tud_control_xfer(rhport, request, i2c_cmd_buf, current_i2c_len);
                } else {
                    // --- HANDLE INCOMING I2C WRITE REQUESTS ---
                    if (current_i2c_len == 0) {
                        // 0-Byte Quick Write (This is what i2cdetect uses to find devices!)
                        if (current_i2c_addr == 0x43 /*|| current_i2c_addr == 0x44*/) {
                            last_status = STATUS_ADDRESS_ACK;
                        } else {
                            Wire.beginTransmission(current_i2c_addr);
                            uint8_t err = Wire.endTransmission(send_stop);
                            last_status = (err == 0) ? STATUS_ADDRESS_ACK : STATUS_ADDRESS_NAK;
                        }
                        return tud_control_status(rhport, request);
                    } else {
                        // Payload Write: Setup buffer to absorb incoming data stage payload
                        if (current_i2c_len > sizeof(i2c_cmd_buf)) return false;
                        return tud_control_xfer(rhport, request, i2c_cmd_buf, current_i2c_len);
                    }
                }
            }
            default:
                return false; 
        }
    } else if (stage == CONTROL_STAGE_DATA) { 
        // --- OUT DATA STAGE COMPLETE (Payload fully received) ---
        if ((cmd >= CMD_I2C_IO && cmd <= CMD_I2C_IO + CMD_I2C_BEGIN + CMD_I2C_END) && !(request->wValue & I2C_M_RD)) {
            bool send_stop = (cmd & CMD_I2C_END) != 0;
            
            if (current_i2c_addr == 0x43) {
                parsePCA9685Write(i2c_cmd_buf, current_i2c_len);
                last_status = STATUS_ADDRESS_ACK;
            } /*else if (current_i2c_addr == 0x44) {
                last_status = STATUS_ADDRESS_ACK;
            }*/ else {
                // Relay payload out directly to physical encoder devices
                Wire.beginTransmission(current_i2c_addr);
                Wire.write(i2c_cmd_buf, current_i2c_len);
                uint8_t err = Wire.endTransmission(send_stop);
                last_status = (err == 0) ? STATUS_ADDRESS_ACK : STATUS_ADDRESS_NAK;
            }
        }
        return true;
    }
    return true;
}
}