#include <algorithm>
#include <cmath>

#include "sorter/config.hpp"
#include "sorter/devices.hpp"

namespace sorter {

DetectorIndexer::DetectorIndexer()
    : motor_(cfg::DETECTOR_MOTOR_PORT, pros::MotorGears::green, pros::MotorUnits::degrees) {
  motor_.set_brake_mode(pros::MotorBrake::hold);
}

double DetectorIndexer::to_motor(double indexer_deg) const {
  return (indexer_deg - cfg::DET_HOME_STOP_DEG) / cfg::DETECTOR_RATIO;
}

double DetectorIndexer::position_deg() const {
  return motor_.get_position() * cfg::DETECTOR_RATIO + cfg::DET_HOME_STOP_DEG;
}

bool DetectorIndexer::home() {
  homed_ = false;
  // Push gently clockwise (negative) until the disc stops on the home stop.
  motor_.move_voltage(-cfg::DET_HOME_MV);
  const std::uint32_t t0 = pros::millis();
  std::uint32_t still_since = 0;
  pros::delay(250);  // let it start moving
  bool stalled = false;
  while (pros::millis() - t0 < static_cast<std::uint32_t>(cfg::DET_HOME_TIMEOUT_MS)) {
    if (std::fabs(motor_.get_actual_velocity()) < 3.0) {
      if (still_since == 0) still_since = pros::millis();
      if (pros::millis() - still_since > 150) {
        stalled = true;
        break;
      }
    } else {
      still_since = 0;
    }
    pros::delay(10);
  }
  motor_.move_voltage(0);
  pros::delay(100);
  if (!stalled) return false;
  motor_.tare_position();
  homed_ = true;
  return move_to(cfg::DET_INLET_DEG);
}

bool DetectorIndexer::move_to(double indexer_deg) {
  if (!homed_) return false;
  indexer_deg = std::clamp(indexer_deg, cfg::DET_HOME_STOP_DEG + 1.0, cfg::DET_MAX_DEG);
  const double goal = to_motor(indexer_deg);
  const double tol = cfg::DET_TOLERANCE_DEG / cfg::DETECTOR_RATIO;
  motor_.move_absolute(goal, cfg::DET_RPM);

  const std::uint32_t t0 = pros::millis();
  std::uint32_t inside_since = 0;
  while (pros::millis() - t0 < static_cast<std::uint32_t>(cfg::DET_TIMEOUT_MS)) {
    if (std::fabs(motor_.get_position() - goal) < tol) {
      if (inside_since == 0) inside_since = pros::millis();
      if (pros::millis() - inside_since >= static_cast<std::uint32_t>(cfg::DET_SETTLE_MS)) return true;
    } else {
      inside_since = 0;
    }
    pros::delay(10);
  }
  homed_ = false;  // lost or jammed: force a re-home
  motor_.brake();
  return false;
}

void DetectorIndexer::stop() { motor_.brake(); }

}  // namespace sorter
