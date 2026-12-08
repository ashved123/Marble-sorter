#pragma once
// Turns a Reading into a MarbleType.
//  1. Presence: light delta or optical proximity says something is in the pocket.
//  2. Clear vs opaque: how much the marble blocks the flashlight.
//  3. Opaque marbles: nearest calibrated colour centroid (white / wood / steel).

#include <cstdio>
#include <string>
#include <vector>

#include "sorter/types.hpp"

namespace sorter {

struct Calibration {
  int empty_light_max = 150;    // light delta at or below this = nothing blocking the light
  int opaque_light_min = 1200;  // light delta at or above this = opaque marble
  int presence_prox = 60;       // optical proximity above this = something in the dark box
  double max_dist = 0.6;        // farther than this from every centroid = unknown
  double servo_offset_deg = 0.0;
  // Placeholder centroids: run calibration mode to replace them.
  Features white{0.06, 0.05, 0.85, 0.06, 0.05, 0.85};
  Features wood{0.48, 0.28, 0.35, 0.48, 0.28, 0.35};
  Features steel{-0.09, -0.03, 0.30, -0.09, -0.03, 0.30};
};

struct Sample {
  MarbleType type;
  Reading r;
};

class Classifier {
 public:
  Calibration& cal() { return cal_; }
  const Calibration& cal() const { return cal_; }

  MarbleType classify(const Reading& r, double* dist_out = nullptr) const;

  bool load(const char* path);
  bool save(const char* path) const;
  void print(std::FILE* out) const;

 private:
  Calibration cal_;
};

double distance(const Features& a, const Features& b);

// Builds a new calibration from labelled samples. Needs Empty, Clear, White and Wood;
// Steel is optional. Returns false with a reason if the classes can't be separated.
bool learn(const std::vector<Sample>& samples, Calibration& out, std::string& why);

}  // namespace sorter
