#pragma once
// Subsystems: one class per mechanism. Each owns its PROS devices.

#include "api.h"
#include "sorter/types.hpp"

namespace sorter {

// Motor 1, direct drive. Turns the 4-pocket MAGIZENE disc a quarter turn per marble.
class HopperIndexer {
 public:
  HopperIndexer();
  bool feed_one();  // false = jammed
  void stop();

 private:
  pros::Motor motor_;
  double target_ = 0.0;
};

// Motor 2 through 33T:20T. Works in indexer-frame degrees.
class DetectorIndexer {
 public:
  DetectorIndexer();
  bool home();  // stall into the home stop, zero, go to the inlet
  bool move_to(double indexer_deg);
  double position_deg() const;
  bool homed() const { return homed_; }
  void stop();

 private:
  double to_motor(double indexer_deg) const;
  pros::Motor motor_;
  bool homed_ = false;
};

// 3-wire servo wedge with a limit switch at the home end.
class Trindexer {
 public:
  enum class Pos { Home, BinB, Receive, BlockA };
  Trindexer();
  void go(Pos p);
  void go_deg(double tri_deg);
  void set_offset(double servo_offset_deg) { offset_ = servo_offset_deg; }
  double offset() const { return offset_; }
  bool switch_pressed();
  bool find_switch(double& offset_out);  // sweep toward home until the switch closes

 private:
  void command_servo_deg(double servo_deg);
  pros::adi::Port servo_;
  pros::adi::DigitalIn switch_;
  double offset_ = 0.0;
};

// Light sensor + flashlight at ~10 deg, two optical sensors in the dark box at 90 deg.
class SensorStation {
 public:
  SensorStation();
  void init();
  void set_flashlight(bool on);
  void capture_light_baseline();  // call with an EMPTY pocket at the light station
  int light_baseline() const { return baseline_; }
  int light_delta();
  void read_optical(Reading& r);

 private:
  int raw_light();
  pros::adi::AnalogIn light_;
  pros::adi::Port flash_;
  pros::Optical top_;
  pros::Optical side_;
  int baseline_ = 0;
};

Features make_features(const OpticalSample& top, const OpticalSample& side);

struct Hardware {
  HopperIndexer hopper;
  DetectorIndexer detector;
  Trindexer tri;
  SensorStation sensors;
};

}  // namespace sorter
