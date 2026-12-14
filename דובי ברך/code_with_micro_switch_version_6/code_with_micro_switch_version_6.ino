#include "FONCTION_and_CONST.h"

File logFile; // File object for logging events

void setup() {
    Serial.begin(BAUDERATE);
    // 1. נעילה אקטיבית של המנוע ל-LOW במילי-שנייה הראשונה לעליית הבקר!
    // 2. הגדרת שאר הפינים
    pinMode(MICRO_SW, INPUT_PULLUP);
    pinMode(SENSOR, INPUT_PULLUP);
    analogWrite(MOTOR, 0);
    pinMode(MOTOR, OUTPUT);
    analogWrite(MOTOR, 0);
    pinMode(LED_SWITCH, OUTPUT);
    //pinMode(LED_SD_CARD, OUTPUT);
    pinMode(LED_SENSOR, OUTPUT);

    // 3. עצירה ואיפוס משתנים מלא

    // 4. אתחול תקשורת סריאלית
   
    
/* 
    // Initialize the SD card
    Serial.println("Initializing SD card...");
    if (!SD.begin(CHIPSELECT)) {
        Serial.println("SD card initialization failed!");
        digitalWrite(LED_SD_CARD, HIGH);
    } else {
        Serial.println("SD card successfully initialized.");
        //logEvent("SD card successfully initialized.");
        digitalWrite(LED_SD_CARD, LOW);
    }
*/
    Serial.println("init.");
    //logEvent("init");
    time_log = millis();
    
}

void loop() {
    /* */
    delay(200); 

    // 1. הפעלת המנוע מזהוי מגנט (כשהמנוע כבוי)
    if (!isMotorRunning && digitalRead(SENSOR) == LOW) {
    // בדיקה נוספת לאחר ה-delay לוודא שהאות עדיין יציב
        Serial.println("Magnet detected - Starting motor");
        TURN_ON_MOTOR();
        time_to_secure = millis();          
    } 
    
    // 2. בזמן שהמנוע פעיל
    if (isMotorRunning) {
        // שלב א': זיהוי שהמיקרוסוויץ' נלחץ במהלך התנועה (LOW = לחוץ)
        if (digitalRead(MICRO_SW) == LOW) {
            stopSystem();
            Serial.println("Microswitch pressed - Motor stopped");
        }
        
        // הגנת בטיחות: עברו 10 שניות והמנגנון לא סיים/נתקע
        if (millis() - time_to_secure > RESET_TIME_SECURE) {
            stopSystem();
            Serial.println("Safety Timeout - Motor stopped");
        }
    } 
    
    delay(20);
}