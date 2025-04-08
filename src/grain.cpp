#include "quenchworks/grain.hpp"

#include <algorithm>
#include <cmath>

#include "quenchworks/critical.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/units.hpp"

namespace qw::grain {
namespace {

using E = Element;

constexpr double activation = 280000;
// square metres a second, before the Arrhenius term: 3.1e11 square micrometres
constexpr double rate_constant = 0.31;

}  // namespace

double diameter(double g) {
    if (!(g >= -2 && g <= 15)) {
        throw InputError("an ASTM grain size runs from -2 to 15");
    }
    return std::pow(10.0, -(g + 3.298) / 6.6457) * 1e-3;
}

double astm(double d) {
    if (!(d > 0)) {
        throw InputError("a grain is some size");
    }
    return -6.6457 * std::log10(d * 1e3) - 3.298;
}

bool fine_grained(const Composition& k) {
    return k[E::Al] >= 0.015 || k[E::Nb] >= 0.02 || k[E::Ti] >= 0.01 || k[E::V] >= 0.08;
}

double coarsening(const Composition& k) {
    return 1000 + std::min(2000 * k[E::Nb], 100.0) + std::min(3000 * k[E::Ti], 150.0);
}

double grow(const Composition& k, double start, const std::vector<Hold>& holds) {
    if (!(start > 0)) {
        throw InputError("a grain starts at some size");
    }
    double ac1 = critical(k).ac1;
    bool fine = fine_grained(k);
    double hot_limit = coarsening(k);
    double d = start;
    for (const Hold& h : holds) {
        if (!(h.seconds >= 0)) {
            throw InputError("a hold lasts no less than nothing");
        }
        if (h.celsius < ac1) {
            continue;
        }
        double k_t = rate_constant * h.seconds *
                     std::exp(-activation / (units::gas_constant * units::kelvin(h.celsius)));
        double grown = std::sqrt(d * d + k_t);
        if (fine && h.celsius < hot_limit) {
            grown = std::min(grown, std::max(d, pinned_limit));
        }
        d = grown;
    }
    return d;
}

}  // namespace qw::grain
