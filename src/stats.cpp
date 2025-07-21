#include "quenchworks/stats.hpp"

#include <algorithm>
#include <cmath>

#include "quenchworks/error.hpp"

namespace qw::stats {

Summary summarize(const std::vector<double>& readings) {
    if (readings.size() < 2) {
        throw InputError("a sample needs two readings at least");
    }
    Summary s{};
    s.count = readings.size();
    double sum = 0;
    for (double r : readings) {
        sum += r;
    }
    s.mean = sum / static_cast<double>(s.count);
    double squares = 0;
    for (double r : readings) {
        squares += (r - s.mean) * (r - s.mean);
    }
    s.deviation = std::sqrt(squares / static_cast<double>(s.count - 1));
    auto [lo, hi] = std::minmax_element(readings.begin(), readings.end());
    s.least = *lo;
    s.most = *hi;
    return s;
}

std::optional<Capability> capability(const Summary& s, std::optional<double> low,
                                     std::optional<double> high) {
    if (!(s.deviation > 0) || (!low && !high)) {
        return std::nullopt;
    }
    Capability c{};
    double below = low ? (s.mean - *low) / (3 * s.deviation) : INFINITY;
    double above = high ? (*high - s.mean) / (3 * s.deviation) : INFINITY;
    c.cpk = std::min(below, above);
    if (low && high) {
        c.cp = (*high - *low) / (6 * s.deviation);
    }
    return c;
}

}  // namespace qw::stats
