#include "quenchworks/jominy.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

#include "quenchworks/error.hpp"

namespace qw::jominy {
namespace {

using E = Element;

double polynomial(double c, const double (&a)[6]) {
    double sum = 0;
    double power = 1;
    for (double coefficient : a) {
        sum += coefficient * power;
        power *= c;
    }
    return sum;
}

// Just's regression as written, without the limits put on it
double just(const Composition& k, double grain, double mm) {
    double rc = std::sqrt(k.carbon());
    return 88 * rc - 0.0135 * mm * mm * rc + 19 * k[E::Cr] + 6.3 * k[E::Ni] + 16 * k[E::Mn] +
           35 * k[E::Mo] + 5 * k[E::Si] - 0.82 * grain - 20 * std::sqrt(mm) + 2.11 * mm - 2;
}

}  // namespace

double martensite_hrc(double carbon) {
    constexpr double a[6] = {35.395, 6.990, 312.330, -821.744, 1015.479, -538.346};
    return polynomial(std::clamp(carbon, 0.0, 0.65), a);
}

double half_martensite_hrc(double carbon) {
    constexpr double a[6] = {22.974, 6.214, 356.364, -1091.488, 1464.880, -750.441};
    return polynomial(std::clamp(carbon, 0.0, 0.65), a);
}

double hardness_at(const Composition& k, double grain, double distance) {
    if (!(distance >= 0)) {
        throw InputError("a distance along the bar cannot be less than nothing");
    }
    double top = martensite_hrc(k.carbon());
    double mm = std::max(distance, first) * 1000;
    if (mm >= 6) {
        // the regression may turn up again far along a lean bar; the hardness never does, so
        // the curve keeps the least it has reached
        double least = std::min(top, just(k, grain, 6));
        for (double e = 6; e < mm; e = std::min(e + 1, mm)) {
            least = std::min(least, just(k, grain, e));
        }
        return std::min(least, just(k, grain, mm));
    }
    double at6 = std::min(top, just(k, grain, 6));
    double f = (mm - 1.5) / (6 - 1.5);
    return std::min(top, top + f * (at6 - top));
}

std::vector<Point> curve(const Composition& k, double grain, double to, double step) {
    if (!(step > 0) || !(to > first)) {
        throw InputError("a Jominy curve runs some way along the bar in steps of some length");
    }
    std::vector<Point> out;
    out.push_back({first, hardness_at(k, grain, first)});
    for (double d = step; d <= to + 1e-12; d += step) {
        if (d > first + 1e-12) {
            out.push_back({d, hardness_at(k, grain, d)});
        }
    }
    return out;
}

std::optional<double> distance_to(const Composition& k, double grain, double hrc, double longest) {
    if (hardness_at(k, grain, first) < hrc) {
        return std::nullopt;
    }
    if (hardness_at(k, grain, longest) >= hrc) {
        return std::nullopt;
    }
    double lo = first;
    double hi = longest;
    for (int i = 0; i < 60; ++i) {
        double mid = (lo + hi) / 2;
        (hardness_at(k, grain, mid) >= hrc ? lo : hi) = mid;
    }
    return (lo + hi) / 2;
}

}  // namespace qw::jominy
