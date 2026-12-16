#include "slotmosaic/solver.hpp"
#include <algorithm>
#include <numeric>
#include <tuple>
namespace slotmosaic {
namespace {
bool skilled(const Tech &t, const Job &j) {
  return std::find(t.skills.begin(), t.skills.end(), j.skill) != t.skills.end();
}
int ready(const Day &d, const Visit &v, const Job &next) {
  const auto &prev = d.jobs[v.job];
  return v.start + prev.duration + d.travel[prev.zone][next.zone];
}
// Propagate earliest starts or protect existing bookings.
bool place(const Day &d, const Tech &t, Lane &lane, bool fixed) {
  const Visit *prev = nullptr;
  for (auto &v : lane) {
    const auto &j = d.jobs[v.job];
    int start = std::max(j.early, prev ? ready(d, *prev, j) : t.begin);
    if (!fixed || v.start < 0)
      v.start = start;
    if (v.start < start || v.start > j.late || v.start + j.duration > t.end)
      return false;
    prev = &v;
  }
  return true;
}
bool better(Stats a, Stats b) {
  return std::tuple{a.cents, a.minutes, -a.idle} >
         std::tuple{b.cents, b.minutes, -b.idle};
}
bool insert(const Day &d, Calendar &c, int job, bool fixed) {
  Lane trial;
  for (size_t i = 0; i < c.size(); ++i) {
    if (!skilled(d.techs[i], d.jobs[job]))
      continue;
    for (size_t p = 0; p <= c[i].size(); ++p) {
      trial.assign(c[i].begin(), c[i].end());
      trial.insert(trial.begin() + p, Visit{job, -1});
      if (place(d, d.techs[i], trial, fixed)) {
        c[i].swap(trial);
        return true;
      }
    }
  }
  return false;
}
void improve(const Day &d, Calendar &c, const std::vector<int> &order) {
  std::vector<bool> used(order.size());
  for (auto &lane : c)
    for (auto v : lane)
      used[v.job] = true;
  for (int job : order) {
    if (used[job] || insert(d, c, job, false))
      continue;
    for (size_t i = 0; i < c.size() && !used[job]; ++i) {
      if (!skilled(d.techs[i], d.jobs[job]))
        continue;
      for (size_t p = 0; p < c[i].size(); ++p) {
        const auto &incoming = d.jobs[job];
        const auto &outgoing = d.jobs[c[i][p].job];
        auto gain = std::tie(incoming.cents, incoming.duration) <=>
                    std::tie(outgoing.cents, outgoing.duration);
        if (gain < 0)
          continue;
        int idle = gain == 0 ? measure(d, c).idle : 0;
        Lane old = c[i];
        c[i][p] = {job, -1};
        if (place(d, d.techs[i], c[i], false) &&
            (gain > 0 || measure(d, c).idle < idle)) {
          used[old[p].job] = false;
          used[job] = true;
          break;
        }
        c[i].swap(old);
      }
    }
  }
}
struct Search {
  const Day &d;
  Calendar &best;
  Calendar current;
  Stats score;
  int remaining = 200000;
  void walk(size_t i, unsigned used, Money earned, Money available) {
    if (remaining <= 0)
      return;
    --remaining;
    if (earned + available < score.cents)
      return;
    if (i == current.size() || available == 0) {
      auto candidate = measure(d, current);
      if (better(candidate, score)) {
        score = candidate;
        best = current;
      }
      return;
    }
    auto &lane = current[i];
    const auto &t = d.techs[i];
    Money reachable = 0;
    for (size_t k = 0; k < d.jobs.size(); ++k) {
      if (used & (1u << k))
        continue;
      const auto &j = d.jobs[k];
      bool possible = false;
      for (size_t r = i; r < current.size(); ++r) {
        const auto &tech = d.techs[r];
        int earliest = current[r].empty()
                           ? tech.begin
                           : current[r].back().start +
                                 d.jobs[current[r].back().job].duration;
        int a = std::max(earliest, j.early);
        if (a <= j.late && a + j.duration <= tech.end && skilled(tech, j)) {
          possible = true;
          break;
        }
      }
      if (possible)
        reachable += j.cents;
    }
    if (earned + reachable < score.cents)
      return;
    for (size_t k = 0; k < d.jobs.size() && remaining > 0; ++k) {
      if (used & (1u << k))
        continue;
      const auto &j = d.jobs[k];
      if (!skilled(t, j))
        continue;
      int start =
          std::max(j.early, lane.empty() ? t.begin : ready(d, lane.back(), j));
      if (start > j.late || start + j.duration > t.end)
        continue;
      lane.push_back({static_cast<int>(k), start});
      walk(i, used | (1u << k), earned + j.cents, available - j.cents);
      lane.pop_back();
    }
    walk(i + 1, used, earned, available);
  }
};
} // namespace
Stats measure(const Day &d, const Calendar &c) {
  Stats s;
  int shortest = 1441;
  for (auto &j : d.jobs)
    shortest = std::min(shortest, j.duration);
  for (auto &lane : c) {
    const Visit *prev = nullptr;
    for (auto &v : lane) {
      const auto &j = d.jobs[v.job];
      s.cents += j.cents;
      s.minutes += j.duration;
      if (prev) {
        int gap = v.start - ready(d, *prev, j);
        if (gap > 0 && gap < shortest) {
          ++s.gaps;
          s.idle += gap;
        }
      }
      prev = &v;
    }
  }
  return s;
}
Result solve(const Day &d) {
  Calendar base(d.techs.size()), plan(base);
  std::vector<int> order(d.jobs.size());
  std::iota(order.begin(), order.end(), 0);
  Money total = 0;
  for (int k : order) {
    insert(d, base, k, true);
    total += d.jobs[k].cents;
  }
  std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
    return d.jobs[a].cents * d.jobs[b].duration >
           d.jobs[b].cents * d.jobs[a].duration;
  });
  for (int k : order)
    insert(d, plan, k, false);
  if (better(measure(d, base), measure(d, plan)))
    plan = base;
  improve(d, plan, order);
  bool exact = false;
  if (order.size() <= 12) {
    Search search{d, plan, Calendar(d.techs.size()), measure(d, plan)};
    search.walk(0, 0, 0, total);
    exact = search.remaining > 0;
  }
  return {std::move(base), std::move(plan), exact};
}
} // namespace slotmosaic
