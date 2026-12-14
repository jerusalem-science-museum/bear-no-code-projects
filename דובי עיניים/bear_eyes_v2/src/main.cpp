#include <Arduino.h>
#include "config.h"
#include "eye.h"

void setup(void)
{
	Serial.begin(UART_BAUDRATE);
	pinMode(BLINK_PIN, INPUT);
	displayInit();
	sensorsInit();
	idleStart(micros(), IDLE_START_HOLD);  // Start in idle mode
	eyeRender(true);                        // Draw the first frame
}

void loop()
{
	uint32_t now = micros();

	magnetUpdate(now);         // Read sensors, switch mode, set target in magnet mode
	if (!magnetMode)
		idleUpdate(now);       // Idle mode picks its own targets

	eyePhysics(frameDt(now));  // Move the eye smoothly toward the target
	eyeRender();               // Redraw only if something changed
}
