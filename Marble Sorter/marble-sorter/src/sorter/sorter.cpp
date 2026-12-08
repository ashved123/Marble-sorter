#include "sorter/sorter.hpp"

#include <cstdarg>
#include <cstdio>
#include <vector>

#include "sorter/config.hpp"

namespace sorter {

namespace {
// RAII guard that works on both PROS 3 and PROS 4 mutexes.
class Lock {
 public:
  explicit Lock(pros::Mutex& m) : m_(m) { m_.take(TIMEOUT_MAX); }
  ~Lock() { m_.give(); }

 private:
  pros::Mutex& m_;
};
using P = Trindexer::Pos;
}  // namespace

const char* name(Mode m) {
  switch (m) {
    case Mode::Idle: return "IDLE";
    case Mode::Running: return "RUN";
    case Mode::Paused: return "PAUSED";
    case Mode::Calibrating: return "CAL";
    case Mode::Done: return "DONE";
    default: return "ERROR";
  }
}

const char* name(Step s) {
  switch (s) {
    case Step::Homing: return "homing";
    case Step::Feed: return "feed";
    case Step::Arrive: return "arrive";
    case Step::ToLight: return "to light";
    case Step::ReadLight: return "read light";
    case Step::ToDark: return "to dark box";
    case Step::ReadDark: return "read colour";
    case Step::Route: return "route";
    case Step::Return: return "return";
    default: return "-";
  }
}

Sorter::Sorter(Hardware& hw, Classifier& cls) : hw_(hw), cls_(cls) {}

void Sorter::start_task() {
  if (!task_) task_ = new pros::Task([this] { loop(); });
}

// ------------------------------------------------------------------ buttons
void Sorter::press_left() {
  const Mode m = static_cast<Mode>(mode_.load());
  if (m == Mode::Running) pause_ = true;
  else if (m == Mode::Paused) pause_ = false;
  else if (m == Mode::Idle || m == Mode::Done || m == Mode::Error) request_ = kStart;
}

void Sorter::press_center() {
  const Mode m = static_cast<Mode>(mode_.load());
  if (m == Mode::Calibrating) go_ = true;
  else if (m == Mode::Idle || m == Mode::Done || m == Mode::Error) request_ = kCalibrate;
}

void Sorter::press_right() {
  const Mode m = static_cast<Mode>(mode_.load());
  if (m == Mode::Calibrating) skip_ = true;
  else if (m == Mode::Running || m == Mode::Paused) stop_ = true;
  else if (m == Mode::Done || m == Mode::Error) set_mode(Mode::Idle);
}

Status Sorter::status() {
  Lock l(mtx_);
  return st_;
}

// ------------------------------------------------------------------ helpers
void Sorter::set_mode(Mode m) {
  {
    Lock l(mtx_);
    st_.mode = m;
    if (m == Mode::Idle || m == Mode::Done || m == Mode::Error) st_.step = Step::None;
  }
  mode_ = static_cast<int>(m);
}

void Sorter::set_msg(const char* fmt, ...) {
  char buf[64];
  va_list ap;
  va_start(ap, fmt);
  std::vsnprintf(buf, sizeof buf, fmt, ap);
  va_end(ap);
  {
    Lock l(mtx_);
    std::snprintf(st_.msg, sizeof st_.msg, "%s", buf);
  }
  std::printf("[sorter] %s\n", buf);
}

void Sorter::set_prompt(const char* fmt, ...) {
  char buf[64];
  va_list ap;
  va_start(ap, fmt);
  std::vsnprintf(buf, sizeof buf, fmt, ap);
  va_end(ap);
  Lock l(mtx_);
  std::snprintf(st_.prompt, sizeof st_.prompt, "%s", buf);
}

void Sorter::log_reading(const char* tag, MarbleType t, const Reading& r, double dist) {
  // CSV on the PROS terminal (pros terminal / pros mut), handy for tuning.
  std::printf("%s,%lu,%s,%d,%.1f,%.3f,%.3f,%d,%.1f,%.3f,%.3f,%d,%.3f\n", tag,
              static_cast<unsigned long>(pros::millis()), name(t), r.light_delta, r.top.hue, r.top.sat,
              r.top.bright, r.top.prox, r.side.hue, r.side.sat, r.side.bright, r.side.prox, dist);
}

bool Sorter::checkpoint(Step s) {
  {
    Lock l(mtx_);
    st_.step = s;
  }
  while (pause_ && !stop_) {
    if (static_cast<Mode>(mode_.load()) != Mode::Paused) set_mode(Mode::Paused);
    pros::delay(20);
  }
  if (static_cast<Mode>(mode_.load()) == Mode::Paused) set_mode(Mode::Running);
  return !stop_;
}

void Sorter::halt() {
  hw_.hopper.stop();
  hw_.detector.stop();
  hw_.tri.go(P::BlockA);
  set_mode(Mode::Idle);
  set_msg("Stopped");
}

void Sorter::fail(const char* msg) {
  hw_.hopper.stop();
  hw_.detector.stop();
  hw_.tri.go(P::BlockA);
  set_mode(Mode::Error);
  set_msg("ERROR: %s", msg);
}

// ------------------------------------------------------------------ motion
bool Sorter::prepare() {
  if (!checkpoint(Step::Homing)) return false;
  hw_.sensors.init();
  hw_.tri.set_offset(cls_.cal().servo_offset_deg);

  // Trindexer sanity check: at home the wedge should be pressing the switch.
  hw_.tri.go(P::Home);
  pros::delay(cfg::TRI_MOVE_MS * 2);
  if (!hw_.tri.switch_pressed()) std::printf("[sorter] warning: trindexer switch not pressed at home\n");

  // Open the start hole so anything left in the pocket purges to bin C while homing.
  hw_.tri.go(P::Receive);
  pros::delay(cfg::TRI_MOVE_MS);
  if (!hw_.detector.home()) {
    fail("detector homing failed");
    return false;
  }
  pros::delay(cfg::DROP_MS);
  hw_.tri.go(P::BlockA);
  pros::delay(cfg::TRI_MOVE_MS);

  // Light baseline with an empty pocket in front of the flashlight.
  if (!hw_.detector.move_to(cfg::DET_LIGHT_DEG)) {
    fail("detector jammed");
    return false;
  }
  hw_.sensors.capture_light_baseline();
  std::printf("[sorter] light baseline %d\n", hw_.sensors.light_baseline());
  if (!hw_.detector.move_to(cfg::DET_INLET_DEG)) {
    fail("detector jammed");
    return false;
  }
  return !stop_;
}

bool Sorter::measure(Reading& r) {
  if (!checkpoint(Step::ToLight) || !hw_.detector.move_to(cfg::DET_LIGHT_DEG)) return false;
  if (!checkpoint(Step::ReadLight)) return false;
  r.light_delta = hw_.sensors.light_delta();
  if (!checkpoint(Step::ToDark) || !hw_.detector.move_to(cfg::DET_DARK_DEG)) return false;
  if (!checkpoint(Step::ReadDark)) return false;
  hw_.sensors.read_optical(r);
  return true;
}

bool Sorter::route(Bin b) {
  if (!checkpoint(Step::Route)) return false;
  hw_.tri.go(P::Receive);  // pocket under the exit hole, start hole open
  pros::delay(cfg::TRI_MOVE_MS);

  if (b == Bin::C) {
    // Back clockwise to the inlet: the marble falls through the open start hole.
    if (!hw_.detector.move_to(cfg::DET_INLET_DEG)) return false;
    pros::delay(cfg::DROP_MS);
    if (!checkpoint(Step::Return)) return false;
    hw_.tri.go(P::BlockA);
    pros::delay(cfg::TRI_MOVE_MS);
    return true;
  }

  // A or B: on to the exit hole, the marble drops into the trindexer pocket.
  if (!hw_.detector.move_to(cfg::DET_EXIT_DEG)) return false;
  pros::delay(cfg::DROP_MS);
  hw_.tri.go(b == Bin::A ? P::BlockA : P::BinB);
  const std::uint32_t t0 = pros::millis();
  // The detector returns while the trindexer swings and drops.
  if (!checkpoint(Step::Return) || !hw_.detector.move_to(cfg::DET_INLET_DEG)) return false;
  const std::uint32_t need = cfg::TRI_MOVE_MS + cfg::TRI_DROP_MS;
  const std::uint32_t spent = pros::millis() - t0;
  if (spent < need) pros::delay(need - spent);
  if (b == Bin::B) {
    hw_.tri.go(P::BlockA);
    pros::delay(cfg::TRI_MOVE_MS);
  }
  return true;
}

// ------------------------------------------------------------------ main loop
void Sorter::loop() {
  while (true) {
    const int req = request_.exchange(kNone);
    if (req == kStart) run();
    else if (req == kCalibrate) calibrate();
    pros::delay(20);
  }
}

void Sorter::run() {
  stop_ = false;
  pause_ = false;
  {
    Lock l(mtx_);
    st_.counts.fill(0);
    st_.empty_streak = 0;
  }
  set_mode(Mode::Running);
  set_prompt("");
  set_msg("Homing");
  if (!prepare()) {
    if (stop_) halt();
    return;
  }
  set_msg("Sorting");
  std::printf("tag,t_ms,type,light,top_h,top_s,top_b,top_p,side_h,side_s,side_b,side_p,dist\n");

  auto bail = [this](const char* why) {
    if (stop_) halt();
    else fail(why);
  };

  int empty_streak = 0;
  while (true) {
    if (!checkpoint(Step::Feed)) return halt();
    hw_.tri.go(P::BlockA);  // start hole must be closed before a marble lands
    if (!hw_.hopper.feed_one()) return fail("hopper jammed");
    if (!checkpoint(Step::Arrive)) return halt();
    pros::delay(cfg::FEED_TO_POCKET_MS);

    Reading r;
    if (!measure(r)) return bail("detector jammed");
    double dist = 0;
    const MarbleType t = cls_.classify(r, &dist);
    log_reading("sort", t, r, dist);
    int total = 0;
    {
      Lock l(mtx_);
      st_.last = r;
      st_.last_type = t;
      st_.last_dist = dist;
      st_.counts[static_cast<int>(t)]++;
      for (int i = 0; i < kMarbleTypes; ++i)
        if (i != static_cast<int>(MarbleType::Empty)) total += st_.counts[i];
    }

    if (t == MarbleType::Empty) {
      // Nothing arrived: hopper empty, or the marble was steel and left by the gate.
      ++empty_streak;
      {
        Lock l(mtx_);
        st_.empty_streak = empty_streak;
      }
      if (!checkpoint(Step::Return) || !hw_.detector.move_to(cfg::DET_INLET_DEG)) return bail("detector jammed");
      if (empty_streak >= cfg::EMPTY_CYCLES_TO_FINISH) {
        set_mode(Mode::Done);
        set_msg("Done: %d sorted", total);
        return;
      }
      continue;
    }

    empty_streak = 0;
    {
      Lock l(mtx_);
      st_.empty_streak = 0;
    }
    const Bin b = cfg::bin_for(t);
    set_msg("%s -> bin %s", name(t), name(b));
    if (!route(b)) return bail("detector jammed");
  }
}

// ------------------------------------------------------------------ calibration
void Sorter::wait_go(bool& skipped) {
  go_ = false;
  skip_ = false;
  while (true) {
    if (go_.exchange(false)) {
      skipped = false;
      return;
    }
    if (skip_.exchange(false)) {
      skipped = true;
      return;
    }
    pros::delay(20);
  }
}

void Sorter::calibrate() {
  stop_ = false;
  pause_ = false;
  set_mode(Mode::Calibrating);
  set_prompt("");
  set_msg("Calibration: homing");
  if (!prepare()) return;

  // 1. Trindexer servo offset from the limit switch.
  set_msg("Finding trindexer switch");
  double off = 0;
  if (hw_.tri.find_switch(off)) {
    cls_.cal().servo_offset_deg = off;
    set_msg("Servo offset %.1f deg", off);
  } else {
    set_msg("Switch never closed: offset kept");
  }
  pros::delay(1000);

  // 2. Labelled samples. Each marble is carried through both stations,
  //    then dropped out the start hole into bin C.
  std::vector<Sample> samples;
  const MarbleType order[] = {MarbleType::Empty, MarbleType::Clear, MarbleType::White, MarbleType::Wood,
                              MarbleType::Steel};
  std::printf("tag,t_ms,type,light,top_h,top_s,top_b,top_p,side_h,side_s,side_b,side_p,dist\n");
  for (MarbleType t : order) {
    for (int k = 1; k <= cfg::CAL_REPEATS; ++k) {
      if (t == MarbleType::Empty) set_prompt("Leave the pocket EMPTY (%d/%d)", k, cfg::CAL_REPEATS);
      else set_prompt("Drop 1 %s marble in the inlet (%d/%d)", name(t), k, cfg::CAL_REPEATS);
      set_msg("CENTER=go  RIGHT=skip %s", name(t));
      bool skipped = false;
      wait_go(skipped);
      if (skipped) break;
      Reading r;
      if (!measure(r) || !route(Bin::C)) {
        set_prompt("");
        fail("detector jammed");
        return;
      }
      samples.push_back({t, r});
      log_reading("cal", t, r, 0);
      Lock l(mtx_);
      st_.last = r;
      st_.last_type = t;
    }
  }
  set_prompt("");

  // 3. Fit thresholds and centroids, then save.
  Calibration c = cls_.cal();
  std::string why;
  if (!learn(samples, c, why)) {
    std::printf("[sorter] calibration failed: %s\n", why.c_str());
    set_prompt("%s", why.c_str());
    set_msg("Calibration failed");
    set_mode(Mode::Idle);
    return;
  }
  cls_.cal() = c;
  const bool saved = pros::usd::is_installed() && cls_.save(cfg::CALIB_FILE);
  std::printf("[sorter] new calibration:\n");
  cls_.print(stdout);
  set_msg(saved ? "Calibration saved to SD" : "Calibrated (no SD card: not saved)");
  set_mode(Mode::Idle);
}

}  // namespace sorter
