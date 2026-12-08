// Marble sorter - PROS entry points.
// The sorter runs in its own task, controlled from the brain screen buttons.
// Nothing happens in the competition callbacks: this isn't a competition robot.

#include "main.h"

#include <cstdio>

#include "pros/llemu.hpp"
#include "sorter/classifier.hpp"
#include "sorter/config.hpp"
#include "sorter/devices.hpp"
#include "sorter/sorter.hpp"
#include "sorter/ui.hpp"

namespace {
sorter::Hardware* hw = nullptr;
sorter::Classifier* classifier = nullptr;
sorter::Sorter* machine = nullptr;
}  // namespace

void initialize() {
  pros::lcd::initialize();

  hw = new sorter::Hardware();
  classifier = new sorter::Classifier();
  if (pros::usd::is_installed() && classifier->load(sorter::cfg::CALIB_FILE)) {
    std::printf("[sorter] calibration loaded from SD\n");
  } else {
    std::printf("[sorter] using default calibration - run CALIB first\n");
  }

  machine = new sorter::Sorter(*hw, *classifier);
  machine->start_task();
  sorter::ui::begin(*machine);
}

void disabled() {}
void competition_initialize() {}
void autonomous() {}

void opcontrol() {
  while (true) pros::delay(100);
}
