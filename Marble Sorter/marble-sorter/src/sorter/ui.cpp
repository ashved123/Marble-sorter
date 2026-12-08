#include "sorter/ui.hpp"

#include "pros/llemu.hpp"
#include "sorter/config.hpp"

namespace sorter::ui {

namespace {
Sorter* g_sorter = nullptr;

void on_left() { if (g_sorter) g_sorter->press_left(); }
void on_center() { if (g_sorter) g_sorter->press_center(); }
void on_right() { if (g_sorter) g_sorter->press_right(); }

int count(const Status& s, MarbleType t) { return s.counts[static_cast<int>(t)]; }

void draw(const Status& s) {
  pros::lcd::print(0, "MARBLE SORTER  %-7s %s", name(s.mode), name(s.step));
  pros::lcd::print(1, "clear %-3d white %-3d wood %-3d", count(s, MarbleType::Clear), count(s, MarbleType::White),
                   count(s, MarbleType::Wood));
  pros::lcd::print(2, "steel %-3d unknown %-3d empty %d/%d", count(s, MarbleType::Steel),
                   count(s, MarbleType::Unknown), s.empty_streak, cfg::EMPTY_CYCLES_TO_FINISH);
  pros::lcd::print(3, "last: %-7s light %-5d d %.2f", name(s.last_type), s.last.light_delta, s.last_dist);
  pros::lcd::print(4, "top  h%3.0f s%.2f b%.2f p%3d", s.last.top.hue, s.last.top.sat, s.last.top.bright,
                   s.last.top.prox);
  pros::lcd::print(5, "side h%3.0f s%.2f b%.2f p%3d", s.last.side.hue, s.last.side.sat, s.last.side.bright,
                   s.last.side.prox);
  pros::lcd::print(6, "%s", s.prompt[0] ? s.prompt : s.msg);
  switch (s.mode) {
    case Mode::Running: pros::lcd::set_text(7, "[PAUSE]        [   -   ]     [STOP]"); break;
    case Mode::Paused: pros::lcd::set_text(7, "[RESUME]       [   -   ]     [STOP]"); break;
    case Mode::Calibrating: pros::lcd::set_text(7, "[   -   ]      [  GO  ]      [SKIP]"); break;
    case Mode::Done:
    case Mode::Error: pros::lcd::set_text(7, "[START]        [CALIB]       [CLEAR]"); break;
    default: pros::lcd::set_text(7, "[START]        [CALIB]       [  -  ]"); break;
  }
}
}  // namespace

void begin(Sorter& s) {
  g_sorter = &s;
  pros::lcd::register_btn0_cb(on_left);
  pros::lcd::register_btn1_cb(on_center);
  pros::lcd::register_btn2_cb(on_right);
  new pros::Task([] {
    while (true) {
      if (g_sorter) draw(g_sorter->status());
      pros::delay(100);
    }
  });
}

}  // namespace sorter::ui
