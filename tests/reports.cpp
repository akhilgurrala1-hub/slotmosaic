#include "demo.hpp"
#include "slotmosaic/cli.hpp"
#include <fstream>
#include <json.hpp>
#include <set>
#include <sstream>
using Json = nlohmann::json;
namespace {
void require(bool value, const std::string &message) {
  if (!value)
    throw std::runtime_error(message);
}
std::string read(const std::string &path) {
  std::ifstream f(path);
  require(f.good(), path);
  std::ostringstream buffer;
  buffer << f.rdbuf();
  return buffer.str();
}
int invoke(std::initializer_list<const char *> args) {
  return slotmosaic::run(static_cast<int>(args.size()), args.begin());
}
int analyze(const Json &data) {
  std::ofstream("requests.json") << data.dump();
  return invoke(
      {"slotmosaic", "solve", "--input", "requests.json", "--out", "review"});
}
void check_ledger(const Json &side, const Json &input) {
  std::set<std::string> remaining;
  for (auto &j : input.at("jobs"))
    remaining.insert(j.at("id").get<std::string>());
  slotmosaic::Money cents = 0;
  int minutes = 0;
  for (auto &visit : side.at("visits")) {
    require(remaining.erase(visit.at("job").get<std::string>()) == 1,
            "unknown or duplicate job");
    cents += visit.at("cents").get<slotmosaic::Money>();
    minutes += visit.at("end").get<int>() - visit.at("start").get<int>();
  }
  for (auto &id : side.at("unbooked"))
    require(remaining.erase(id.get<std::string>()) == 1, "invalid rejection");
  require(remaining.empty(), "missing demand");
  require(cents == side.at("cents") && minutes == side.at("minutes"),
          "ledger totals");
}
void invalid_inputs(const Json &input) {
  for (auto key : {"jobs", "travel", "techs"}) {
    auto bad = input;
    bad.erase(key);
    require(analyze(bad) != 0, "missing collection");
  }
  for (auto invalid : Json::array({0, -20, 3.14, 1000000001, "100"})) {
    auto bad = input;
    bad["jobs"][0]["cents"] = invalid;
    require(analyze(bad) != 0,
            "price must be positive integer cents within bounds");
  }
  auto bad = input;
  bad["travel"][0].erase(0);
  require(analyze(bad) != 0, "ragged matrix");
  bad = input;
  bad["jobs"][1]["zone"] = 3;
  require(analyze(bad) != 0, "zone outside matrix");
  bad = input;
  bad["jobs"][1]["id"] = "H1";
  require(analyze(bad) != 0, "duplicate job");
  bad = input;
  bad["techs"][0]["name"] = "<script>";
  require(analyze(bad) != 0, "unsafe SVG label");
  bad = input;
  bad["techs"][0]["begin"] = 1000;
  require(analyze(bad) != 0, "negative shift");
}
} // namespace
int main() {
  auto input = Json::parse(demo);
  require(invoke({"slotmosaic", "demo", "--out", "sample"}) == 0, "demo");
  require(analyze(input) == 0, "solve");
  auto report = Json::parse(read("review/report.json"));
  require(report == Json::parse(read("sample/report.json")),
          "demo and solve disagree");
  require(report.at("exact") == true && report.at("recovered_cents") == 100550,
          "demo revenue");
  require(report.at("gap_reduction") == 3 && report.at("plan").at("gaps") == 0,
          "orphan gaps");
  for (auto side : {"baseline", "plan"})
    check_ledger(report.at(side), input);
  require(read("review/report.md").find("Reed 11:15-12:45") !=
              std::string::npos,
          "dispatch instructions");
  require(read("review/schedule_mosaic.svg") ==
              read("sample/schedule_mosaic.svg"),
          "unstable chart");
  invalid_inputs(input);
  input["jobs"] = Json::array();
  require(analyze(input) == 0, "empty demand");
  require(read("review/report.md").find("No visit changes") !=
              std::string::npos,
          "empty plan");
}
