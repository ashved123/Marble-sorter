#pragma once
// Every port, angle, speed and default threshold lives here.
// Angles marked (CAD) come from the Onshape model; everything else is a
// starting value to tune on the real machine.

#include <cstdint>

#include "sorter/types.hpp"

namespace sorter::cfg {

// ---------------------------------------------------------------- ports
// Smart ports. A negative number reverses the motor.
constexpr std::int8_t HOPPER_MOTOR_PORT = 1;
constexpr std::int8_t DETECTOR_MOTOR_PORT = 2;  // + must turn the detector indexer CCW (seen from above)
constexpr std::uint8_t OPTICAL_TOP_PORT = 3;
constexpr std::uint8_t OPTICAL_SIDE_PORT = 4;

// 3-wire ports on the brain.
constexpr char LIGHT_SENSOR_PORT = 'A';  // 276-2158, analog in
constexpr char LIMIT_SWITCH_PORT = 'B';  // 276-2174, digital in
constexpr char SERVO_PORT = 'C';         // 276-2162, legacy servo
constexpr char FLASHLIGHT_PORT = 'D';    // 276-2210, 2-wire plug straight onto the 3-wire port
// false: switched as a digital out (default). true: driven through a Motor Controller 29.
constexpr bool FLASHLIGHT_VIA_MC29 = false;

// --------------------------------------------------------------- hopper
constexpr double HOPPER_STEP_DEG = 90.0;  // (CAD) 4 pockets
constexpr int HOPPER_RPM = 60;
constexpr int HOPPER_TIMEOUT_MS = 1500;
constexpr int FEED_TO_POCKET_MS = 900;  // hopper drop -> gate -> chute -> detector pocket

// ---------------------------------------------------- detector indexer
// Indexer-frame degrees: inlet -90, light 10, dark box 90, exit 180 (CAD).
constexpr double DETECTOR_RATIO = 33.0 / 20.0;  // indexer turns 1.65x the motor
constexpr double DET_HOME_STOP_DEG = -95.0;      // pocket angle when pressed on the home stop (measure)
constexpr double DET_INLET_DEG = -90.0;
constexpr double DET_LIGHT_DEG = 10.0;
constexpr double DET_DARK_DEG = 90.0;
constexpr double DET_EXIT_DEG = 180.0;
constexpr double DET_MAX_DEG = 182.0;  // never drive past this (CCW-only travel)
constexpr int DET_RPM = 60;            // motor rpm
constexpr double DET_TOLERANCE_DEG = 2.0;
constexpr int DET_TIMEOUT_MS = 2500;
constexpr int DET_SETTLE_MS = 120;
constexpr int DET_HOME_MV = 2500;  // gentle push into the stop
constexpr int DET_HOME_TIMEOUT_MS = 5000;
constexpr int DROP_MS = 450;  // time for a marble to fall out of a pocket

// ------------------------------------------------------- trindexer servo
// Trindexer-frame degrees: housing exit hole at 0 (CAD).
constexpr double TRI_HOME_DEG = -50.0;   // wedge presses the limit switch
constexpr double TRI_BIN_B_DEG = -30.0;
constexpr double TRI_RECEIVE_DEG = 0.0;  // pocket under the exit hole, start hole open
constexpr double TRI_BLOCK_A_DEG = 30.0; // start hole blocked, pocket over bin A
constexpr int TRI_SERVO_SIGN = 1;        // -1 if + servo turns the wedge the other way
constexpr double SERVO_RANGE_DEG = 100.0;  // full travel for -127..127
constexpr int TRI_MOVE_MS = 400;           // servo has no feedback: wait this long per move
constexpr int TRI_DROP_MS = 450;

// --------------------------------------------------------------- sensors
constexpr int LIGHT_SAMPLES = 20;
constexpr int LIGHT_SAMPLE_MS = 5;
constexpr int OPTICAL_LED_PWM = 100;
constexpr int OPTICAL_SAMPLES = 8;
constexpr int OPTICAL_SAMPLE_MS = 25;
constexpr double BRIGHTNESS_WEIGHT = 1.0;  // weight of brightness vs chroma in the colour distance

// ------------------------------------------------------------------- run
constexpr int EMPTY_CYCLES_TO_FINISH = 4;  // one full hopper turn with nothing arriving
constexpr int CAL_REPEATS = 3;             // marbles per type in calibration
constexpr const char* CALIB_FILE = "/usd/marble_calib.txt";

// --------------------------------------------------------------- bin map
constexpr Bin bin_for(MarbleType t) {
  switch (t) {
    case MarbleType::White: return Bin::A;
    case MarbleType::Wood: return Bin::B;
    case MarbleType::Clear: return Bin::C;
    default: return Bin::C;  // steel that slipped past the gate, or unknown
  }
}

}  // namespace sorter::cfg
