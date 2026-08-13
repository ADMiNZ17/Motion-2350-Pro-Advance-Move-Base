#ifndef VIRTUAL_I2C_H
#define VIRTUAL_I2C_H

#include <Arduino.h>

// Global variables to hold the virtualized motor commands from ROS2
extern volatile int rosTargetLeft;
extern volatile int rosTargetRight;
extern volatile unsigned long lastRosCommandMs;

void initVirtualI2C();
//void loopVirtualI2C();

#endif