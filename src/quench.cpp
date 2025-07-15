#include "quenchworks/quench.hpp"

#include <algorithm>
#include <cmath>

#include "quenchworks/error.hpp"
#include "quenchworks/furnace.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw {
namespace {

constexpr std::array<std::string_view, 6> agitations{"none", "mild",   "moderate",
                                                     "good", "strong", "violent"};

// Grossmann's severities, the middle of each range his table gives, with the polymer and salt
// rows from quench oil and polymer makers' cooling curves. The boiling stages follow the shape of
// the ISO 9950 probe curves of each kind of medium.
constexpr std::array<Quenchant, 9> media{{
    {"air", "still or fan blown air", {0.02, 0.025, 0.03, 0.04, 0.05, 0.08}, 25, 60, {}, 0, 0},
    {"salt",
     "nitrate salt for martempering and austempering",
     {0.5, 0.6, 0.8, 1.0, 1.3, 1.6},
     205,
     450,
     {},
     1900,
     1550},
    {"hot oil",
     "martempering oil",
     {0.20, 0.25, 0.30, 0.35, 0.50, 0.70},
     150,
     220,
     {760, 580, 330, 0.5, 2.0, 0.5},
     850,
     2150},
    {"oil",
     "conventional quench oil",
     {0.27, 0.32, 0.37, 0.45, 0.65, 0.95},
     60,
     90,
     {780, 600, 330, 0.5, 2.2, 0.45},
     870,
     2000},
    {"fast oil",
     "accelerated quench oil",
     {0.40, 0.45, 0.50, 0.60, 0.80, 1.10},
     60,
     90,
     {800, 640, 330, 0.5, 2.2, 0.45},
     870,
     2000},
    {"polymer",
     "polyalkylene glycol, 15% in water",
     {0.55, 0.65, 0.75, 0.90, 1.10, 1.50},
     35,
     50,
     {760, 500, 150, 0.5, 2.2, 0.5},
     1020,
     3900},
    {"water",
     "fresh water",
     {0.95, 1.05, 1.25, 1.45, 1.80, 4.0},
     25,
     40,
     {800, 500, 120, 0.5, 2.5, 0.5},
     1000,
     4180},
    {"brine",
     "10% salt in water",
     {2.0, 2.1, 2.3, 2.6, 3.0, 5.0},
     25,
     40,
     {950, 500, 120, 0.7, 1.8, 0.5},
     1070,
     3600},
    {"caustic",
     "5% sodium hydroxide in water",
     {2.2, 2.4, 2.6, 2.9, 3.3, 5.5},
     25,
     40,
     {950, 500, 120, 0.7, 1.8, 0.5},
     1050,
     3900},
}};

}  // namespace

std::string_view label(Agitation a) {
    return agitations[static_cast<std::size_t>(a)];
}

Agitation agitation(std::string_view word) {
    std::string w = text::lower(text::trim(word));
    for (std::size_t i = 0; i < agitations.size(); ++i) {
        if (agitations[i] == w) {
            return static_cast<Agitation>(i);
        }
    }
    throw InputError("no agitation " + std::string(word) +
                     "; try none, mild, moderate, good, strong or violent");
}

std::span<const Quenchant> quenchants() {
    return media;
}

const Quenchant& quenchant(std::string_view name) {
    std::string w = text::lower(text::trim(name));
    for (const Quenchant& q : media) {
        if (q.name == w) {
            return q;
        }
    }
    auto near = text::nearest(w, quenchant_names());
    throw InputError("no quenchant " + std::string(name) +
                     (near ? "; did you mean " + *near + "?" : "; see quenchworks quenchants"));
}

std::vector<std::string> quenchant_names() {
    std::vector<std::string> out;
    for (const Quenchant& q : media) {
        out.emplace_back(q.name);
    }
    return out;
}

double coefficient(double severity_per_inch) {
    return 2 * austenite_conductivity * severity_per_inch / 0.0254;
}

double severity_of(double h) {
    return h * 0.0254 / (2 * austenite_conductivity);
}

double concentration_factor(double percent) {
    if (!(percent >= 5 && percent <= 30)) {
        throw InputError("a polymer quench runs from 5 to 30% in water, not " +
                         text::fixed(percent, 1) + "%");
    }
    return std::pow(15 / percent, 0.6);
}

double Quench::severity() const {
    double s = medium->severity[static_cast<std::size_t>(agitation)];
    if (!(s > 0)) {
        throw InputError(std::string(medium->name) + " is not used with " +
                         std::string(label(agitation)) + " agitation");
    }
    if (std::string_view(medium->name) == "polymer") {
        s *= concentration_factor(concentration);
    }
    return s;
}

double Quench::h_at(double surface) const {
    double mean = h();
    const Boiling& b = medium->stages;
    if (b.none()) {
        return mean;
    }
    double end_of_vapour = b.leidenfrost + 40 * static_cast<double>(agitation);
    double peak_at = std::min(b.peak_at, end_of_vapour - 20);
    if (surface >= end_of_vapour) {
        return b.vapour * mean;
    }
    if (surface >= peak_at) {
        double f = (end_of_vapour - surface) / (end_of_vapour - peak_at);
        return mean * (b.vapour + f * (b.peak - b.vapour));
    }
    if (surface >= b.boiling) {
        double f = (peak_at - surface) / (peak_at - b.boiling);
        return mean * (b.peak + f * (b.convection - b.peak));
    }
    return b.convection * mean;
}

double bath_rise(const Quenchant& q, double load, double from, double bath, double litres) {
    if (q.density == 0) {
        throw InputError(std::string(q.name) + " is not held in a tank");
    }
    if (!(litres > 0) || !(load >= 0)) {
        throw InputError("a tank holds some liquid and a load is no less than nothing");
    }
    double given_up = load * furnace::heat_per_kilogram(bath, from);
    return given_up / (litres / 1000 * q.density * q.specific_heat);
}

double litres_for(const Quenchant& q, double load, double from, double bath, double rise) {
    if (!(rise > 0)) {
        throw InputError("a tank is let warm by some degrees");
    }
    return bath_rise(q, load, from, bath, 1000) * 1000 / rise;
}

std::string Quench::str() const {
    std::string name(medium->name);
    if (name == "polymer" && concentration != 15) {
        name += " at " + text::fixed(concentration, 0) + "%";
    }
    return name + ", " + std::string(label(agitation)) + ", at " +
           units::show(bath, units::Kind::temperature);
}

Quench make_quench(std::string_view medium, std::string_view how) {
    const Quenchant& q = quenchant(medium);
    return {&q, agitation(how), q.bath};
}

}  // namespace qw
