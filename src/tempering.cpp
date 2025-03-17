#include "quenchworks/tempering.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

#include "quenchworks/critical.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/jominy.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw::tempering {
namespace {

using E = Element;

// the parameters the curves are anchored at
constexpr double p_start = 8000;
constexpr double p_mid = 13000;
constexpr double p_late = 17500;
constexpr double p_end = 20000;

struct Increment {
    Element element;
    double at_mid;   // HV a percent adds at a parameter of 13000
    double at_late;  // and at 17500 and after
};

constexpr std::array<Increment, 6> increments{{
    {E::Mn, 30, 30},
    {E::Si, 60, 25},
    {E::Ni, 5, 5},
    {E::Cr, 40, 50},
    {E::Mo, 60, 150},
    {E::V, 40, 250},
}};

double lerp(double x, double x0, double y0, double x1, double y1) {
    return y0 + (x - x0) / (x1 - x0) * (y1 - y0);
}

double martensite_hv(double carbon) {
    double hrc = std::max(jominy::martensite_hrc(carbon), 20.0);
    return hardness::to_vickers({std::min(hrc, 68.0), hardness::Scale::hrc});
}

double base(double carbon, double p) {
    double start = martensite_hv(carbon);
    double mid = 0.62 * start;
    double late = 160 + 160 * carbon;
    double end = 140 + 120 * carbon;
    if (p <= p_start) {
        return start;
    }
    if (p <= p_mid) {
        return lerp(p, p_start, start, p_mid, mid);
    }
    if (p <= p_late) {
        return lerp(p, p_mid, mid, p_late, late);
    }
    return std::max(lerp(std::min(p, p_end), p_late, late, p_end, end), end);
}

}  // namespace

double parameter(double celsius, double seconds, double c) {
    if (!(seconds > 0)) {
        throw InputError("a temper lasts some time");
    }
    if (celsius < 0) {
        throw InputError("a temper is above freezing");
    }
    return units::kelvin(celsius) * (c + std::log10(seconds / 3600));
}

double grange_baughman(double carbon) {
    return 21.3 - 5.8 * carbon;
}

double time_for(double p, double celsius, double c) {
    return 3600 * std::pow(10.0, p / units::kelvin(celsius) - c);
}

double temperature_for(double p, double seconds, double c) {
    return p / (c + std::log10(seconds / 3600)) - 273.15;
}

double combined(const std::vector<Step>& steps, double c) {
    if (steps.empty()) {
        throw InputError("there is no temper to combine");
    }
    double seconds = steps.front().seconds;
    double p = parameter(steps.front().celsius, seconds, c);
    for (std::size_t i = 1; i < steps.size(); ++i) {
        // what has been done so far is worth this long at the new temperature, if it was as hot
        double earlier = time_for(p, steps[i].celsius, c);
        p = parameter(steps[i].celsius, earlier + steps[i].seconds, c);
    }
    return p;
}

double annealed(const Composition& k) {
    return 140 + 120 * k.carbon() + 15 * k[E::Mn] + 20 * k[E::Si] + 10 * k[E::Cr];
}

double martensite_tempered(const Composition& k, double p) {
    double hv = base(k.carbon(), p);
    for (const Increment& inc : increments) {
        double amount = k[inc.element];
        if (amount <= 0 || p <= p_start) {
            continue;
        }
        double per;
        if (p <= p_mid) {
            per = lerp(p, p_start, 0, p_mid, inc.at_mid);
        } else if (p <= p_late) {
            per = lerp(p, p_mid, inc.at_mid, p_late, inc.at_late);
        } else {
            per = inc.at_late;
        }
        hv += per * amount;
    }
    return std::min(hv, martensite_hv(k.carbon()));
}

double tempered(const Composition& k, double as_quenched, double p) {
    double full = martensite_hv(k.carbon());
    double floor = annealed(k);
    if (as_quenched <= floor) {
        return as_quenched;
    }
    double drop = std::max(full - martensite_tempered(k, p), 0.0);
    double share = std::min((as_quenched - floor) / std::max(full - floor, 1.0), 1.0);
    return std::max(as_quenched - drop * share, floor);
}

std::optional<double> parameter_for(const Composition& k, double as_quenched, double hv) {
    double lo = p_start;
    double hi = p_end;
    if (tempered(k, as_quenched, lo) < hv || tempered(k, as_quenched, hi) > hv) {
        return std::nullopt;
    }
    for (int i = 0; i < 60; ++i) {
        double mid = (lo + hi) / 2;
        (tempered(k, as_quenched, mid) > hv ? lo : hi) = mid;
    }
    return (lo + hi) / 2;
}

double j_factor(const Composition& k) {
    return (k[E::Mn] + k[E::Si]) * k[E::P] * 1e4;
}

std::vector<std::string> cautions(const Composition& k, const std::vector<Step>& steps) {
    std::vector<std::string> out;
    Critical c = critical(k);
    double j = j_factor(k);
    for (std::size_t i = 0; i < steps.size(); ++i) {
        double at = steps[i].celsius;
        std::string which = steps.size() > 1 ? "temper " + std::to_string(i + 1) : "the temper";
        std::string where = units::show(at, units::Kind::temperature);
        if (at >= c.ac1) {
            out.push_back(which + " at " + where + " is over Ac1, " +
                          units::show(c.ac1, units::Kind::temperature) +
                          ", and turns the steel back to austenite");
            continue;
        }
        if (at >= c.ac1 - 30) {
            out.push_back(which + " at " + where + " is within 30 degrees of Ac1; a furnace " +
                          "that overshoots will make fresh martensite on cooling");
        }
        if (at < 150) {
            out.push_back(which + " at " + where +
                          " is too cool to temper martensite; it only relieves stress");
        }
        if (at >= brittle_low && at <= brittle_high && k.carbon() >= 0.25) {
            out.push_back(which + " at " + where +
                          " lies where tempered martensite turns brittle, 250 to 400 C");
        }
        if (at >= temper_brittle_low && at <= temper_brittle_high && j > 150) {
            out.push_back(which + " at " + where + " lies in the temper embrittlement range and " +
                          "the J factor is " + text::fixed(j, 0) +
                          "; quench from the temper rather than cool slowly");
        }
    }
    return out;
}

}  // namespace qw::tempering
