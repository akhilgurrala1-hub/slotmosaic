#include "slotmosaic/solver.hpp"
#include <algorithm>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <random>
using namespace slotmosaic;
Day workload(int count, int lanes) {
  Day d{{}, {}, {{0, 10, 20}, {15, 0, 10}, {20, 10, 0}}};
  std::mt19937 rng(71);
  for (int i = 0; i < lanes; ++i)
    d.techs.push_back(
        {std::to_string(i), 480, 1020, {std::to_string(i % 3), "shared"}});
  for (int i = 0; i < count; ++i) {
    int start = 480 + 15 * static_cast<int>(rng() % 30);
    d.jobs.push_back({std::to_string(i),
                      i % 5 == 0 ? "shared" : std::to_string(i % 3),
                      static_cast<int>(rng() % 3), start, start + 60,
                      30 + 15 * static_cast<int>(rng() % 5),
                      10000 + static_cast<int>(rng() % 40000)});
  }
  return d;
}
void bench(int n, int t, int batch) {
  using Clock = std::chrono::steady_clock;
  auto d = workload(n, t);
  auto reference = solve(d);
  std::vector<double> times;
  for (int i = 0; i < 31; ++i) {
    auto start = Clock::now();
    for (int b = 0; b < batch; ++b) {
      auto result = solve(d);
      if (result.exact != reference.exact)
        throw std::logic_error("unstable result");
    }
    times.push_back(
        std::chrono::duration<double, std::micro>(Clock::now() - start)
            .count() /
        batch);
  }
  std::sort(times.begin(), times.end());
  std::cout << n << " jobs / " << t << " techs / "
            << (reference.exact ? "exact" : "heuristic") << " / " << std::fixed
            << std::setprecision(2) << times[15] << " us median\n";
}
int main() {
  bench(9, 3, 100);
  bench(100, 8, 10);
  bench(1000, 24, 1);
}
