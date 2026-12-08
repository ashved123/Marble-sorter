#pragma once
// Shared types for the marble sorter.

#include <array>
#include <cstdint>

namespace sorter {

enum class MarbleType : std::uint8_t { Empty, Clear, White, Wood, Steel, Unknown };
constexpr int kMarbleTypes = 6;

// Sensor-stage bins. A and B are reached through the trindexer,
// C is the start hole straight under the inlet.
enum class Bin : std::uint8_t { A, B, C };

inline const char* name(MarbleType t) {
  switch (t) {
    case MarbleType::Empty: return "empty";
    case MarbleType::Clear: return "clear";
    case MarbleType::White: return "white";
    case MarbleType::Wood: return "wood";
    case MarbleType::Steel: return "steel";
    default: return "unknown";
  }
}

inline const char* name(Bin b) { return b == Bin::A ? "A" : (b == Bin::B ? "B" : "C"); }

// Colour feature vector built from both optical sensors:
// [top sat*cos(hue), top sat*sin(hue), top brightness, side ..., side ..., side ...]
constexpr int kFeatures = 6;
using Features = std::array<double, kFeatures>;

struct OpticalSample {
  double hue = 0.0;     // 0..360
  double sat = 0.0;     // 0..1
  double bright = 0.0;  // 0..1
  int prox = 0;         // 0..255, higher = closer
};

struct Reading {
  int light_delta = 0;  // light-sensor raw minus empty-pocket baseline (bigger = darker)
  OpticalSample top;
  OpticalSample side;
  Features feat{};
  int prox_max = 0;
};

}  // namespace sorter
