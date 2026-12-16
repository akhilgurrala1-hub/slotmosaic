#include "slotmosaic/cli.hpp"
#include <algorithm>
#include <sstream>
using namespace slotmosaic;
std::string slotmosaic::chart(const Day &d, const Result &r) {
  int lo = 24, hi = 0;
  for (auto &t : d.techs) {
    lo = std::min(lo, t.begin / 60);
    hi = std::max(hi, (t.end + 59) / 60);
  }
  int block = 75 + 48 * static_cast<int>(d.techs.size()),
      height = 120 + 2 * block;
  auto x = [&](int minute) {
    return 172 + 820. * (minute - lo * 60) / ((hi - lo) * 60);
  };
  std::ostringstream o;
  o << R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="1040" height=")svg"
    << height << "\" viewBox=\"0 0 1040 " << height
    << R"svg(" role="img" aria-labelledby="title">
<title id="title">Daily routes before and after repacking</title>
<defs><pattern id="drive" width="6" height="6" patternUnits="userSpaceOnUse"><path d="M0 6L6 0" stroke="#08100d"/></pattern></defs>
<rect width="100%" height="100%" fill="#f5f1e8"/>
<g fill="#08100d" font-family="monospace" font-size="14" style="font-variant-numeric:tabular-nums">
<text x="28" y="43" font-family="Helvetica, sans-serif" font-size="29" font-weight="bold" letter-spacing="-0.03em">SlotMosaic / Daily dispatch</text>
<text text-anchor="end" x="992" y="41">ARG CORE SOLUTIONS</text>
)svg";
  auto rect = [&](int a, int b, int y, int h, const std::string &color) {
    o << "<rect x=\"" << x(a) << "\" y=\"" << y << "\" width=\"" << x(b) - x(a)
      << "\" height=\"" << h << "\" fill=\"" << color << "\"/>\n";
  };
  for (int phase = 0; phase < 2; ++phase) {
    auto &c = phase ? r.plan : r.baseline;
    int top = 92 + phase * block;
    o << "<text x=\"28\" y=\"" << top << "\" font-weight=\"bold\">"
      << (phase ? "02  REPACKED" : "01  FIRST FIT") << "</text>\n";
    for (int h = lo; h <= hi; ++h) {
      double at = x(h * 60);
      o << "<path stroke=\"#8a8579\" stroke-opacity=\".48\" d=\"M" << at << " "
        << top + 12 << "v" << 48 * c.size() << "\"/>";
      if (hi - lo <= 16 || (h - lo) % 2 == 0)
        o << "<text x=\"" << at << "\" y=\"" << top
          << "\" text-anchor=\"middle\">" << (h < 10 ? "0" : "") << h
          << ":00</text>\n";
    }
    for (size_t i = 0; i < c.size(); ++i) {
      auto &t = d.techs[i];
      int y = top + 21 + 48 * static_cast<int>(i);
      o << "<text x=\"28\" y=\"" << y + 20 << "\">" << t.name << "</text>";
      rect(t.begin, t.end, y + 15, 1, "#8a8579");
      const Job *prev = nullptr;
      for (auto &v : c[i]) {
        auto &j = d.jobs[v.job];
        int travel = prev ? d.travel[prev->zone][j.zone] : 0;
        rect(v.start - travel, v.start, y, 30, "url(#drive)");
        int end = v.start + j.duration;
        o << "<g><title>" << j.id << " / " << v.start << " to " << end
          << " min</title>";
        rect(v.start, end, y, 30, phase ? "#1f7a5a" : "#08100d");
        o << "<path stroke=\"#f5f1e8\" d=\"M" << x(v.start) << " " << y
          << "v30\"/>";
        if (x(end) - x(v.start) > 10 * j.id.size() + 8)
          o << "<text x=\"" << (x(v.start) + x(end)) / 2 << "\" y=\"" << y + 20
            << "\" text-anchor=\"middle\" fill=\"#f5f1e8\">" << j.id
            << "</text>";
        o << "</g>\n";
        prev = &j;
      }
    }
  }
  o << "<rect x=\"28\" y=\"" << height - 35
    << "\" width=\"26\" height=\"16\" fill=\"url(#drive)\"/><text x=\"64\" y=\""
    << height - 22 << "\">Travel buffer</text><text x=\"280\" y=\""
    << height - 22
    << "\">Solid blocks = service visits</text><text x=\"992\" "
       "text-anchor=\"end\" y=\""
    << height - 22
    << "\">Local time / thin line = available shift</text></g></svg>";
  return o.str();
}
