#pragma once
// All eye functions: display, motion, idle behaviour and magnet sensors.
// Include ONLY from main.cpp: the eye image header (~2 MB of static arrays)
// would be copied into flash once for every file that includes it.

#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include "Adafruit_MLX90393.h" // need to try with  https://github.com/tedyapo/arduino-MLX90393
#include "config.h"
#include "240_eye_4.h"

// Sizes derived from the eye image
#define EYE_SIZE    (SCREEN_WIDTH)
#define EYE_RANGE   (SCLERA_WIDTH - EYE_SIZE) // Eye position range: 0..120 px
#define EYE_CENTER  (EYE_RANGE / 2.0f)
// Iris size used in idle mode (same value the old frame(400) produced)
#define IDLE_ISCALE (((IRIS_MAP_HEIGHT + 1) * 1024) / (1024 - (400 * (IRIS_MAP_HEIGHT - 1) / IRIS_MAP_HEIGHT)))

// ==========================================================================
// HARDWARE OBJECTS & STATE
// ==========================================================================
TFT_eSPI tft = TFT_eSPI();
Adafruit_MLX90393 sensor  = Adafruit_MLX90393();
Adafruit_MLX90393 sensor2 = Adafruit_MLX90393();

// Two buffers (double buffering): the CPU fills one while DMA sends the other
// to the display in the background - faster, smoother frames.
static uint16_t dmaBuf[2][BUFFER_SIZE];

// One single eye position for both modes. Each mode only sets a TARGET; the
// eye always moves from where it is now toward the target with smooth
// acceleration/deceleration (critically damped spring) - it never jumps,
// also when switching between idle and magnet mode.
static float eyeX = EYE_CENTER, eyeY = EYE_CENTER; // Current position (px)
static float eyeVX = 0, eyeVY = 0;                 // Current velocity (px/s)
static float eyeI = IDLE_ISCALE;                   // Current iris scale
static float tgtX = EYE_CENTER, tgtY = EYE_CENTER; // Target position
static float tgtI = IDLE_ISCALE;                   // Target iris scale
static float eyeW = W_SACCADE;                     // Current spring speed

static bool magnetMode = false;  // true = eye follows the magnet

// ==========================================================================
// INIT
// ==========================================================================
void displayInit()
{
	tft.init();
#if USE_DMA
	tft.initDMA();  // Enable DMA transfers to the display (used by drawEye)
#endif
	tft.fillScreen(TFT_BLACK);
}

void sensorsInit()
{
	Wire.begin(I2C_SDA, I2C_SCL, I2C_FREQ);

	sensor.begin_I2C();
	sensor.setGain(SENSOR1_GAIN);
	sensor.setResolution(MLX90393_X, SENSOR1_RES);
	sensor.setResolution(MLX90393_Y, SENSOR1_RES);
	sensor.setResolution(MLX90393_Z, SENSOR1_RES);
	sensor.setOversampling(SENSOR_OSR);
	sensor.setFilter(SENSOR_FILTER);
	delay(100);

	sensor2.begin_I2C(SENSOR2_ADDR);
	sensor2.setGain(SENSOR2_GAIN);
	sensor2.setResolution(MLX90393_X, SENSOR2_RES);
	sensor2.setResolution(MLX90393_Y, SENSOR2_RES);
	sensor2.setResolution(MLX90393_Z, SENSOR2_RES);
	sensor2.setOversampling(SENSOR_OSR);
	sensor2.setFilter(SENSOR_FILTER);
	delay(100);
}

// ==========================================================================
// DRAWING
// ==========================================================================
void drawEye( // Renders one eye.  Inputs must be pre-clipped & valid.
	// Use native 32 bit variables where possible as this is 10% faster!
	uint8_t  e,      // Eye array index; 0 or 1 for left/right
	uint32_t iScale, // Scale factor for iris
	uint32_t scleraX,// First pixel X offset into sclera image
	uint32_t scleraY,// First pixel Y offset into sclera image
	uint32_t uT,     // Upper eyelid threshold value
	uint32_t lT)     // Lower eyelid threshold value
{
	uint32_t screenX, screenY, scleraXsave;
	uint32_t screenX_;
	int32_t  irisX, irisY;
	uint32_t p, a;
	uint32_t d;
	uint32_t pixels = 0;
	uint8_t  bufIdx = 0;
	uint16_t *pbuffer = dmaBuf[bufIdx];
	// Set up raw pixel dump to entire screen.  Although such writes can wrap
	// around automatically from end of rect back to beginning, the region is
	// reset on each frame here in case of an SPI glitch.
	tft.startWrite(); // One SPI transaction for the whole frame (faster, less tearing)
	if (e == 0)
		tft.setAddrWindow(0, 0, EYE_SIZE, EYE_SIZE);
	// Now just issue raw 16-bit values for every pixel...
	scleraXsave = scleraX;
	irisY = scleraY - (SCLERA_HEIGHT - IRIS_HEIGHT) / 2;
	for(screenY=0; screenY<SCREEN_HEIGHT; screenY++, scleraY++, irisY++) {
		scleraX = scleraXsave;
		irisX = scleraXsave - (SCLERA_WIDTH - IRIS_WIDTH) / 2;
		for(screenX=0; screenX<SCREEN_WIDTH; screenX++, scleraX++, irisX++) {
			screenX_ = SCREEN_WIDTH - 1 - screenX;
			if (!screenX || !screenY || (screenX == 239) || (screenY == 239) || (lower[screenY][screenX_] <= lT) || upper[screenY][screenX_] <= uT) {
				p = 0; // Covered by eyelid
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
			if (pixels >= BUFFER_SIZE) {
				pixels = 0;
#if USE_DMA
				tft.pushPixelsDMA(pbuffer, BUFFER_SIZE); // Waits for previous, then sends in background
#else
				tft.pushColors(pbuffer, BUFFER_SIZE, false);
#endif
				bufIdx ^= 1;                             // Fill the other buffer meanwhile
				pbuffer = dmaBuf[bufIdx];
			}
		}
	}
	if (pixels) {
#if USE_DMA
		tft.pushPixelsDMA(pbuffer, pixels);
#else
		tft.pushColors(pbuffer, pixels, false);
#endif
	}
#if USE_DMA
	tft.dmaWait();  // Finish the last transfer before releasing the bus
#endif
	tft.endWrite();
}

// Draw only if the picture would be different from what's on screen
// (eye moved a whole pixel or the iris changed), so a still eye causes no refreshes.
void eyeRender(bool force = false)
{
	static int32_t lastX = -1, lastY = -1, lastI = -1;
	int32_t px = lroundf(eyeX), py = lroundf(eyeY), pi = lroundf(eyeI);
	if (!force && px == lastX && py == lastY && pi == lastI)
		return;
	lastX = px; lastY = py; lastI = pi;
	drawEye(0, pi, px, py, 0, 0);
}

// ==========================================================================
// MOTION
// ==========================================================================
// Seconds since the previous call (first call returns 0), capped at MAX_DT
float frameDt(uint32_t now)
{
	static uint32_t lastT = now;
	float dt = (now - lastT) / 1000000.0f;
	lastT = now;
	if (dt > MAX_DT) dt = MAX_DT;
	return dt;
}

// Move eye toward target. dt in seconds.
void eyePhysics(float dt)
{
	while (dt > 0) {
		float h = (dt > PHYS_STEP) ? PHYS_STEP : dt;
		dt -= h;
		eyeVX += (eyeW * eyeW * (tgtX - eyeX) - 2.0f * eyeW * eyeVX) * h;
		eyeVY += (eyeW * eyeW * (tgtY - eyeY) - 2.0f * eyeW * eyeVY) * h;
		eyeX  += eyeVX * h;
		eyeY  += eyeVY * h;
		eyeI  += (tgtI - eyeI) * (IRIS_EASE * h); // Iris eases on its own
	}
	// Arrived? Snap exactly onto the target and stop (no endless tiny steps)
	if (fabsf(tgtX - eyeX) < 0.4f && fabsf(tgtY - eyeY) < 0.4f &&
	    fabsf(eyeVX) < 3.0f && fabsf(eyeVY) < 3.0f) {
		eyeX = tgtX; eyeY = tgtY; eyeVX = eyeVY = 0;
	}
	if (fabsf(tgtI - eyeI) < 0.5f) eyeI = tgtI;
	eyeX = constrain(eyeX, 0, EYE_RANGE);
	eyeY = constrain(eyeY, 0, EYE_RANGE);
}

// ==========================================================================
// IDLE BEHAVIOUR (no magnet)
// ==========================================================================
// Picks new targets. Holds are completely still (no redraws).
//   - Wide looks left/right (usually alternating), up/down, back to center
//   - Sometimes a slow pursuit across the field
//   - Rarely a slow roll around the edges
static uint32_t idleNextMove = 0;    // micros() of next new target
static bool     idleRolling  = false;

void idleStart(uint32_t now, uint32_t holdUs) // Call when entering idle mode
{
	idleNextMove = now + holdUs;
	idleRolling  = false;
	tgtX = eyeX; tgtY = eyeY;  // Stay where we are for now
	tgtI = IDLE_ISCALE;
	eyeW = W_SACCADE;
}

void idleUpdate(uint32_t now)
{
	static int8_t   lastSide = 1;          // -1 = left, 1 = right
	static float    rollAng0 = 0;
	static int8_t   rollDir  = 1;
	static uint32_t rollStart = 0, rollDur = 0;
	const  float    R = EYE_RANGE / 2.0f - 2.0f; // Roll radius (px)

	if (idleRolling) {                     // Target travels around a circle
		uint32_t el = now - rollStart;
		if (el >= rollDur) {
			idleRolling = false;
		} else {
			float p   = (float)el / rollDur;
			float ang = rollAng0 + rollDir * 2.0f * PI * p;
			tgtX = EYE_CENTER + R * cosf(ang);
			tgtY = EYE_CENTER + R * sinf(ang);
		}
		return;
	}
	if ((int32_t)(now - idleNextMove) < 0)
		return;                              // Still holding

	int r = random(100);
	float settle;                          // Approx. time to arrive (s)
	eyeW = W_SACCADE;
	if (r < 55) {                          // 55%: wide look left/right
		if (random(100) < 70) lastSide = -lastSide;
		tgtX = EYE_CENTER + lastSide * random(30, 61);
		tgtY = EYE_CENTER + random(-40, 41);
	} else if (r < 70) {                   // 15%: look up or down
		tgtX = EYE_CENTER + random(-35, 36);
		tgtY = EYE_CENTER + (random(2) ? 1 : -1) * random(38, 61);
	} else if (r < 85) {                   // 15%: back to center
		tgtX = EYE_CENTER + random(-10, 11);
		tgtY = EYE_CENTER + random(-10, 11);
	} else if (r < 95) {                   // 10%: slow pursuit to the far side
		eyeW = W_PURSUIT;
		lastSide = (eyeX > EYE_CENTER) ? -1 : 1;
		tgtX = EYE_CENTER + lastSide * random(45, 61);
		tgtY = EYE_CENTER + random(-35, 36);
	} else {                               // 5%: slow roll, starting where we are
		idleRolling = true;
		rollAng0  = atan2f(eyeY - EYE_CENTER, eyeX - EYE_CENTER);
		rollDir   = random(2) ? 1 : -1;
		rollStart = now;
		rollDur   = random(ROLL_DUR_MIN, ROLL_DUR_MAX);
		eyeW      = W_ROLL;
	}
	tgtX = constrain(tgtX, 0, EYE_RANGE);
	tgtY = constrain(tgtY, 0, EYE_RANGE);

	settle = idleRolling ? rollDur / 1000000.0f : 7.0f / eyeW;
	// Next move = arrive + hold still for a while
	idleNextMove = now + (uint32_t)(settle * 1000000.0f) + random(IDLE_HOLD_MIN, IDLE_HOLD_MAX);
}

// ==========================================================================
// MAGNET (two sensors fused into one magnet position)
// ==========================================================================
// Each sensor sees the magnet relative to ITSELF, so the two sensors disagree
// (magnet at the nose = "to my right" for the left sensor, "to my left" for
// the right one). Instead of switching between sensors, each reading is turned
// into the magnet's position on the bear's FACE (cm), using the field shape of
// a small magnet (dipole) facing the glass. The two positions are then averaged,
// weighted by field strength, so control passes smoothly from one sensor to the
// other. If one sensor sees nothing or fails, the other one works alone.
//
// Face coordinates (as seen by a person standing in front of the bear):
//   H = horizontal, cm, + = right, 0 = between the eyes
//   V = vertical,   cm, + = up,    0 = eye level

struct MagSensor {
	Adafruit_MLX90393 *dev;
	float posH;           // Sensor position on the face (cm)
	float base[3];        // Field with no magnet (earth field + offset)
	float d[3];           // Latest reading minus base
	float mag;            // |d|
	bool  ok;             // Latest reading valid
};
static MagSensor magS[2] = {
	{ &sensor,  MAG_SENSOR1_H_CM, {0, 0, 0}, {0, 0, 0}, 0, false },
	{ &sensor2, MAG_SENSOR2_H_CM, {0, 0, 0}, {0, 0, 0}, 0, false },
};
static uint16_t baseCount = 0;   // Readings collected for the startup baseline

// Non-blocking read of both sensors, every MAG_SAMPLE_MS.
// Returns true when a fresh reading is in magS[].d (after the startup baseline).
bool magnetPoll()
{
	static uint32_t next_ms = 0;
	static bool measuring = false;   // A measurement was started and is pending
	uint32_t cur_ms = millis();
	bool fresh = false;

	if ((int32_t)(cur_ms - next_ms) >= 0) {
		if (measuring) {
			float raw[2][3];
			for (int i = 0; i < 2; i++)
				magS[i].ok = magS[i].dev->readMeasurement(&raw[i][0], &raw[i][1], &raw[i][2]);
#if DEBUG_RAW
			Serial.printf("R,%lu,%d,%.0f,%.0f,%.0f,%d,%.0f,%.0f,%.0f\n", cur_ms,
			              magS[0].ok, raw[0][0], raw[0][1], raw[0][2],
			              magS[1].ok, raw[1][0], raw[1][1], raw[1][2]);
#endif
			if (baseCount < MAG_BASE_SAMPLES) {
				// Startup: average the field with no magnet (keep magnets away at power-up)
				for (int i = 0; i < 2; i++)
					for (int k = 0; k < 3; k++)
						magS[i].base[k] += raw[i][k] / MAG_BASE_SAMPLES;
				baseCount++;
			} else {
				for (int i = 0; i < 2; i++) {
					MagSensor &s = magS[i];
					if (!s.ok) { s.mag = 0; continue; }
					for (int k = 0; k < 3; k++) s.d[k] = raw[i][k] - s.base[k];
					s.mag = sqrtf(s.d[0]*s.d[0] + s.d[1]*s.d[1] + s.d[2]*s.d[2]);
					// No magnet nearby: let the baseline follow slow drift (temperature etc.)
					if (s.mag < MAG_BASE_QUIET)
						for (int k = 0; k < 3; k++) s.base[k] += s.d[k] * MAG_BASE_RATE;
				}
				fresh = magS[0].ok || magS[1].ok;
			}
		}
		sensor2.startSingleMeasurement();
		measuring = sensor.startSingleMeasurement();
		next_ms = cur_ms + MAG_SAMPLE_MS;
	}
	return fresh;
}

// One sensor's estimate of the magnet position on the face, and of the field
// strength the magnet would give if it were straight in front of the sensor
// (depends only on how close the magnet is, not on where it is sideways).
// Dipole model: with lateral field L and axial field Z, the magnet's sideways
// offset / depth is t = 4L / (3Z + sqrt(9Z^2 + 8L^2)), pointing opposite to L.
bool magnetEstimate(const MagSensor &s, float &h, float &v, float &bEq)
{
	float bx = s.d[0], by = s.d[1], bz = s.d[2];
	float lat = sqrtf(bx*bx + by*by);
	float den = 3.0f * bz + sqrtf(9.0f*bz*bz + 8.0f*lat*lat);
	if (den < 1.0f) return false;             // Magnet behind the sensor / reversed
	float ox = -4.0f * bx / den;              // Offset / depth, + = right
	float oy = -4.0f * by / den;              // Offset / depth, + = up
	float t = sqrtf(ox*ox + oy*oy);
	if (t > MAG_MAX_TAN) { ox *= MAG_MAX_TAN / t; oy *= MAG_MAX_TAN / t; t = MAG_MAX_TAN; }
	float c = 1.0f / sqrtf(1.0f + t*t);       // cos(angle to the magnet)
	h   = s.posH + MAG_DEPTH_CM * ox;
	v   = MAG_DEPTH_CM * oy;
	bEq = 2.0f * s.mag / (c*c*c * sqrtf(3.0f*c*c + 1.0f));
	return true;
}

// Reads the sensors, switches idle/magnet mode (with hysteresis) and,
// in magnet mode, sets the eye target from the fused magnet position.
void magnetUpdate(uint32_t now)
{
	static float fH = 0, fV = 0, fB = 0;    // Filtered magnet position / strength
	if (magnetPoll()) {
		// --- Fuse both sensors, weighted by field strength ---
		float W = 0, H = 0, V = 0, B = 0;
		for (int i = 0; i < 2; i++) {
			float h, v, b;
			if (!magS[i].ok || !magnetEstimate(magS[i], h, v, b)) continue;
			float w = magS[i].mag - MAG_WEIGHT_FLOOR;
			if (w <= 0) continue;
			w *= w;
			W += w; H += w * h; V += w * v; B += w * b;
		}
		float strongest = max(magS[0].ok ? magS[0].mag : 0.0f, magS[1].ok ? magS[1].mag : 0.0f);

		// --- Mode switching with hysteresis ---
		if (!magnetMode && strongest >= MAG_ENTER && W > 0) {
			magnetMode = true;
			fH = H / W; fV = V / W; fB = B / W;  // Filter starts at the magnet (eye still moves smoothly)
			eyeW = W_MAG_SACCADE;                // First look at the magnet is a quick one
		} else if (magnetMode && strongest < MAG_EXIT) {
			magnetMode = false;
			idleStart(now, IDLE_RESUME_HOLD);    // Stay put a moment, then continue
		}

		// --- Set the eye target from the magnet ---
		if (magnetMode && W > 0) {
			fH += (H / W - fH) * MAG_SMOOTH;
			fV += (V / W - fV) * MAG_SMOOTH;
			fB += (B / W - fB) * MAG_SMOOTH;
			// Gaze from between the eyes toward the magnet (screen Y = horizontal, X = vertical)
			float gy = EYE_CENTER + GAZE_MAX_PX * fH / sqrtf(fH*fH + GAZE_DEPTH_CM*GAZE_DEPTH_CM);
			float vv = (fV < 0) ? fV * GAZE_DOWN_BOOST : fV;   // Looking down needs a stronger response
			float gx = EYE_CENTER + GAZE_MAX_PX * vv / sqrtf(vv*vv + GAZE_DEPTH_CM*GAZE_DEPTH_CM);
			if (fabsf(gx - tgtX) > MAG_DEADBAND_PX || fabsf(gy - tgtY) > MAG_DEADBAND_PX) {
				tgtX = constrain(gx, 0, EYE_RANGE);
				tgtY = constrain(gy, 0, EYE_RANGE);
			}
			// Pupil: closer magnet (stronger field) = smaller pupil
			float c  = constrain(fB, PUPIL_FIELD_MIN, PUPIL_FIELD_MAX);
			float ri = (IRIS_MAP_HEIGHT * 2) - (c - PUPIL_FIELD_MIN) * (IRIS_MAP_HEIGHT - MAG_IRIS_MIN_OFFSET) / (PUPIL_FIELD_MAX - PUPIL_FIELD_MIN);
			if (fabsf(ri - tgtI) > MAG_IRIS_DEADBAND)
				tgtI = ri;
		}
	}

	// --- Human-like following: smooth pursuit, quick catch-up when far behind ---
	if (magnetMode) {
		float err = sqrtf((tgtX - eyeX)*(tgtX - eyeX) + (tgtY - eyeY)*(tgtY - eyeY));
		if (err > MAG_SACCADE_PX)   eyeW = W_MAG_SACCADE;
		else if (err < 3.0f)        eyeW = W_MAG_PURSUIT;
	}

	// Debug: print mode and magnet data (Serial Monitor)
	static uint32_t lastPrint = 0;
	uint32_t cur_ms = millis();
	if (cur_ms - lastPrint >= DEBUG_PRINT_MS) {
		lastPrint = cur_ms;
		Serial.printf("mode=%s s1=%.0f s2=%.0f H=%.1fcm V=%.1fcm field=%.0f%s\n",
		              magnetMode ? "MAGNET" : "IDLE", magS[0].mag, magS[1].mag, fH, fV, fB,
		              baseCount < MAG_BASE_SAMPLES ? " (calibrating)" : "");
	}
}
