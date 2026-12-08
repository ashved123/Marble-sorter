#include "sorter/classifier.hpp"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>

namespace sorter {

double distance(const Features& a, const Features& b) {
  double s = 0;
  for (int i = 0; i < kFeatures; ++i) s += (a[i] - b[i]) * (a[i] - b[i]);
  return std::sqrt(s);
}

MarbleType Classifier::classify(const Reading& r, double* dist_out) const {
  if (dist_out) *dist_out = 0;
  const bool present = r.light_delta > cal_.empty_light_max || r.prox_max > cal_.presence_prox;
  if (!present) return MarbleType::Empty;
  if (r.light_delta < cal_.opaque_light_min) return MarbleType::Clear;

  struct Cand {
    MarbleType t;
    const Features* c;
  };
  const Cand cands[] = {{MarbleType::White, &cal_.white},
                        {MarbleType::Wood, &cal_.wood},
                        {MarbleType::Steel, &cal_.steel}};
  MarbleType best = MarbleType::Unknown;
  double best_d = 1e9;
  for (const auto& c : cands) {
    const double d = distance(r.feat, *c.c);
    if (d < best_d) {
      best_d = d;
      best = c.t;
    }
  }
  if (dist_out) *dist_out = best_d;
  return best_d <= cal_.max_dist ? best : MarbleType::Unknown;
}

// ------------------------------------------------------------ storage
namespace {
void write_feat(std::FILE* f, const char* key, const Features& v) {
  std::fprintf(f, "%s", key);
  for (double x : v) std::fprintf(f, " %.4f", x);
  std::fprintf(f, "\n");
}
bool read_feat(const char* line, const char* key, Features& v) {
  const size_t n = std::strlen(key);
  if (std::strncmp(line, key, n) != 0 || line[n] != ' ') return false;
  Features t{};
  if (std::sscanf(line + n, "%lf %lf %lf %lf %lf %lf", &t[0], &t[1], &t[2], &t[3], &t[4], &t[5]) != 6) return false;
  v = t;
  return true;
}
}  // namespace

void Classifier::print(std::FILE* f) const {
  std::fprintf(f, "empty_light_max %d\n", cal_.empty_light_max);
  std::fprintf(f, "opaque_light_min %d\n", cal_.opaque_light_min);
  std::fprintf(f, "presence_prox %d\n", cal_.presence_prox);
  std::fprintf(f, "max_dist %.4f\n", cal_.max_dist);
  std::fprintf(f, "servo_offset_deg %.2f\n", cal_.servo_offset_deg);
  write_feat(f, "white", cal_.white);
  write_feat(f, "wood", cal_.wood);
  write_feat(f, "steel", cal_.steel);
}

bool Classifier::save(const char* path) const {
  std::FILE* f = std::fopen(path, "w");
  if (!f) return false;
  print(f);
  std::fclose(f);
  return true;
}

bool Classifier::load(const char* path) {
  std::FILE* f = std::fopen(path, "r");
  if (!f) return false;
  Calibration c = cal_;
  char line[160];
  while (std::fgets(line, sizeof line, f)) {
    int i;
    double d;
    if (std::sscanf(line, "empty_light_max %d", &i) == 1) c.empty_light_max = i;
    else if (std::sscanf(line, "opaque_light_min %d", &i) == 1) c.opaque_light_min = i;
    else if (std::sscanf(line, "presence_prox %d", &i) == 1) c.presence_prox = i;
    else if (std::sscanf(line, "max_dist %lf", &d) == 1) c.max_dist = d;
    else if (std::sscanf(line, "servo_offset_deg %lf", &d) == 1) c.servo_offset_deg = d;
    else if (read_feat(line, "white", c.white)) {}
    else if (read_feat(line, "wood", c.wood)) {}
    else if (read_feat(line, "steel", c.steel)) {}
  }
  std::fclose(f);
  cal_ = c;
  return true;
}

// ------------------------------------------------------------ learning
namespace {
struct Stats {
  int n = 0;
  long light_sum = 0;
  int light_min = INT_MAX, light_max = INT_MIN;
  int prox_min = INT_MAX, prox_max = INT_MIN;
  Features feat_sum{};
  void add(const Reading& r) {
    ++n;
    light_sum += r.light_delta;
    light_min = std::min(light_min, r.light_delta);
    light_max = std::max(light_max, r.light_delta);
    prox_min = std::min(prox_min, r.prox_max);
    prox_max = std::max(prox_max, r.prox_max);
    for (int i = 0; i < kFeatures; ++i) feat_sum[i] += r.feat[i];
  }
  Features centroid() const {
    Features c{};
    for (int i = 0; i < kFeatures; ++i) c[i] = feat_sum[i] / n;
    return c;
  }
};
}  // namespace

bool learn(const std::vector<Sample>& samples, Calibration& out, std::string& why) {
  Stats st[kMarbleTypes];
  for (const auto& s : samples) st[static_cast<int>(s.type)].add(s.r);
  const Stats& empty = st[static_cast<int>(MarbleType::Empty)];
  const Stats& clear = st[static_cast<int>(MarbleType::Clear)];
  const Stats& white = st[static_cast<int>(MarbleType::White)];
  const Stats& wood = st[static_cast<int>(MarbleType::Wood)];
  const Stats& steel = st[static_cast<int>(MarbleType::Steel)];

  if (!empty.n || !clear.n || !white.n || !wood.n) {
    why = "need empty, clear, white and wood samples";
    return false;
  }

  Calibration c = out;

  // Clear vs opaque on the light sensor.
  int opaque_min = std::min(white.light_min, wood.light_min);
  if (steel.n) opaque_min = std::min(opaque_min, steel.light_min);
  if (opaque_min <= clear.light_max) {
    why = "light sensor can't split clear from opaque: check flashlight aim";
    return false;
  }
  c.opaque_light_min = (clear.light_max + opaque_min) / 2;

  // Presence: light first, proximity as backup.
  const bool light_sees_clear = clear.light_min > empty.light_max;
  c.empty_light_max = light_sees_clear ? (empty.light_max + clear.light_min) / 2 : empty.light_max + 20;
  int marble_prox_min = std::min({clear.prox_min, white.prox_min, wood.prox_min});
  if (steel.n) marble_prox_min = std::min(marble_prox_min, steel.prox_min);
  if (marble_prox_min > empty.prox_max) {
    c.presence_prox = (empty.prox_max + marble_prox_min) / 2;
  } else {
    c.presence_prox = 255;  // proximity can't tell: disable it
    if (!light_sees_clear) {
      why = "can't tell a clear marble from an empty pocket";
      return false;
    }
  }

  // Colour centroids for the opaque types.
  c.white = white.centroid();
  c.wood = wood.centroid();
  if (steel.n) c.steel = steel.centroid();

  // Accept radius: 2.5x the worst training spread, at least 0.15.
  double spread = 0;
  for (const auto& s : samples) {
    const Features* cen = nullptr;
    if (s.type == MarbleType::White) cen = &c.white;
    if (s.type == MarbleType::Wood) cen = &c.wood;
    if (s.type == MarbleType::Steel && steel.n) cen = &c.steel;
    if (cen) spread = std::max(spread, distance(s.r.feat, *cen));
  }
  c.max_dist = std::max(0.15, spread * 2.5);

  if (distance(c.white, c.wood) < 2.0 * spread) {  // the two clusters overlap
    why = "white and wood look too alike: check the dark box is sealed";
    return false;
  }

  out = c;
  return true;
}

}  // namespace sorter
