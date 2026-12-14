#define MOTOR 3
#define SENSOR 5

bool isMotorRunning = false;

void TURN_ON_MOTOR() {
   // התנעה ממהירות 90 למניעת Stall וזרם קצר
    digitalWrite(MOTOR, HIGH);
    isMotorRunning = true;
}

void stopSystem() {
    analogWrite(MOTOR, 0); // עצירת ה-PWM
    isMotorRunning = false;
}
const unsigned long BAUDERATE = 115200;

void setup() {
    digitalWrite(MOTOR, LOW); 
    pinMode(MOTOR, OUTPUT);
    digitalWrite(MOTOR, LOW);

    pinMode(SENSOR, INPUT_PULLUP);
    digitalWrite(SENSOR, HIGH);

    stopSystem();
    Serial.begin(BAUDERATE);
    Serial.println("init.");

}

void loop() {
   /*  if (!isMotorRunning && digitalRead(SENSOR) == HIGH) {
        stopSystem();        
    } 
*/
    //Serial.println("after stop.");
    // הנעה רכה - מעלה את המתח בהדרגה ומטעין את הקבל הגדול לאט ובבטחה
    if (!isMotorRunning && digitalRead(SENSOR) == LOW) {
        delay(50);
        Serial.println("Magnet detected - Starting motor");
        TURN_ON_MOTOR();
        delay(1000);
        stopSystem();
        delay(1000);
    }
}
