#include "quenchworks/induction.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "quenchworks/cooling.hpp"
#include "quenchworks/critical.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/jominy.hpp"
#include "quenchworks/text.hpp"

namespace qw::induction {

double resistivity(double celsius) {
    double t = std::clamp(celsius, 0.0, curie);
    return 0.2e-6 + 1.0e-6 * t / curie;
}

double permeability(double celsius) {
    return celsius < curie ? 30 : 1;
}

double reference_depth(double celsius, double frequency) {
    if (!(frequency > 0)) {
        throw InputError("a frequency is more than nothing");
    }
    return 503 * std::sqrt(resistivity(celsius) / (permeability(celsius) * frequency));
}

Band frequencies(double depth) {
    if (!(depth > 0)) {
        throw InputError("a hardened depth is more than nothing");
    }
    // the hot reference depth is 503 sqrt(rho / f), so f = (503^2 rho) / d^2
    double k = 503.0 * 503.0 * resistivity(curie);
    return {k / std::pow(2.0 * depth, 2), k / std::pow(1.2 * depth, 2)};
}

Heating heat(const Composition& k, double power, double frequency, double depth) {
    if (!(power > 0)) {
        throw InputError("an induction coil puts in some power");
    }
    if (!(depth > 0 && depth < 0.02)) {
        throw InputError("an induction hardened depth is more than nothing and under 20 mm");
    }
    Heating h{};
    h.austenitize = critical(k).ac3 + 100;
    double room = std::max({5 * reference_depth(curie, frequency), 4 * depth, 0.004});
    constexpr std::size_t n = 201;
    double dx = room / static_cast<double>(n - 1);
    std::vector<double> t(n, 20);
    std::vector<double> width(n, dx);
    width.front() = width.back() = dx / 2;
    std::vector<double> a(n);
    std::vector<double> b(n);
    std::vector<double> c(n);
    std::vector<double> d(n);
    std::size_t at = std::min(static_cast<std::size_t>(std::lround(depth / dx)), n - 1);
    double now = 0;
    double dt = 1e-3;
    while (t[at] < h.austenitize) {
        if (now > 60) {
            throw ProcessError("at " + text::fixed(power / 1e7, 2) +
                               " kW/cm2 the steel takes more than a minute to harden that deep");
        }
        // the heat each node takes in, by the reference depth at its own temperature
        double ref = reference_depth(t[0], frequency);
        for (std::size_t i = 0; i < n; ++i) {
            double x0 = i == 0 ? 0 : (static_cast<double>(i) - 0.5) * dx;
            double x1 = i + 1 == n ? room : (static_cast<double>(i) + 0.5) * dx;
            double put = power * (std::exp(-2 * x0 / ref) - std::exp(-2 * x1 / ref));
            double cap = cooling::heat_capacity(t[i]) * width[i] / dt;
            a[i] = c[i] = 0;
            b[i] = cap;
            d[i] = cap * t[i] + put;
            if (i > 0) {
                double g = cooling::conductivity((t[i] + t[i - 1]) / 2) / dx;
                a[i] = -g;
                b[i] += g;
            }
            if (i + 1 < n) {
                double g = cooling::conductivity((t[i] + t[i + 1]) / 2) / dx;
                c[i] = -g;
                b[i] += g;
            }
        }
        for (std::size_t i = 1; i < n; ++i) {
            double m = a[i] / b[i - 1];
            b[i] -= m * c[i - 1];
            d[i] -= m * d[i - 1];
        }
        d[n - 1] /= b[n - 1];
        for (std::size_t i = n - 1; i-- > 0;) {
            d[i] = (d[i] - c[i] * d[i + 1]) / b[i];
        }
        double biggest = 0;
        for (std::size_t i = 0; i < n; ++i) {
            biggest = std::max(biggest, std::abs(d[i] - t[i]));
        }
        t = d;
        now += dt;
        dt = std::clamp(dt * 5 / std::max(biggest, 1e-6), dt / 2, std::min(dt * 1.5, 0.05));
    }
    h.seconds = now;
    h.surface = t[0];
    h.hardened = depth;
    for (std::size_t i = at; i < n; ++i) {
        if (t[i] < h.austenitize) {
            double f = (t[i - 1] - h.austenitize) / (t[i - 1] - t[i]);
            h.hardened = (static_cast<double>(i) - 1 + f) * dx;
            break;
        }
    }
    return h;
}

std::vector<Layer> hardness_profile(const Composition& k, const Heating& h, double core_hv,
                                    int points) {
    if (points < 2) {
        throw InputError("a profile wants two points at least");
    }
    double top = hardness::to_vickers(
        {std::clamp(jominy::martensite_hrc(k.carbon()), 20.0, 68.0), hardness::Scale::hrc});
    double hard = h.hardened;
    double transition = hard / 5;
    double deepest = 1.6 * hard;
    std::vector<Layer> out;
    for (int i = 0; i < points; ++i) {
        double d = deepest * i / (points - 1);
        double hv = top;
        if (d > hard + transition) {
            hv = core_hv;
        } else if (d > hard) {
            double f = (d - hard) / transition;
            hv = top + f * (core_hv - top);
        }
        out.push_back({d, std::max(hv, core_hv)});
    }
    return out;
}

}  // namespace qw::induction
