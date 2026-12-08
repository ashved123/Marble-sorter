#include <cmath>

#include "sorter/config.hpp"
#include "sorter/devices.hpp"

namespace sorter {

HopperIndexer::HopperIndexer()
    : motor_(cfg::HOPPER_MOTOR_PORT, pros::MotorGears::green, pros::MotorUnits::degrees) {
  motor_.set_brake_mode(pros::MotorBrake::hold);
  motor_.tare_position();
}

bool HopperIndexer::feed_one() {
  // Absolute targets so small errors never add up over many feeds.
  for (int attempt = 0; attempt < 2; ++attempt) {
    const double goal = target_ + cfg::HOPPER_STEP_DEG;
    motor_.move_absolute(goal, cfg::HOPPER_RPM);
    const std::uint32_t t0 = pros::millis();
    while (pros::millis() - t0 < static_cast<std::uint32_t>(cfg::HOPPER_TIMEOUT_MS)) {
      if (std::fabs(motor_.get_position() - goal) < 3.0) {
        target_ = goal;
        return true;
      }
      pros::delay(10);
    }
    // Jammed: back off a little and try once more.
    motor_.move_absolute(target_ - 20.0, cfg::HOPPER_RPM);
    pros::delay(400);
  }
  motor_.move_absolute(target_, cfg::HOPPER_RPM);
  return false;
}

void HopperIndexer::stop() { motor_.brake(); }

}  // namespace sorter
