#include "quenchworks/traverse.hpp"

#include <algorithm>
#include <cmath>

#include "quenchworks/error.hpp"

namespace qw::traverse {

std::vector<Reading> readings(const csv::Table& t, double metres_per_unit) {
    std::size_t depth = t.column("depth");
    std::size_t hv = t.column("hv");
    std::vector<Reading> out;
    for (std::size_t row = 0; row < t.size(); ++row) {
        double d = t.number(row, depth) * metres_per_unit;
        double h = t.number(row, hv);
        if (d < 0 || h <= 0) {
            throw InputError("a reading is at no less than the surface and some hardness",
                             t.line(row));
        }
        out.push_back({d, h});
    }
    return out;
}

Result evaluate(const std::vector<Reading>& readings, double threshold) {
    if (readings.size() < 4) {
        throw InputError("a traverse needs four readings at least");
    }
    for (std::size_t i = 1; i < readings.size(); ++i) {
        if (!(readings[i].depth > readings[i - 1].depth)) {
            throw InputError("a traverse's readings go deeper one after another");
        }
    }
    Result r;
    r.readings = readings;
    std::size_t n = readings.size();
    r.surface = readings.front().hv;
    r.core = (readings[n - 1].hv + readings[n - 2].hv + readings[n - 3].hv) / 3;
    auto falls_to = [&](double level) {
        if (readings.front().hv < level) {
            return 0.0;
        }
        for (std::size_t i = 1; i < n; ++i) {
            if (readings[i].hv < level) {
                const Reading& a = readings[i - 1];
                const Reading& b = readings[i];
                return a.depth + (a.hv - level) / (a.hv - b.hv) * (b.depth - a.depth);
            }
        }
        return readings.back().depth;
    };
    r.effective = falls_to(threshold);
    r.total = falls_to(r.core + 20);
    for (std::size_t i = 1; i + 1 < n; ++i) {
        double around = (readings[i - 1].hv + readings[i + 1].hv) / 2;
        if (std::abs(readings[i].hv - around) > 60) {
            r.doubtful.push_back(readings[i]);
        }
    }
    return r;
}

}  // namespace qw::traverse
