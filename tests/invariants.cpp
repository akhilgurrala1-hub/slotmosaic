#include "slotmosaic/solver.hpp"
#include <algorithm>
#include <random>
#include <set>
#include <stdexcept>
using namespace slotmosaic;
void require(bool ok) {
  if (!ok)
    throw std::runtime_error("dispatch invariant failed");
}
void verify(const Day &d, const Calendar &c) {
  std::set<int> seen;
  require(c.size() == d.techs.size());
  for (size_t i = 0; i < c.size(); ++i) {
    auto &t = d.techs[i];
    int end = t.begin, zone = -1;
    for (auto v : c[i]) {
      require(seen.insert(v.job).second);
      auto &j = d.jobs.at(v.job);
      require(std::find(t.skills.begin(), t.skills.end(), j.skill) !=
              t.skills.end());
      require(v.start >= end + (zone < 0 ? 0 : d.travel[zone][j.zone]));
      require(v.start >= j.early && v.start <= j.late);
      end = v.start + j.duration;
      require(end <= t.end);
      zone = j.zone;
    }
  }
}
Result tested(const Day &d) {
  auto r = solve(d);
  verify(d, r.baseline);
  verify(d, r.plan);
  require(measure(d, r.plan).cents >= measure(d, r.baseline).cents);
  require(solve(d).plan == r.plan);
  return r;
}
// Independent enumeration of fixed-start assignments to two workers.
Money oracle(const Day &d, size_t k, Calendar &c) {
  if (k == d.jobs.size()) {
    for (auto lane : c) {
      std::sort(lane.begin(), lane.end(),
                [](Visit a, Visit b) { return a.start < b.start; });
      int end = 0, zone = -1;
      for (auto v : lane) {
        auto &j = d.jobs[v.job];
        if (v.start < end + (zone < 0 ? 0 : d.travel[zone][j.zone]))
          return -1;
        end = v.start + j.duration;
        zone = j.zone;
        if (end > 60)
          return -1;
      }
    }
    Money value = 0;
    for (auto &lane : c)
      for (auto v : lane)
        value += d.jobs[v.job].cents;
    return value;
  }
  Money best = oracle(d, k + 1, c);
  for (auto &lane : c) {
    lane.push_back({static_cast<int>(k), d.jobs[k].early});
    best = std::max(best, oracle(d, k + 1, c));
    lane.pop_back();
  }
  return best;
}
int main() {
  Day d{
      {{"A", 0, 60, {"gas"}}, {"B", 0, 60, {"pipe"}}}, {}, {{0, 10}, {20, 0}}};
  require(tested(d).exact);
  d.jobs = {{"1", "gas", 0, 0, 0, 25, 123},
            {"2", "gas", 1, 35, 35, 25, 456},
            {"3", "wiring", 0, 0, 0, 1, 999}};
  require(measure(d, tested(d).plan).cents == 579);
  d.travel[0][1] = 11;
  require(measure(d, tested(d).plan).cents == 456);
  d.jobs = {{"a", "gas", 0, 0, 40, 20, 500}, {"b", "gas", 0, 0, 0, 40, 800}};
  auto r = tested(d);
  require(r.exact && measure(d, r.plan).cents == 1300 &&
          measure(d, r.baseline).cents == 500);
  d.techs[1].skills = {"gas"};
  std::mt19937 random(1234);
  for (int i = 0; i < 60; ++i) {
    d.jobs.clear();
    for (int j = 0; j < 7; ++j) {
      int start = static_cast<int>(random() % 50);
      d.jobs.push_back({std::to_string(j), "gas", j % 2, start, start,
                        5 + static_cast<int>(random() % 16),
                        1 + static_cast<int>(random() % 900)});
    }
    Calendar empty(2);
    auto result = tested(d);
    require(result.exact &&
            measure(d, result.plan).cents == oracle(d, 0, empty));
  }
  for (int i = 0; i < 1000 - 7; ++i)
    d.jobs.push_back(
        {std::to_string(i + 7), "gas", i % 2, 0, 50, 10, 1000000000});
  auto large = tested(d);
  require(!large.exact && measure(d, large.plan).cents > 2147483647);
}
