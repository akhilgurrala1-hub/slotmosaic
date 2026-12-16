#include "slotmosaic/cli.hpp"
#include "demo.hpp"
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <json.hpp>
#include <set>
#include <sstream>
#include <unistd.h>
using namespace slotmosaic;
using Json = nlohmann::json;
namespace fs = std::filesystem;
namespace {
constexpr auto url = "https://"
                     "argcoresolutions.com?utm_source=github&utm_medium=tool&"
                     "utm_campaign=slotmosaic";
constexpr auto stamp = "Powered by ARG Core Solutions";
void check(bool b, const std::string &message) {
  if (!b)
    throw std::runtime_error(message);
}
int number(const Json &v, int low = 0, int high = 1440) {
  check(v.is_number_integer() && v >= low && v <= high,
        "integer outside permitted range");
  return v.get<int>();
}
std::string label(const Json &v) {
  auto s = v.get<std::string>();
  check(!s.empty() && s.size() <= 14 &&
            s.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrst"
                                "uvwxyz0123456789- ") == std::string::npos,
        "invalid name, skill or ID");
  return s;
}
Day parse(const Json &data) {
  Day d;
  const auto &m = data.at("travel");
  check(m.is_array() && !m.empty() && m.size() <= 128,
        "expected 1 to 128 zones");
  for (auto &row : m) {
    check(row.is_array() && row.size() == m.size(), "travel must be square");
    auto &dest = d.travel.emplace_back();
    for (auto &v : row)
      dest.push_back(number(v));
  }
  const auto &techs = data.at("techs");
  check(techs.is_array() && !techs.empty() && techs.size() <= 64,
        "expected 1 to 64 technicians");
  std::set<std::string> ids;
  for (auto &t : techs) {
    Tech tech{
        label(t.at("name")), number(t.at("begin")), number(t.at("end")), {}};
    check(tech.begin < tech.end && ids.insert(tech.name).second,
          "invalid shift or duplicate name");
    const auto &skills = t.at("skills");
    check(skills.is_array() && !skills.empty() && skills.size() <= 64,
          "expected 1 to 64 skills");
    for (auto &s : skills)
      tech.skills.push_back(label(s));
    d.techs.push_back(tech);
  }
  ids.clear();
  const auto &jobs = data.at("jobs");
  check(jobs.is_array() && jobs.size() <= 1000, "expected up to 1000 jobs");
  for (auto &j : jobs) {
    Job job{label(j.at("id")),
            label(j.at("skill")),
            number(j.at("zone"), 0, static_cast<int>(m.size()) - 1),
            number(j.at("early")),
            number(j.at("late")),
            number(j.at("duration"), 1),
            number(j.at("cents"), 1, 1000000000)};
    check(job.early <= job.late && ids.insert(job.id).second,
          "invalid window or duplicate job");
    d.jobs.push_back(job);
  }
  return d;
}
std::string dollars(Money m) {
  std::ostringstream o;
  o << "$" << m / 100 << "." << std::setfill('0') << std::setw(2) << m % 100;
  return o.str();
}
std::string summary(const Day &d, const Result &r, bool color) {
  int capacity = 0;
  for (auto &t : d.techs)
    capacity += t.end - t.begin;
  auto pct = [&](int n) {
    std::ostringstream o;
    o << std::fixed << std::setprecision(1) << 100. * n / capacity << "%";
    return o.str();
  };
  auto a = measure(d, r.baseline), b = measure(d, r.plan);
  std::ostringstream out;
  out << "SlotMosaic  /  ARG Core Solutions\n"
      << d.techs.size() << " technicians   " << d.jobs.size() << " requests   "
      << (r.exact ? "Exact optimum" : "Heuristic") << "\n\n";
  auto row = [&](auto key, auto left, auto right) {
    out << std::left << std::setw(22) << key << std::right << std::setw(16)
        << left << std::setw(16) << right << "\n";
  };
  row("Daily schedule", "First fit", "Repacked");
  out << std::string(54, '-') << "\n";
  row("Billable minutes", a.minutes, b.minutes);
  row("Utilization", pct(a.minutes), pct(b.minutes));
  row("Orphan gaps", a.gaps, b.gaps);
  row("Orphan minutes", a.idle, b.idle);
  row("Booked revenue", dollars(a.cents), dollars(b.cents));
  out << "\n"
      << (color ? "\033[38;2;31;122;90m" : "") << "Recovered "
      << dollars(b.cents - a.cents) << (color ? "\033[0m" : "")
      << "   |   Gap reduction " << a.gaps - b.gaps << "\n";
  return out.str();
}
int buffer(const Day &d, const Visit *prev, const Job &j) {
  return prev ? d.travel[d.jobs[prev->job].zone][j.zone] : 0;
}
Json schedule(const Day &d, const Calendar &c) {
  auto s = measure(d, c);
  Json visits = Json::array(), unbooked = Json::array();
  int capacity = 0;
  std::set<int> used;
  for (size_t i = 0; i < c.size(); ++i) {
    capacity += d.techs[i].end - d.techs[i].begin;
    const Visit *prev = nullptr;
    for (auto &v : c[i]) {
      auto &j = d.jobs[v.job];
      used.insert(v.job);
      visits.push_back({{"tech", d.techs[i].name},
                        {"job", j.id},
                        {"start", v.start},
                        {"end", v.start + j.duration},
                        {"travel_minutes", buffer(d, prev, j)},
                        {"cents", j.cents}});
      prev = &v;
    }
  }
  for (size_t k = 0; k < d.jobs.size(); ++k)
    if (!used.contains(static_cast<int>(k)))
      unbooked.push_back(d.jobs[k].id);
  return {
      {"visits", visits},     {"unbooked", unbooked},
      {"cents", s.cents},     {"utilization_pct", 100. * s.minutes / capacity},
      {"minutes", s.minutes}, {"orphan_minutes", s.idle},
      {"gaps", s.gaps}};
}
std::string clock_time(int minute) {
  std::ostringstream out;
  out << std::setfill('0') << std::setw(2) << minute / 60 << ":" << std::setw(2)
      << minute % 60;
  return out.str();
}
std::vector<std::string> assignments(const Day &d, const Calendar &c) {
  std::vector<std::string> slots(d.jobs.size());
  for (size_t i = 0; i < c.size(); ++i) {
    for (auto v : c[i]) {
      slots[v.job] = d.techs[i].name + " " + clock_time(v.start) + "-" +
                     clock_time(v.start + d.jobs[v.job].duration);
    }
  }
  return slots;
}
std::string changes(const Day &d, const Result &r) {
  auto first = assignments(d, r.baseline), after = assignments(d, r.plan);
  Money added = 0, removed = 0;
  std::ostringstream rows;
  int count = 0;
  for (size_t i = 0; i < first.size(); ++i) {
    if (first[i] == after[i])
      continue;
    ++count;
    const auto &job = d.jobs[i];
    std::string impact = "$0.00";
    if (first[i].empty()) {
      added += job.cents;
      impact = "+" + dollars(job.cents);
    } else if (after[i].empty()) {
      removed += job.cents;
      impact = "-" + dollars(job.cents);
    }
    rows << "| " << job.id << " | " << job.skill << " | "
         << (first[i].empty() ? "Unbooked" : first[i]) << " | "
         << (after[i].empty() ? "Unbooked" : after[i]) << " | " << impact
         << " |\n";
  }
  if (count == 0)
    return "No visit changes.\n\n";
  std::ostringstream out;
  out << "## Changes to confirm\n\n"
      << count << " changed appointments. Added visits contribute "
      << dollars(added) << " and displaced visits remove " << dollars(removed)
      << ".\n\n"
      << "| Job | Skill | First fit | Repacked | Revenue change |\n"
      << "| :--- | :--- | :--- | :--- | ---: |\n"
      << rows.str() << "\n";
  return out.str();
}
void save(const fs::path &p, const std::string &body) {
  std::ofstream f;
  f.exceptions(std::ios::badbit | std::ios::failbit);
  f.open(p);
  f << body;
  f.close();
}
} // namespace
int slotmosaic::run(int argc, const char *const *argv) {
  try {
    std::string usage =
        "slotmosaic demo [--out DIR] | slotmosaic solve --input FILE --out DIR";
    if (argc == 2 && std::string(argv[1]) == "--help") {
      std::cout << usage << "\n";
      return 0;
    }
    check(argc >= 2, usage);
    bool sample = std::string(argv[1]) == "demo";
    check(sample || std::string(argv[1]) == "solve", usage);
    fs::path input, out;
    for (int i = 2; i < argc; i += 2) {
      check(i + 1 < argc, usage);
      std::string flag = argv[i];
      if (flag == "--input" && !sample && input.empty())
        input = argv[i + 1];
      else if (flag == "--out" && out.empty())
        out = argv[i + 1];
      else
        check(false, usage);
    }
    check(sample || (!input.empty() && !out.empty()), usage);
    if (out.empty())
      out = "slotmosaic-output";
    auto d =
        parse(sample ? Json::parse(demo) : Json::parse(std::ifstream(input)));
    auto r = solve(d);
    auto a = measure(d, r.baseline), b = measure(d, r.plan);
    Json report = {{"powered_by", stamp},
                   {"url", url},
                   {"exact", r.exact},
                   {"baseline", schedule(d, r.baseline)},
                   {"plan", schedule(d, r.plan)},
                   {"recovered_cents", b.cents - a.cents},
                   {"gap_reduction", a.gaps - b.gaps}};
    fs::create_directories(out);
    save(out / "report.json", report.dump(2) + "\n");
    save(out / "schedule_mosaic.svg", chart(d, r));
    save(out / "report.md",
         "# SlotMosaic / Daily dispatch\n\n~~~text\n" + summary(d, r, false) +
             "~~~\n\n![Technician lanes](schedule_mosaic.svg)\n\n" +
             changes(d, r) +
             "Review "
             "changed assignments and unbooked requests in [the visit "
             "ledger](report.json) before confirming. Revenue assumes every "
             "planned visit is completed at the quoted value.\n\n[" +
             stamp + "](" + url + ")\n");
    std::cout << summary(d, r,
                         isatty(STDOUT_FILENO) && !std::getenv("NO_COLOR"))
              << "\nReports in " << out.string() << "\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << "slotmosaic: " << e.what() << "\n";
    return 1;
  }
}
