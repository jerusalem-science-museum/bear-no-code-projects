#include "FONCTION_and_CONST.h"

// Define microswitch states
bool NC_MICRO_SWITCH = LOW;  // Initialisation ici
bool NO_MICRO_SWITCH = HIGH;

// Timing and system configuration values
const int8_t time_bouncing = 50;
const unsigned long BAUDERATE = 115200;
//const unsigned long ACTIVATION_TIME = 1000;
const unsigned long RESET_TIME_SECURE = 4000; //stop after 10 sec
const unsigned long SET_DAY = 3600000UL * 5UL; // 5 hour in ms to declare a day passed
int16_t MOTOR_DELAY = 15;
//int16_t DELAY_BEFORE_SLEEP = 1000;

// State tracking variables
bool check = LOW;
//unsigned long time_start = 0;
unsigned long time_to_secure = 0;
unsigned long time_log = 0;
//bool flag_first_press = HIGH;
//bool flag_led_on = HIGH;
bool magnetTriggered = (digitalRead(SENSOR) == LOW);
bool microswitchPressed = (digitalRead(MICRO_SW) == LOW); // LOW = switch is pressed
bool isMotorRunning = false;


