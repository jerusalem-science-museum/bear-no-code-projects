#include "FONCTION_and_CONST.h"

void TURN_ON_MOTOR() {
   // התנעה ממהירות 90 למניעת Stall וזרם קצר 
    for (int speed = 120; speed <= 255; speed += 5) {
        analogWrite(MOTOR, speed);
        delay(15); 
    }
    analogWrite(MOTOR, 255); // עבודה ב-100% עוצמה ב-PWM
    Serial.println("Starting motor");  
    isMotorRunning = true;
}

// Function implementation: Read and debounce magnetic sensor
bool PRESS_BUTTON() {
    if (digitalRead(SENSOR) == LOW && check == LOW) {
        check = HIGH;
        delay(time_bouncing);
    }
    if (digitalRead(SENSOR) == HIGH && check == HIGH) {
        check = LOW;
        return HIGH;
    }
    return LOW;
}

// Function implementation: Infinite error blink loop
void BLINK_FLAG(unsigned int DELAY_BLINK) {
    while(1) {
        digitalWrite(LED_SWITCH, HIGH);
        delay(DELAY_BLINK);
        digitalWrite(LED_SWITCH, LOW);
        delay(DELAY_BLINK);
    }
}

void logEvent(const char* message) {
    File logFile = SD.open("log.txt", FILE_WRITE);
    if (logFile) {
        logFile.print(millis());
        logFile.print(" ms ; ");
        logFile.println(message);
        logFile.close();
    } else {
        Serial.println("Erreur d'écriture sur la carte SD.");
        digitalWrite(LED_SD_CARD, HIGH);
    }
}

// Function implementation: Stop motor and switch lamp
void stopSystem() {
    analogWrite(MOTOR, 0);
    digitalWrite(LED_SWITCH, LOW);
    Serial.println("Stopping motor");
    isMotorRunning = false;
}
