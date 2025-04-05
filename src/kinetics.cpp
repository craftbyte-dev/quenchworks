#include "quenchworks/kinetics.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include "quenchworks/critical.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/units.hpp"

namespace qw::kinetics {
namespace {

using E = Element;

constexpr double calories_r = 1.98720425864083;
constexpr double activation = 27500;

// S(X) tabulated once on a fine grid in X, by Simpson's rule on each interval after the
// substitution x = u^(1/0.6) that takes away the x^-0.4 at the start
constexpr std::size_t table_size = 2001;

struct Table {
    std::array<double, table_size> x{};
    std::array<double, table_size> s{};
};

double integrand(double x) {
    return 1.0 / (std::pow(x, 0.4 * (1 - x)) * std::pow(1 - x, 0.4 * x));
}

const Table& table() {
    static const Table t = [] {
        Table out;
        double top = 0.9999;
        for (std::size_t i = 0; i < table_size; ++i) {
            double u = static_cast<double>(i) / static_cast<double>(table_size - 1);
            out.x[i] = top * std::pow(u, 1 / 0.6);
        }
        out.s[0] = 0;
        for (std::size_t i = 1; i < table_size; ++i) {
            double a = out.x[i - 1];
            double b = out.x[i];
            double m = (a + b) / 2;
            // near nothing the integrand is close to x^-0.4, which integrates in closed form
            double piece = a == 0 ? std::pow(b, 0.6) / 0.6
                                  : (b - a) / 6 * (integrand(a) + 4 * integrand(m) + integrand(b));
            out.s[i] = out.s[i - 1] + piece;
        }
        return out;
    }();
    return t;
}

double factor(Phase p, const Composition& k) {
    double c = k[E::C];
    double mn = k[E::Mn];
    double si = k[E::Si];
    double ni = k[E::Ni];
    double cr = k[E::Cr];
    double mo = k[E::Mo];
    switch (p) {
        case Phase::ferrite:
            return std::exp(1.00 + 6.31 * c + 1.78 * mn + 0.31 * si + 1.12 * ni + 2.70 * cr +
                            4.06 * mo);
        case Phase::pearlite:
            return std::exp(-4.25 + 4.12 * c + 4.36 * mn + 0.44 * si + 1.71 * ni + 3.33 * cr +
                            5.19 * std::sqrt(mo));
        case Phase::bainite:
            return std::exp(-10.23 + 10.18 * c + 0.85 * mn + 0.55 * ni + 0.90 * cr + 0.36 * mo);
    }
    return 1;
}

// the time a reaction's progress takes held at a temperature, F / rate; infinite above its start
double tau(Phase p, const Composition& k, double grain, double celsius, const Limits& l) {
    double start = p == Phase::ferrite ? l.ae3 : p == Phase::pearlite ? l.ae1 : l.bs;
    double under = start - celsius;
    if (under <= 0) {
        return std::numeric_limits<double>::infinity();
    }
    double a = p == Phase::ferrite ? 0.41 : p == Phase::pearlite ? 0.32 : 0.29;
    double n = p == Phase::bainite ? 2 : 3;
    double t = units::kelvin(celsius);
    double rate =
        std::pow(2.0, a * grain) * std::pow(under, n) * std::exp(-activation / (calories_r * t));
    return factor(p, k) / rate;
}

}  // namespace

std::string_view label(Phase p) {
    constexpr std::array<std::string_view, 3> names{"ferrite", "pearlite", "bainite"};
    return names[static_cast<std::size_t>(p)];
}

Limits limits(const Composition& k) {
    Limits l{};
    l.ae3 = 912 - 203 * std::sqrt(k[E::C]) - 15.2 * k[E::Ni] + 44.7 * k[E::Si] + 104 * k[E::V] +
            31.5 * k[E::Mo] + 13.1 * k[E::W] - 30 * k[E::Mn] - 11 * k[E::Cr] - 20 * k[E::Cu] +
            700 * k[E::P] + 400 * k[E::Al] + 400 * k[E::Ti];
    l.ae1 = 723 - 10.7 * k[E::Mn] - 16.9 * k[E::Ni] + 29.1 * k[E::Si] + 16.9 * k[E::Cr] +
            6.38 * k[E::W];
    l.ae3 = std::max(l.ae3, l.ae1);
    l.bs = 637 - 58 * k[E::C] - 35 * k[E::Mn] - 15 * k[E::Ni] - 34 * k[E::Cr] - 41 * k[E::Mo];
    l.ms = 539 - 423 * k[E::C] - 30.4 * k[E::Mn] - 17.7 * k[E::Ni] - 12.1 * k[E::Cr] -
           7.5 * k[E::Mo] + 10 * k[E::Co] - 7.5 * k[E::Si];
    return l;
}

double progress(double fraction) {
    if (!(fraction >= 0 && fraction < 1)) {
        throw InputError("a fraction of a reaction is from 0 up to but not 1");
    }
    const Table& t = table();
    if (fraction >= t.x.back()) {
        return t.s.back();
    }
    for (std::size_t i = 1; i < table_size; ++i) {
        if (fraction <= t.x[i]) {
            double f = (fraction - t.x[i - 1]) / (t.x[i] - t.x[i - 1]);
            return t.s[i - 1] + f * (t.s[i] - t.s[i - 1]);
        }
    }
    return t.s.back();
}

double fraction_at(double s) {
    const Table& t = table();
    if (s <= 0) {
        return 0;
    }
    if (s >= t.s.back()) {
        return 1;
    }
    std::size_t lo = 0;
    std::size_t hi = table_size - 1;
    while (hi - lo > 1) {
        std::size_t mid = (lo + hi) / 2;
        (t.s[mid] < s ? lo : hi) = mid;
    }
    double f = (s - t.s[lo]) / (t.s[hi] - t.s[lo]);
    return t.x[lo] + f * (t.x[hi] - t.x[lo]);
}

double time_to(Phase p, const Composition& k, double grain, double celsius, double fraction) {
    return tau(p, k, grain, celsius, limits(k)) * progress(fraction);
}

std::vector<Row> diagram(const Composition& k, double grain, double step) {
    if (!(step >= 1)) {
        throw InputError("a diagram's rows are at least a degree apart");
    }
    Limits l = limits(k);
    std::vector<Row> out;
    double top = std::floor((l.ae3 - 1) / step) * step;
    for (double c = top; c > l.ms; c -= step) {
        Row r{};
        r.celsius = c;
        for (int i = 0; i < 3; ++i) {
            auto p = static_cast<Phase>(i);
            r.start[i] = time_to(p, k, grain, c, 0.01);
            r.finish[i] = time_to(p, k, grain, c, 0.99);
        }
        out.push_back(r);
    }
    return out;
}

Phases transform(const Composition& k, double grain, const std::vector<double>& seconds,
                 const std::vector<double>& celsius) {
    if (seconds.size() != celsius.size() || seconds.size() < 2) {
        throw InputError("a cooling path has a temperature at each of two moments or more");
    }
    Limits l = limits(k);
    double eutectoid = critical(k).eutectoid;
    double ferrite_most = k.carbon() < eutectoid
                              ? std::clamp((eutectoid - k.carbon()) / (eutectoid - 0.02), 0.0, 1.0)
                              : 0.0;
    Phases out;
    double sum[3] = {0, 0, 0};
    bool pearlite_on = false;
    bool bainite_on = false;
    double left_for_pearlite = 1;
    double left_for_bainite = 1;
    double lowest = celsius.front();
    for (std::size_t i = 1; i < seconds.size(); ++i) {
        double dt = seconds[i] - seconds[i - 1];
        double t = (celsius[i] + celsius[i - 1]) / 2;
        lowest = std::min(lowest, celsius[i]);
        if (dt <= 0 || t <= l.ms) {
            continue;
        }
        if (!pearlite_on && !bainite_on && ferrite_most > 0) {
            sum[0] += dt / tau(Phase::ferrite, k, grain, t, l);
            out.ferrite = ferrite_most * fraction_at(sum[0]);
        }
        if (!bainite_on) {
            sum[1] += dt / tau(Phase::pearlite, k, grain, t, l);
            double x = fraction_at(sum[1]);
            if (!pearlite_on && x >= started) {
                pearlite_on = true;
                left_for_pearlite = 1 - out.ferrite;
            }
            if (pearlite_on) {
                out.pearlite = left_for_pearlite * x;
            }
        }
        sum[2] += dt / tau(Phase::bainite, k, grain, t, l);
        double xb = fraction_at(sum[2]);
        if (!bainite_on && xb >= started) {
            bainite_on = true;
            left_for_bainite = 1 - out.ferrite - out.pearlite;
        }
        if (bainite_on) {
            out.bainite = left_for_bainite * xb;
        }
    }
    double rest = std::max(1 - out.ferrite - out.pearlite - out.bainite, 0.0);
    double turned = lowest < l.ms ? 1 - std::exp(-0.011 * (l.ms - lowest)) : 0;
    out.martensite = rest * turned;
    out.austenite = rest - out.martensite;
    return out;
}

Phases at_rate(const Composition& k, double grain, double rate, double from, double to) {
    if (!(rate > 0)) {
        throw InputError("a cooling rate is more than nothing");
    }
    if (!(from > to)) {
        throw InputError("a cooling path runs down from where it starts");
    }
    // a point every degree is fine enough for the reactions to be followed
    std::vector<double> seconds;
    std::vector<double> celsius;
    for (double c = from; c >= to - 1e-9; c -= 1) {
        celsius.push_back(c);
        seconds.push_back((from - c) / rate);
    }
    return transform(k, grain, seconds, celsius);
}

PhaseHardness phase_hardness(const Composition& k, double rate) {
    if (!(rate > 0)) {
        throw InputError("a cooling rate is more than nothing");
    }
    double c = k[E::C];
    double si = k[E::Si];
    double mn = k[E::Mn];
    double ni = k[E::Ni];
    double cr = k[E::Cr];
    double mo = k[E::Mo];
    double v = k[E::V];
    double lv = std::log10(rate * 3600);
    PhaseHardness h{};
    h.martensite = 127 + 949 * c + 27 * si + 11 * mn + 8 * ni + 16 * cr + 21 * lv;
    h.bainite = -323 + 185 * c + 330 * si + 153 * mn + 65 * ni + 144 * cr + 191 * mo +
                (89 + 53 * c - 55 * si - 22 * mn - 10 * ni - 20 * cr - 33 * mo) * lv;
    h.ferrite_pearlite = 42 + 223 * c + 53 * si + 30 * mn + 12.6 * ni + 7 * cr + 19 * mo +
                         (10 - 19 * si + 4 * ni + 8 * cr + 130 * v) * lv;
    return h;
}

double hardness(const Composition& k, const Phases& p, double rate) {
    PhaseHardness h = phase_hardness(k, rate);
    return p.martensite * h.martensite + p.bainite * h.bainite +
           (p.ferrite + p.pearlite) * h.ferrite_pearlite + p.austenite * 250;
}

}  // namespace qw::kinetics
