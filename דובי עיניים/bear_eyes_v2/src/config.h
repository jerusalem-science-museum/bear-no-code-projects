#pragma once
// All pins, settings and calibration values in one place.

#include <Arduino.h>
#include "Adafruit_MLX90393.h"

// ---- Pins / I2C ----------------------------------------------------------
constexpr int      BLINK_PIN    = 0;       // Eye blink button
constexpr int      I2C_SDA      = 19;
constexpr int      I2C_SCL      = 18;
constexpr uint32_t I2C_FREQ     = 400000U;
constexpr uint8_t  SENSOR2_ADDR = 13;      // I2C address of the second sensor

// ---- Display -------------------------------------------------------------
#define USE_DMA 0                          // Keep 0! DMA was tested 13/12/2026 and does NOT work on this hardware (gray square, frozen eye). Stays a #define: used in #if
constexpr int      BUFFER_SIZE  = 240 * 8; // 8 screen lines per transfer

// ---- Magnet sensors (MLX90393) -------------------------------------------
constexpr mlx90393_gain_t       SENSOR1_GAIN = MLX90393_GAIN_5X;
constexpr mlx90393_resolution_t SENSOR1_RES  = MLX90393_RES_19;
constexpr mlx90393_gain_t       SENSOR2_GAIN = MLX90393_GAIN_5X;
constexpr mlx90393_resolution_t SENSOR2_RES  = MLX90393_RES_16;
constexpr mlx90393_oversampling_t SENSOR_OSR    = MLX90393_OSR_0;
constexpr mlx90393_filter_t       SENSOR_FILTER = MLX90393_FILTER_0;

// ---- Magnet calibration --------------------------------------------------
// Measured 13/12/2026 with the magnet at the working distance (about 3 cm from the sensor).
// All field values are in uT, after subtracting the no-magnet baseline.
constexpr uint32_t MAG_SAMPLE_MS        = 12;     // Time between measurements (ms)

// Geometry (seen from the front of the bear: H + = right)
constexpr float    MAG_SENSOR1_H_CM     = -5.0f;  // Sensor 1 = left eye  (eyes are 10 cm apart)
constexpr float    MAG_SENSOR2_H_CM     =  5.0f;  // Sensor 2 = right eye
constexpr float    MAG_DEPTH_CM         = 6.0f;   // Model depth, fitted from the data so both sensors agree (magnet was held ~3 cm from the sensor; the model value is larger because the magnet is not a point source)
constexpr float    MAG_MAX_TAN          = 3.0f;   // Limit on sideways offset / depth (ignore wild far-off estimates)

// Baseline (field with no magnet: earth field + sensor offset, ~300 uT here)
constexpr uint16_t MAG_BASE_SAMPLES     = 60;     // Readings averaged at power-up (~0.75 s) - keep magnets away then
constexpr float    MAG_BASE_QUIET       = 80;     // Below this the baseline slowly follows drift
constexpr float    MAG_BASE_RATE        = 0.001f; // Drift-follow speed (per reading)

// Detection and fusion
constexpr float    MAG_ENTER            = 280;    // Enter magnet mode when the stronger sensor sees >= this (was 350; lower = reacts from farther)
constexpr float    MAG_EXIT             = 190;    // Leave magnet mode below this (noise ~30; was 250)
constexpr float    MAG_WEIGHT_FLOOR     = 100;    // A sensor counts in the average only above this strength

// Gaze: eyes look from between them toward the magnet
constexpr float    GAZE_MAX_PX          = 56;     // Largest eye turn (px, eye range is 0..120, max 60; was 50)
constexpr float    GAZE_DEPTH_CM        = 4.0f;   // Larger = eyes turn less for the same magnet movement (was 6)
constexpr float    GAZE_DOWN_BOOST      = 1.8f;   // Extra response when the magnet is below eye level (1 = same as up)

// Pupil: field strength as if the magnet were straight in front of a sensor
constexpr float    PUPIL_FIELD_MIN      = 400;    // At or below: largest pupil
constexpr float    PUPIL_FIELD_MAX      = 2500;   // At or above: smallest pupil (measured ~2400-3300 at ~3 cm from the sensor)
constexpr float    MAG_IRIS_MIN_OFFSET  = 11;     // Smallest iris = IRIS_MAP_HEIGHT + this (0 = pupil almost gone)

constexpr float    MAG_SMOOTH           = 0.5f;   // Sensor low-pass factor (0..1); smaller = smoother/slower (was 0.35)
constexpr float    MAG_DEADBAND_PX      = 1.0f;   // Ignore magnet target changes smaller than this (px) - sensor noise
constexpr float    MAG_IRIS_DEADBAND    = 2.0f;   // Ignore iris target changes smaller than this

// ---- Eye motion ----------------------------------------------------------
constexpr float    W_SACCADE  = 13.0f;   // Spring speed for normal looks   (~0.5 s to settle)
constexpr float    W_PURSUIT  = 4.5f;    // Spring speed for slow pursuit   (~1.5 s)
constexpr float    W_MAG_PURSUIT = 16.0f;  // Following the magnet: smooth pursuit (~0.45 s; was 9)
constexpr float    W_MAG_SACCADE = 30.0f;  // Following the magnet: quick catch-up when far behind (~0.25 s; was 22)
constexpr float    MAG_SACCADE_PX = 10.0f; // Eye this far (px) behind the magnet -> catch-up (was 18)
constexpr float    W_ROLL     = 10.0f;   // Spring speed during a slow roll
constexpr float    PHYS_STEP  = 0.004f;  // Physics sub-step (s); small keeps the spring stable
constexpr float    IRIS_EASE  = 8.0f;    // How fast the iris size eases to its target
constexpr float    MAX_DT     = 0.1f;    // Largest time step per frame (s)

// ---- Idle timing (microseconds) ------------------------------------------
constexpr uint32_t IDLE_START_HOLD  = 500000;   // Hold at power-up
constexpr uint32_t IDLE_RESUME_HOLD = 700000;   // Hold after leaving magnet mode
constexpr uint32_t IDLE_HOLD_MIN    = 800000;   // Hold still after each look: min
constexpr uint32_t IDLE_HOLD_MAX    = 2500000;  //                             max
constexpr uint32_t ROLL_DUR_MIN     = 3500000;  // Slow roll duration: min
constexpr uint32_t ROLL_DUR_MAX     = 4500000;  //                     max

// ---- Debug ---------------------------------------------------------------
#define DEBUG_RAW 0   // 1 = print raw readings of both sensors (for calibration)
constexpr uint32_t DEBUG_PRINT_MS = 500;  // Print mode and magnet data every this many ms
