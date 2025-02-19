#include "quenchworks/quench.hpp"

#include "quenchworks/error.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw {
namespace {

constexpr std::array<std::string_view, 6> agitations{"none", "mild",   "moderate",
                                                     "good", "strong", "violent"};

// Grossmann's severities, the middle of each range his table gives, with the polymer and salt
// rows from quench oil and polymer makers' cooling curves
constexpr std::array<Quenchant, 9> media{{
    {"air", "still or fan blown air", {0.02, 0.025, 0.03, 0.04, 0.05, 0.08}, 25, 60},
    {"salt",
     "nitrate salt for martempering and austempering",
     {0.15, 0.2, 0.25, 0.3, 0.4, 0.5},
     205,
     450},
    {"hot oil", "martempering oil", {0.20, 0.25, 0.30, 0.35, 0.50, 0.70}, 150, 220},
    {"oil", "conventional quench oil", {0.27, 0.32, 0.37, 0.45, 0.65, 0.95}, 60, 90},
    {"fast oil", "accelerated quench oil", {0.40, 0.45, 0.50, 0.60, 0.80, 1.10}, 60, 90},
    {"polymer", "polyalkylene glycol, 15% in water", {0.55, 0.65, 0.75, 0.90, 1.10, 1.50}, 35, 50},
    {"water", "fresh water", {0.95, 1.05, 1.25, 1.45, 1.80, 4.0}, 25, 40},
    {"brine", "10% salt in water", {2.0, 2.1, 2.3, 2.6, 3.0, 5.0}, 25, 40},
    {"caustic", "5% sodium hydroxide in water", {2.2, 2.4, 2.6, 2.9, 3.3, 5.5}, 25, 40},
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

double Quench::severity() const {
    double s = medium->severity[static_cast<std::size_t>(agitation)];
    if (!(s > 0)) {
        throw InputError(std::string(medium->name) + " is not used with " +
                         std::string(label(agitation)) + " agitation");
    }
    return s;
}

std::string Quench::str() const {
    return std::string(medium->name) + ", " + std::string(label(agitation)) + ", at " +
           units::show(bath, units::Kind::temperature);
}

Quench make_quench(std::string_view medium, std::string_view how) {
    const Quenchant& q = quenchant(medium);
    return {&q, agitation(how), q.bath};
}

}  // namespace qw
