#pragma once
// Brain-screen UI (LLEMU). Left = start/pause, centre = calibrate / go, right = stop / skip.

#include "sorter/sorter.hpp"

namespace sorter::ui {

void begin(Sorter& s);  // registers the buttons and starts the screen task

}  // namespace sorter::ui
