#include <cmath>

#include "sorter/config.hpp"
#include "sorter/devices.hpp"

namespace sorter {

namespace {
constexpr double kDegToRad = 3.14159265358979323846 / 180.0;

OpticalSample average(pros::Optical& s) {
  double x = 0, y = 0, sat = 0, bright = 0;
  long prox = 0;
  const int n = cfg::OPTICAL_SAMPLES;
  for (int i = 0; i < n; ++i) {
    const double h = s.get_hue() * kDegToRad;
    const double st = s.get_saturation();
    x += st * std::cos(h);  // hue is circular: average it as a vector
    y += st * std::sin(h);
    sat += st;
    bright += s.get_brightness();
    prox += s.get_proximity();
    pros::delay(cfg::OPTICAL_SAMPLE_MS);
  }
  OpticalSample o;
  o.sat = sat / n;
  o.bright = bright / n;
  o.prox = static_cast<int>(prox / n);
  double hue = std::atan2(y, x) / kDegToRad;
  o.hue = hue < 0 ? hue + 360.0 : hue;
  return o;
}

void fill(const OpticalSample& o, double* out) {
  out[0] = o.sat * std::cos(o.hue * kDegToRad);
  out[1] = o.sat * std::sin(o.hue * kDegToRad);
  out[2] = o.bright * cfg::BRIGHTNESS_WEIGHT;
}
}  // namespace

Features make_features(const OpticalSample& top, const OpticalSample& side) {
  Features f{};
  fill(top, &f[0]);
  fill(side, &f[3]);
  return f;
}

SensorStation::SensorStation()
    : light_(cfg::LIGHT_SENSOR_PORT),
      flash_(cfg::FLASHLIGHT_PORT, cfg::FLASHLIGHT_VIA_MC29 ? pros::E_ADI_LEGACY_PWM : pros::E_ADI_DIGITAL_OUT),
      top_(cfg::OPTICAL_TOP_PORT),
      side_(cfg::OPTICAL_SIDE_PORT) {}

void SensorStation::init() {
  top_.set_led_pwm(cfg::OPTICAL_LED_PWM);
  side_.set_led_pwm(cfg::OPTICAL_LED_PWM);
  set_flashlight(true);
  pros::delay(250);  // let the bulb and LEDs settle
}

void SensorStation::set_flashlight(bool on) {
  if (cfg::FLASHLIGHT_VIA_MC29) {
    flash_.set_value(on ? 127 : 0);
  } else {
    flash_.set_value(on ? 1 : 0);
  }
}

int SensorStation::raw_light() {
  long sum = 0;
  for (int i = 0; i < cfg::LIGHT_SAMPLES; ++i) {
    sum += light_.get_value();
    pros::delay(cfg::LIGHT_SAMPLE_MS);
  }
  return static_cast<int>(sum / cfg::LIGHT_SAMPLES);
}

void SensorStation::capture_light_baseline() { baseline_ = raw_light(); }

int SensorStation::light_delta() { return raw_light() - baseline_; }

void SensorStation::read_optical(Reading& r) {
  r.top = average(top_);
  r.side = average(side_);
  r.feat = make_features(r.top, r.side);
  r.prox_max = r.top.prox > r.side.prox ? r.top.prox : r.side.prox;
}

}  // namespace sorter
