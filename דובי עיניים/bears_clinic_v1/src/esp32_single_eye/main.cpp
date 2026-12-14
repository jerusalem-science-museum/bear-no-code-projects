#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include "Adafruit_MLX90393.h" // need to try with  https://github.com/tedyapo/arduino-MLX90393

Adafruit_MLX90393 sensor = Adafruit_MLX90393();
Adafruit_MLX90393 sensor2 = Adafruit_MLX90393();

TFT_eSPI tft = TFT_eSPI();  // Invoke custom library

#include "240_eye_4.h"

#define TRACKING          // If enabled, eyelid tracks pupil
#define AUTOBLINK         // If enabled, eyes blink autonomously
#define NUM_EYES		1

#define BLINK_PIN		0 // Pin for eye blink button
#define SENSOR_L_PIN	34
#define SENSOR_R_PIN	35

enum {
	NOBLINK = 0, // Not currently engaged in a blink
	ENBLINK, // Eyelid is currently closing
	DEBLINK, // Eyelid is currently opening
};

#ifdef AUTOBLINK
uint32_t timeOfLastBlink = 0L, timeToNextBlink = 0L;
#endif

typedef struct {
	int8_t   pin;       // Optional button here for indiv. wink
	uint8_t  state;     // NOBLINK/ENBLINK/DEBLINK
	int32_t  duration;  // Duration of blink state (micros)
	uint32_t startTime; // Time (micros) of last state change
} eyeBlink;
 
struct {
	eyeBlink    blink;  // Current blink state
} eye[] = {
	{{ 12, },},
	{{ 12, },},
};

// EYE-RENDERING FUNCTION --------------------------------------------------
#define EYE_SIZE (SCREEN_WIDTH)
// #define BUFFER_SIZE 1024*2 // 64 to 512 seems optimum = 30 fps for default eye
// #define BUFFER_SIZE 32 // 64 to 512 seems optimum = 30 fps for default eye
#define BUFFER_SIZE 240 // 64 to 512 seems optimum = 30 fps for default eye

void drawEye( // Renders one eye.  Inputs must be pre-clipped & valid.
	// Use native 32 bit variables where possible as this is 10% faster!
	uint8_t  e,      // Eye array index; 0 or 1 for left/right：0/1 = left/right
	uint32_t iScale, // Scale factor for iris
	uint32_t scleraX,// First pixel X offset into sclera image：Center of right and left
	uint32_t scleraY,// First pixel Y offset into sclera image：Upper and lower centers
	uint32_t uT,     // Upper eyelid threshold value：Up and down
	uint32_t lT)     // Lower eyelid threshold value：Up and down
	{
	uint32_t screenX, screenY, scleraXsave;
	uint32_t screenX_;
	int32_t  irisX, irisY;
	uint32_t p, a;
	uint32_t d;
	uint32_t pixels = 0;
	uint16_t pbuffer[BUFFER_SIZE]; // This one needs to be 16 bit
	// Set up raw pixel dump to entire screen.  Although such writes can wrap
	// around automatically from end of rect back to beginning, the region is
	// reset on each frame here in case of an SPI glitch.
	if (e == 0)
		tft.setAddrWindow(0, 0, EYE_SIZE, EYE_SIZE); // set left  window
		// tft.setAddrWindow (20, 20, EYE_SIZE, EYE_SIZE); // set left  window
	// Now just issue raw 16-bit values for every pixel...
	scleraXsave = scleraX;
	irisY = scleraY - (SCLERA_HEIGHT - IRIS_HEIGHT) / 2;
	for(screenY=0; screenY<SCREEN_HEIGHT; screenY++, scleraY++, irisY++) {
		scleraX = scleraXsave;
		irisX = scleraXsave - (SCLERA_WIDTH - IRIS_WIDTH) / 2;
		for(screenX=0; screenX<SCREEN_WIDTH; screenX++, scleraX++, irisX++) {
		//   if (e == 1){screenX_ =                    screenX;}
			screenX_ = SCREEN_WIDTH - 1 - screenX;
			if (!screenX || !screenY || (screenX == 239) || (screenY == 239) || (lower[screenY][screenX_] <= lT) || upper[screenY][screenX_] <= uT) {
				p = 0; //tft.color24to16(0x5c2c06);  //Covered by eyelid
			} else if((irisY < 0) || (irisY >= IRIS_HEIGHT) ||
								(irisX < 0) || (irisX >= IRIS_WIDTH)) { // In sclera
				p = sclera[scleraY][scleraX];
			} else {                                          // Maybe iris...
				p = polar[irisY][irisX]; // Polar angle/dist
				d = (iScale * (p & 0x7F)) / 128;                // Distance (Y)
				if(d < IRIS_MAP_HEIGHT) {                       // Within iris area
					a = (IRIS_MAP_WIDTH * (p >> 7)) / 512;        // Angle (X)
					p = iris[d][a];   // Pixel = iris
				} else {                                        // Not in iris
					p = sclera[scleraY][scleraX]; //Pixel=clear
				}
			}
			*(pbuffer + pixels++) = p>>8 | p<<8;
			// *(pbuffer + pixels++) = p;
			if (pixels >= BUFFER_SIZE) {
				pixels = 0;
				// tft.pushColors(pbuffer, BUFFER_SIZE, true);
				tft.pushColors(pbuffer, BUFFER_SIZE, false);
			}
		}
	}
	if (pixels) {
		// tft.pushColors(pbuffer, pixels, true);
		tft.pushColors(pbuffer, pixels, false);
	}
}

// EYE ANIMATION -----------------------------------------------------------
const uint8_t ease[] = { // Ease in/out curve for eye movements 3*t^2-2*t^3
		0,  0,  0,  0,  0,  0,  0,  1,  1,  1,  1,  1,  2,  2,  2,  3,   // T
		3,  3,  4,  4,  4,  5,  5,  6,  6,  7,  7,  8,  9,  9, 10, 10,   // h
	 11, 12, 12, 13, 14, 15, 15, 16, 17, 18, 18, 19, 20, 21, 22, 23,   // x
	 24, 25, 26, 27, 27, 28, 29, 30, 31, 33, 34, 35, 36, 37, 38, 39,   // 2
	 40, 41, 42, 44, 45, 46, 47, 48, 50, 51, 52, 53, 54, 56, 57, 58,   // A
	 60, 61, 62, 63, 65, 66, 67, 69, 70, 72, 73, 74, 76, 77, 78, 80,   // l
	 81, 83, 84, 85, 87, 88, 90, 91, 93, 94, 96, 97, 98,100,101,103,   // e
	104,106,107,109,110,112,113,115,116,118,119,121,122,124,125,127,   // c
	128,130,131,133,134,136,137,139,140,142,143,145,146,148,149,151,   // J
	152,154,155,157,158,159,161,162,164,165,167,168,170,171,172,174,   // a
	175,177,178,179,181,182,183,185,186,188,189,190,192,193,194,195,   // c
	197,198,199,201,202,203,204,205,207,208,209,210,211,213,214,215,   // o
	216,217,218,219,220,221,222,224,225,226,227,228,228,229,230,231,   // b
	232,233,234,235,236,237,237,238,239,240,240,241,242,243,243,244,   // s
	245,245,246,246,247,248,248,249,249,250,250,251,251,251,252,252,   // o
	252,253,253,253,254,254,254,254,254,255,255,255,255,255,255,255 }; // n

void frame(uint32_t iScale) // Iris scale (0-1023) passed in
{
	static uint8_t eyeIndex = 0;
	int32_t eyeX, eyeY;
	uint32_t t = micros();

	if(++eyeIndex >= NUM_EYES)
		eyeIndex = 0; // Cycle through eyes, 1 per call

	// Autonomous X/Y eye motion
	// Periodically initiates motion to a new random point, random speed,
	// holds there for random period until next motion.
	static boolean eyeInMotion = false;
	static int32_t eyeOldX=512, eyeOldY=512, eyeNewX=512, eyeNewY=512;
	static uint32_t eyeMoveStartTime = 0;
	static int32_t eyeMoveDuration = 0;
	int32_t dt = t - eyeMoveStartTime;      // uS elapsed since last eye event
	if(eyeInMotion) {                       // Currently moving?
		if(dt >= eyeMoveDuration) {           // Time up?  Destination reached.
			eyeInMotion      = false;           // Stop moving
			eyeMoveDuration  = random(3000000L);// 0-3 sec stop
			eyeMoveStartTime = t;               // Save initial time of stop
			eyeX = eyeOldX = eyeNewX;           // Save position
			eyeY = eyeOldY = eyeNewY;
		} else { // Move time's not yet fully elapsed -- interpolate position
			int16_t e = ease[255 * dt / eyeMoveDuration] + 1;   // Ease curve
			eyeX = eyeOldX + (((eyeNewX - eyeOldX) * e) / 256); // Interp X
			eyeY = eyeOldY + (((eyeNewY - eyeOldY) * e) / 256); // and Y
		}
	} else {                                // Eye stopped
		eyeX = eyeOldX;
		eyeY = eyeOldY;
		if(dt > eyeMoveDuration) {            // Time up?  Begin new move.
			int16_t  dx, dy;
			uint32_t d;
			do {                                // Pick new dest in circle
				eyeNewX = random(1024);
				eyeNewY = random(1024);
				dx      = (eyeNewX * 2) - 1023;
				dy      = (eyeNewY * 2) - 1023;
			} while((d = (dx * dx + dy * dy)) > (1023 * 1023)); // Keep trying
			eyeMoveDuration  = random(50000,150000); // ~1/14sec
											 //random(72000,144000); // ~1/ 7sec
			eyeMoveStartTime = t;               // Save initial time of move
			eyeInMotion      = true;            // Start move on next frame
		}
	}
 
// Blinking
#ifdef AUTOBLINK
	// Similar to the autonomous eye movement above -- blink start times
	// and durations are random (within ranges).
	if((t - timeOfLastBlink) >= timeToNextBlink) { // Start new blink?
		timeOfLastBlink = t;
		uint32_t blinkDuration = random(36000, 72000); // ~1/28 - ~1/14 sec
		// Set up durations for both eyes (if not already winking)
		for(uint8_t e=0; e<NUM_EYES; e++) {
			if(eye[e].blink.state == NOBLINK) {
				 eye[e].blink.state     = ENBLINK;
				 eye[e].blink.startTime = t;
				 eye[e].blink.duration  = blinkDuration;
			}
		}
		timeToNextBlink = blinkDuration * 3 + random(4000000);
	}
#endif

	if(eye[eyeIndex].blink.state) { // Eye currently blinking?
		// Check if current blink state time has elapsed
		if((t - eye[eyeIndex].blink.startTime) >= eye[eyeIndex].blink.duration){
			// Yes -- increment blink state, unless...
			if((eye[eyeIndex].blink.state == ENBLINK) && // Enblinking and...
				((!digitalRead(BLINK_PIN)))) {
				// Don't advance state yet -- eye is held closed instead
			} else { // No buttons, or other state...
				if(++eye[eyeIndex].blink.state > DEBLINK) {// Deblinking finished?
					eye[eyeIndex].blink.state = NOBLINK;     // No longer blinking
				} else { // Advancing from ENBLINK to DEBLINK mode
					eye[eyeIndex].blink.duration *= 2;//DEBLINK is 1/2 ENBLINK speed
					eye[eyeIndex].blink.startTime = t;
				}
			}
		}
	} else { // Not currently blinking...check buttons!
		if(!digitalRead(BLINK_PIN)) {
			// Manually-initiated blinks have random durations like auto-blink
			uint32_t blinkDuration = random(36000, 72000);
			for(uint8_t e=0; e<NUM_EYES; e++) {
				if(eye[e].blink.state    == NOBLINK) {
					 eye[e].blink.state     = ENBLINK;
					 eye[e].blink.startTime = t;
					 eye[e].blink.duration  = blinkDuration;
				}
			}
		}
	}

	// Process motion, blinking and iris scale into renderable values
	// Iris scaling: remap from 0-1023 input to iris map height pixel units
	iScale = ((IRIS_MAP_HEIGHT + 1) * 1024) /
					 (1024 - (iScale * (IRIS_MAP_HEIGHT - 1) / IRIS_MAP_HEIGHT));
 
	// Scale eye X/Y positions (0-1023) to pixel units used by drawEye()
	if (eyeIndex == 0){eyeX = map(eyeX,1023,0,0,SCLERA_WIDTH - EYE_SIZE);}// left
	if (eyeIndex == 1){eyeX = map(eyeX,0,1023,0,SCLERA_WIDTH - EYE_SIZE);}// right
	eyeY = map(eyeY, 0, 1023, 0, SCLERA_HEIGHT - EYE_SIZE);
	if(eyeIndex == 1) eyeX = (SCLERA_WIDTH - EYE_SIZE) - eyeX; // Mirrored display
 
	// Horizontal position is offset so that eyes are very slightly crossed
	// to appear fixated (converged) at a conversational distance.  Number
	// here was extracted from my posterior and not mathematically based.
	// I suppose one could get all clever with a range sensor, but for now...
	eyeX += 4;
	if(eyeX > (SCLERA_WIDTH - EYE_SIZE))
		eyeX = (SCLERA_WIDTH - EYE_SIZE);
 
	// Eyelids are rendered using a brightness threshold image.  This same
	// map can be used to simplify another problem: making the upper eyelid
	// track the pupil (eyes tend to open only as much as needed -- e.g. look
	// down and the upper eyelid drops).  Just sample a point in the upper
	// lid map slightly above the pupil to determine the rendering threshold.
	static uint8_t uThreshold = 128;
	uint8_t        lThreshold, n;
 
#ifdef TRACKING
	int16_t sampleX = SCLERA_WIDTH  / 2 - (eyeX / 2), // Reduce X influence
					sampleY = SCLERA_HEIGHT / 2 - (eyeY + IRIS_HEIGHT / 4);
	// Eyelid is slightly asymmetrical, so two readings are taken, averaged
	if(sampleY < 0) n = 0;
	else n = (upper[sampleY][sampleX] + upper[sampleY][SCREEN_WIDTH-1-sampleX]) / 2;
	uThreshold = (uThreshold * 3 + n) / 4; // Filter/soften motion
	// Lower eyelid doesn't track the same way, but seems to be pulled upward
	// by tension from the upper lid.
	lThreshold = 254 - uThreshold;
#else // No tracking -- eyelids full open unless blink modifies them
	uThreshold = lThreshold = 0;
#endif
	// The upper/lower thresholds are then scaled relative to the current
	// blink position so that blinks work together with pupil tracking.
	if(eye[eyeIndex].blink.state) { // Eye currently blinking?
		uint32_t s = (t - eye[eyeIndex].blink.startTime);
		if(s >= eye[eyeIndex].blink.duration) s = 255;// At or past blink end
		else s = 255 * s / eye[eyeIndex].blink.duration; // Mid-blink
		s          = (eye[eyeIndex].blink.state == DEBLINK) ? 1 + s : 256 - s;
		n          = (uThreshold * s + 254 * (257 - s)) / 256;
		lThreshold = (lThreshold * s + 254 * (257 - s)) / 256;
	} else {
		n          = uThreshold;
	}

	drawEye(eyeIndex, iScale, eyeX, eyeY, 0, 0);
	// drawEye(eyeIndex, iScale, eyeX, eyeY, n, lThreshold);
}
#define SENS 80

/*
float x, y, z;
void task1(void * parameter)
{
	while (1) {
		sensor.readData(&x, &y, &z);
		vTaskDelay(10 / portTICK_PERIOD_MS);
	}
	

	uint32_t cur_ms = millis();
	static uint32_t next_ms = 0;

	// sensor.readData(&x, &y, &z);
	if (next_ms < cur_ms) {
		if (next_ms)
			sensor.readMeasurement(&x, &y, &z);
		if (sensor.startSingleMeasurement())
			next_ms = cur_ms + 12;
	}

	// if (z < 0) {
		z = -z;
		// x = -x;
		// y = -y;
	// }

}
*/
void setup(void)
{
	Serial.begin(UART_BAUDRATE);
	pinMode(BLINK_PIN, INPUT);
	tft.init();
	tft.fillScreen(TFT_BLACK);
	// tft.setRotation(2);

	// Wire.begin(33,32);
	Wire.begin(19,18, 400000U);
	sensor.begin_I2C();
	// sensor.setGain(MLX90393_GAIN_5X);
	sensor.setGain(MLX90393_GAIN_5X);
	sensor.setResolution(MLX90393_X, MLX90393_RES_19);
	sensor.setResolution(MLX90393_Y, MLX90393_RES_19);
	sensor.setResolution(MLX90393_Z, MLX90393_RES_19);
	sensor.setOversampling(MLX90393_OSR_0);
	sensor.setFilter(MLX90393_FILTER_0);
	// sensor.setFilter(MLX90393_FILTER_6);

	// sensor.setFilter(MLX90393_FILTER_6);
	delay(100);
	sensor2.begin_I2C(13);
	sensor2.setGain(MLX90393_GAIN_5X);
	sensor2.setResolution(MLX90393_X, MLX90393_RES_16);
	sensor2.setResolution(MLX90393_Y, MLX90393_RES_16);
	sensor2.setResolution(MLX90393_Z, MLX90393_RES_16);
	sensor2.setOversampling(MLX90393_OSR_0);
	sensor2.setFilter(MLX90393_FILTER_0);

	delay(100);

	// xTaskCreate(
	// 	task1,
	// 	"Task 1",
	// 	1000,
	// 	NULL,
	// 	1,
	// 	NULL
	// );
}

void loop()
{
	uint32_t cur_ms = millis();
	static uint32_t next_ms = 0;
	float x, y, z;
	float x2, y2, z2;
	static float last_x, last_y, last_z;

	// sensor.readData(&x, &y, &z);
	if (next_ms < cur_ms) {
		if (next_ms) {
			sensor.readMeasurement(&x, &y, &z);
			sensor2.readMeasurement(&x2, &y2, &z2);
			if (z < SENS) {
				x = x2;
				y = y2;
				z = z2;
			}
		}
		sensor2.startSingleMeasurement();
		if (sensor.startSingleMeasurement())
			next_ms = cur_ms + 12;
	}

	// if (z < 0) {
		// z = -z;
		// x = -x;
		// y = -y;
	// }

	// Serial.print(x, 4);
	// Serial.print(", ");
	// Serial.print(y, 4);
	// Serial.print(", ");
	// Serial.print(z, 4);
	// Serial.println();
	
	if (z >= SENS) {
		if (last_z == z)
			return;
		last_z = z;
		x *= -1.6;
		y *= -1.6;
		z *= 0.6;
		float a = atan(x / z) * 500;
		float b = atan(y / z) * 500;
		float c = sqrt(x*x+y*y+z*z);
		a = constrain(a, -1023, 1023);
		b = constrain(b, -1023, 1023);
		c = constrain(c, SENS, 4000);
		drawEye(
			0,
			map(c,4000,SENS,IRIS_MAP_HEIGHT+1+10,IRIS_MAP_HEIGHT*2),
			map(b,-1023,1023,0,SCLERA_WIDTH - EYE_SIZE),
			map(a,-1023,1023,0,SCLERA_WIDTH - EYE_SIZE),
			0, 0);
		delay(10);							///////////////////////////////
	}
	else
		frame(400);
}
