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

// the slope of Just's regression in E, without the terms that do not change along the bar
double slope(const Composition& k, double mm) {
    return -0.027 * mm * std::sqrt(k.carbon()) - 10 / std::sqrt(mm) + 2.11;
}

// the first distance past 6 mm where the regression stops falling, millimetres; far along when
// it never does within the bar
double turning(const Composition& k) {
    constexpr double far = 1000;
    double lo = 6;
    if (slope(k, lo) >= 0) {
        return lo;
    }
    // find a stretch where the slope has turned, then close in on where
    double hi = lo;
    while (hi < far && slope(k, hi) < 0) {
        lo = hi;
        hi += 1;
    }
    if (slope(k, hi) < 0) {
        return far;
    }
    for (int i = 0; i < 60; ++i) {
        double mid = (lo + hi) / 2;
        (slope(k, mid) < 0 ? lo : hi) = mid;
    }
    return (lo + hi) / 2;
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
        // the regression may turn up part way along a lean bar before it falls again; the
        // hardness never rises, so past the regression's first low point the curve holds that
        // low until the regression comes back under it
        double low = std::min(mm, turning(k));
        return std::min({top, just(k, grain, low), just(k, grain, mm)});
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

Comparison compare(const Composition& k, double grain, const std::vector<Point>& measured) {
    if (measured.size() < 3) {
        throw InputError("a measured curve needs three readings at least");
    }
    Comparison c{};
    c.measured = measured;
    double sum = 0;
    double squares = 0;
    for (const Point& p : measured) {
        double predicted = hardness_at(k, grain, p.distance);
        c.predicted.push_back(predicted);
        sum += p.hrc - predicted;
        squares += (p.hrc - predicted) * (p.hrc - predicted);
    }
    auto n = static_cast<double>(measured.size());
    c.bias = sum / n;
    c.rms = std::sqrt(squares / n);
    return c;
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
