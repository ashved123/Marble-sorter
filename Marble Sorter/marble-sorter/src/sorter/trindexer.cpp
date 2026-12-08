#include <algorithm>
#include <cmath>

#include "sorter/config.hpp"
#include "sorter/devices.hpp"

namespace sorter {

Trindexer::Trindexer()
    : servo_(cfg::SERVO_PORT, pros::E_ADI_LEGACY_SERVO), switch_(cfg::LIMIT_SWITCH_PORT) {}

void Trindexer::command_servo_deg(double servo_deg) {
  const double half = cfg::SERVO_RANGE_DEG / 2.0;
  const int value = static_cast<int>(std::lround(std::clamp(servo_deg, -half, half) * 127.0 / half));
  servo_.set_value(value);
}

void Trindexer::go_deg(double tri_deg) { command_servo_deg(cfg::TRI_SERVO_SIGN * tri_deg + offset_); }

void Trindexer::go(Pos p) {
  switch (p) {
    case Pos::Home: go_deg(cfg::TRI_HOME_DEG); break;
    case Pos::BinB: go_deg(cfg::TRI_BIN_B_DEG); break;
    case Pos::Receive: go_deg(cfg::TRI_RECEIVE_DEG); break;
    case Pos::BlockA: go_deg(cfg::TRI_BLOCK_A_DEG); break;
  }
}

bool Trindexer::switch_pressed() { return switch_.get_value() != 0; }

bool Trindexer::find_switch(double& offset_out) {
  // Sweep from well clear of home toward it in small steps with no offset.
  // Where the switch closes is where the wedge really is at TRI_HOME_DEG.
  const double half = cfg::SERVO_RANGE_DEG / 2.0;
  for (double d = cfg::TRI_HOME_DEG + 25.0; d >= cfg::TRI_HOME_DEG - 10.0; d -= 0.5) {
    const double s = cfg::TRI_SERVO_SIGN * d;
    if (std::fabs(s) > half) break;  // end of servo travel
    command_servo_deg(s);
    pros::delay(40);
    if (switch_pressed()) {
      offset_ = s - cfg::TRI_SERVO_SIGN * cfg::TRI_HOME_DEG;
      offset_out = offset_;
      go(Pos::BlockA);
      return true;
    }
  }
  go(Pos::BlockA);
  return false;
}

}  // namespace sorter
