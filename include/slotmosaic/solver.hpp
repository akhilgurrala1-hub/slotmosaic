#pragma once
#include <cstdint>
#include <string>
#include <vector>
namespace slotmosaic {
using Money = std::int64_t;
struct Tech {
  std::string name;
  int begin, end;
  std::vector<std::string> skills;
};
struct Job {
  std::string id, skill;
  int zone, early, late, duration;
  Money cents;
};
struct Day {
  std::vector<Tech> techs;
  std::vector<Job> jobs;
  std::vector<std::vector<int>> travel;
};
struct Visit {
  int job, start;
  bool operator==(const Visit &) const = default;
};
using Lane = std::vector<Visit>;
using Calendar = std::vector<Lane>;
struct Stats {
  Money cents = 0;
  int minutes = 0, gaps = 0, idle = 0;
};
struct Result {
  Calendar baseline, plan;
  bool exact;
};
Stats measure(const Day &, const Calendar &);
Result solve(const Day &);
} // namespace slotmosaic
