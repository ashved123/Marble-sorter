#pragma once
// The sorting state machine and calibration mode. Runs in its own PROS task;
// the UI only sends button presses and reads a Status snapshot.

#include <array>
#include <atomic>

#include "api.h"
#include "sorter/classifier.hpp"
#include "sorter/devices.hpp"

namespace sorter {

enum class Mode { Idle, Running, Paused, Calibrating, Done, Error };

enum class Step {
  None,
  Homing,
  Feed,       // hopper drops one marble
  Arrive,     // wait for it to reach the detector pocket
  ToLight,    // carry to the light station
  ReadLight,
  ToDark,     // carry to the dark box
  ReadDark,
  Route,      // start hole (C) or exit -> trindexer (A/B)
  Return      // back to the inlet, trindexer to block
};

const char* name(Mode m);
const char* name(Step s);

struct Status {
  Mode mode = Mode::Idle;
  Step step = Step::None;
  std::array<int, kMarbleTypes> counts{};
  int empty_streak = 0;
  Reading last{};
  MarbleType last_type = MarbleType::Empty;
  double last_dist = 0;
  char msg[64] = "Ready";
  char prompt[64] = "";
};

class Sorter {
 public:
  Sorter(Hardware& hw, Classifier& cls);
  void start_task();

  // Called from the UI (any task).
  void press_left();    // start / pause / resume
  void press_center();  // calibrate when idle; "go" inside calibration
  void press_right();   // stop; "skip" inside calibration
  Status status();

 private:
  enum Request { kNone, kStart, kCalibrate };

  void loop();
  void run();
  void calibrate();
  bool prepare();                 // sensors on, home detector, purge pocket, light baseline
  bool checkpoint(Step s);        // shows the step, waits while paused, false if stopped
  bool measure(Reading& r);       // pocket at inlet -> light -> dark, fills r
  bool route(Bin b);              // pocket at dark box -> bin -> back at inlet
  void wait_go(bool& skipped);    // calibration: wait for CENTER (go) or RIGHT (skip)
  void log_reading(const char* tag, MarbleType t, const Reading& r, double dist);
  void halt();
  void fail(const char* msg);

  void set_mode(Mode m);
  void set_msg(const char* fmt, ...);
  void set_prompt(const char* fmt, ...);

  Hardware& hw_;
  Classifier& cls_;
  pros::Task* task_ = nullptr;
  pros::Mutex mtx_;
  Status st_;

  std::atomic<int> request_{kNone};
  std::atomic<bool> pause_{false};
  std::atomic<bool> stop_{false};
  std::atomic<bool> go_{false};
  std::atomic<bool> skip_{false};
  std::atomic<int> mode_{static_cast<int>(Mode::Idle)};
};

}  // namespace sorter
