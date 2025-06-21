#include "quenchworks/grades.hpp"

#include <array>

#include "quenchworks/error.hpp"
#include "quenchworks/text.hpp"

namespace qw {
namespace {

// The ranges are the SAE J403 and J404 chemistries and the AISI tool steel analyses, with the
// phosphorus and sulfur limits of the alloy grades; silicon is the usual 0.15 to 0.35 where the
// standard leaves it to the mill.
constexpr std::array<Grade, 35> library{{
    {"1018", "low carbon steel for case hardening and general machining", Use::carburizing,
     "0.15C 0.60Mn", "0.20C 0.90Mn 0.040P 0.050S", 7, 1.0},
    {"1020", "low carbon steel", Use::carburizing, "0.18C 0.30Mn", "0.23C 0.60Mn 0.040P 0.050S", 7,
     1.0},
    {"1045", "medium carbon steel for shafts and gears hardened in water", Use::through,
     "0.43C 0.60Mn", "0.50C 0.90Mn 0.040P 0.050S", 7, 1.05},
    {"1050", "medium carbon steel for flame and induction hardened parts", Use::through,
     "0.48C 0.60Mn", "0.55C 0.90Mn 0.040P 0.050S", 7, 1.08},
    {"1060", "carbon steel for springs, clips and wear parts", Use::spring, "0.55C 0.60Mn",
     "0.65C 0.90Mn 0.040P 0.050S", 7, 1.10},
    {"1080", "high carbon steel for springs and blades", Use::spring, "0.75C 0.60Mn",
     "0.88C 0.90Mn 0.040P 0.050S", 7, 1.15},
    {"1095", "high carbon steel for blades and flat springs", Use::spring, "0.90C 0.30Mn",
     "1.03C 0.50Mn 0.040P 0.050S", 7, 1.25},
    {"1541", "carbon manganese steel for forged shafts and axles", Use::through, "0.36C 1.35Mn",
     "0.44C 1.65Mn 0.040P 0.050S", 7, 1.1},
    {"10B21", "boron treated low carbon steel for cold headed bolts", Use::through,
     "0.18C 0.70Mn 0.0005B", "0.23C 1.00Mn 0.003B 0.030P 0.050S", 7, 1.05},
    {"15B37", "boron treated carbon manganese steel for through hardened bolts", Use::through,
     "0.30C 1.00Mn 0.0005B", "0.39C 1.50Mn 0.003B 0.030P 0.050S", 7, 1.15},
    {"4130", "chromium molybdenum steel for tube and sheet", Use::through,
     "0.28C 0.40Mn 0.15Si 0.80Cr 0.15Mo", "0.33C 0.60Mn 0.35Si 1.10Cr 0.25Mo 0.035P 0.040S", 7,
     1.4},
    {"4140", "chromium molybdenum steel for shafts, gears and bolts", Use::through,
     "0.38C 0.75Mn 0.15Si 0.80Cr 0.15Mo", "0.43C 1.00Mn 0.35Si 1.10Cr 0.25Mo 0.035P 0.040S", 7,
     1.45},
    {"4145", "chromium molybdenum steel for drill collars and heavier shafts", Use::through,
     "0.43C 0.75Mn 0.15Si 0.80Cr 0.15Mo", "0.48C 1.00Mn 0.35Si 1.10Cr 0.25Mo 0.035P 0.040S", 7,
     1.50},
    {"4150", "chromium molybdenum steel for gun barrels and hard wearing shafts", Use::through,
     "0.48C 0.75Mn 0.15Si 0.80Cr 0.15Mo", "0.53C 1.00Mn 0.35Si 1.10Cr 0.25Mo 0.035P 0.040S", 7,
     1.55},
    {"4340", "nickel chromium molybdenum steel for heavy sections", Use::through,
     "0.38C 0.60Mn 0.15Si 1.65Ni 0.70Cr 0.20Mo",
     "0.43C 0.80Mn 0.35Si 2.00Ni 0.90Cr 0.30Mo 0.035P 0.040S", 7, 2.2},
    {"8630", "nickel chromium molybdenum steel for forgings and tube", Use::through,
     "0.28C 0.70Mn 0.15Si 0.40Ni 0.40Cr 0.15Mo",
     "0.33C 0.90Mn 0.35Si 0.70Ni 0.60Cr 0.25Mo 0.035P 0.040S", 7, 1.50},
    {"300M", "silicon modified 4340 for landing gear", Use::through,
     "0.40C 0.65Mn 1.45Si 1.65Ni 0.70Cr 0.30Mo 0.05V",
     "0.46C 0.90Mn 1.80Si 2.00Ni 0.95Cr 0.45Mo 0.10V 0.010P 0.010S", 8, 4.50},
    {"8640", "nickel chromium molybdenum steel, lean", Use::through,
     "0.38C 0.75Mn 0.15Si 0.40Ni 0.40Cr 0.15Mo",
     "0.43C 1.00Mn 0.35Si 0.70Ni 0.60Cr 0.25Mo 0.035P 0.040S", 7, 1.6},
    {"8620", "nickel chromium molybdenum steel for carburized gears", Use::carburizing,
     "0.18C 0.70Mn 0.15Si 0.40Ni 0.40Cr 0.15Mo",
     "0.23C 0.90Mn 0.35Si 0.70Ni 0.60Cr 0.25Mo 0.035P 0.040S", 7, 1.55},
    {"4620", "nickel molybdenum steel for carburized gears and bearings", Use::carburizing,
     "0.17C 0.45Mn 0.15Si 1.65Ni 0.20Mo", "0.22C 0.65Mn 0.35Si 2.00Ni 0.30Mo 0.035P 0.040S", 7,
     1.90},
    {"4820", "high nickel molybdenum steel for heavily loaded carburized gears", Use::carburizing,
     "0.18C 0.50Mn 0.15Si 3.25Ni 0.20Mo", "0.23C 0.70Mn 0.35Si 3.75Ni 0.30Mo 0.035P 0.040S", 7,
     2.60},
    {"4320", "nickel chromium molybdenum steel for carburized heavy gears", Use::carburizing,
     "0.17C 0.45Mn 0.15Si 1.65Ni 0.40Cr 0.20Mo",
     "0.22C 0.65Mn 0.35Si 2.00Ni 0.60Cr 0.30Mo 0.035P 0.040S", 7, 2.0},
    {"9310", "high nickel steel for carburized aircraft gears", Use::carburizing,
     "0.08C 0.45Mn 0.15Si 3.00Ni 1.00Cr 0.08Mo",
     "0.13C 0.65Mn 0.35Si 3.50Ni 1.40Cr 0.15Mo 0.025P 0.040S", 7, 3.0},
    {"135M", "Nitralloy 135 Modified, aluminium bearing steel for nitriding", Use::nitriding,
     "0.38C 0.40Mn 0.15Si 1.40Cr 0.30Mo 0.95Al",
     "0.45C 0.70Mn 0.35Si 1.80Cr 0.45Mo 1.30Al 0.025P 0.025S", 7, 2.8},
    {"5160", "chromium spring steel for leaf springs", Use::spring, "0.56C 0.75Mn 0.15Si 0.70Cr",
     "0.64C 1.00Mn 0.35Si 0.90Cr 0.035P 0.040S", 7, 1.35},
    {"9260", "silicon manganese spring steel", Use::spring, "0.56C 0.75Mn 1.80Si",
     "0.64C 1.00Mn 2.20Si 0.035P 0.040S", 7, 1.40},
    {"6150", "chromium vanadium spring steel", Use::spring, "0.48C 0.70Mn 0.15Si 0.80Cr 0.15V",
     "0.53C 0.90Mn 0.35Si 1.10Cr 0.25V 0.035P 0.040S", 7, 1.6},
    {"52100", "high carbon chromium bearing steel", Use::bearing, "0.98C 0.25Mn 0.15Si 1.30Cr",
     "1.10C 0.45Mn 0.35Si 1.60Cr 0.025P 0.025S", 8, 1.9},
    {"W1", "water hardening tool steel", Use::tool, "0.90C 0.10Mn 0.10Si",
     "1.10C 0.40Mn 0.40Si 0.15Cr 0.10V 0.030P 0.030S", 8, 2.0},
    {"O1", "oil hardening tool steel for gauges and dies", Use::tool,
     "0.85C 1.00Mn 0.10Si 0.40Cr 0.40W", "1.00C 1.40Mn 0.50Si 0.60Cr 0.30V 0.60W 0.030P 0.030S", 8,
     3.5},
    {"A2", "air hardening cold work tool steel", Use::tool,
     "0.95C 0.40Mn 0.10Si 4.75Cr 0.90Mo 0.15V",
     "1.05C 1.00Mn 0.50Si 5.50Cr 1.40Mo 0.50V 0.030P 0.030S", 8, 5.0},
    {"D2", "high carbon high chromium cold work tool steel", Use::tool,
     "1.40C 0.20Mn 0.10Si 11.00Cr 0.70Mo 0.50V",
     "1.60C 0.60Mn 0.60Si 13.00Cr 1.20Mo 1.10V 0.030P 0.030S", 8, 6.0},
    {"H13", "chromium hot work tool steel for dies", Use::tool,
     "0.32C 0.20Mn 0.80Si 4.75Cr 1.10Mo 0.80V",
     "0.45C 0.50Mn 1.20Si 5.50Cr 1.75Mo 1.20V 0.030P 0.030S", 8, 6.5},
    {"S7", "shock resisting tool steel", Use::tool, "0.45C 0.20Mn 0.20Si 3.00Cr 1.30Mo",
     "0.55C 0.90Mn 1.00Si 3.50Cr 1.80Mo 0.35V 0.030P 0.030S", 8, 6.0},
    {"440C", "high carbon martensitic stainless steel", Use::stainless,
     "0.95C 0.30Mn 0.30Si 16.0Cr", "1.20C 1.00Mn 1.00Si 18.0Cr 0.75Mo 0.040P 0.030S", 8, 7.0},
}};

std::string key(std::string_view name) {
    std::string k;
    for (char ch : text::lower(name)) {
        if (ch != ' ' && ch != '-') {
            k += ch;
        }
    }
    for (std::string_view prefix : {"aisi/sae", "aisi", "sae"}) {
        if (k.compare(0, prefix.size(), prefix) == 0 && k.size() > prefix.size()) {
            k.erase(0, prefix.size());
            break;
        }
    }
    return k;
}

}  // namespace

std::string_view label(Use use) {
    constexpr std::array<std::string_view, 7> words{
        "through hardening", "carburizing", "nitriding", "spring", "bearing", "tool", "stainless"};
    return words[static_cast<std::size_t>(use)];
}

Composition Grade::minimum() const {
    return Composition::parse(low);
}

Composition Grade::maximum() const {
    return Composition::parse(high);
}

Composition Grade::nominal() const {
    Composition lo = minimum();
    Composition hi = maximum();
    Composition mid;
    for (std::size_t i = 0; i < element_count; ++i) {
        auto e = static_cast<Element>(i);
        // an element the standard caps but does not ask for, as phosphorus, is taken at a
        // third of its cap, as a clean heat holds
        double typical = lo[e] > 0 ? (lo[e] + hi[e]) / 2 : hi[e] / 3;
        mid.set(e, typical);
    }
    return mid;
}

std::span<const Grade> grades() {
    return library;
}

const Grade* find_grade(std::string_view name) {
    std::string k = key(name);
    for (const Grade& g : library) {
        if (key(g.name) == k) {
            return &g;
        }
    }
    return nullptr;
}

const Grade& grade(std::string_view name) {
    if (const Grade* g = find_grade(name)) {
        return *g;
    }
    auto near = text::nearest(key(name), grade_names());
    throw InputError("no grade called " + std::string(name) +
                     (near ? "; did you mean " + *near + "?" : "; see quenchworks grades"));
}

std::vector<std::string> grade_names() {
    std::vector<std::string> out;
    for (const Grade& g : library) {
        out.emplace_back(g.name);
    }
    return out;
}

}  // namespace qw
