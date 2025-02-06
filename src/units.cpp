#include "quenchworks/units.hpp"

#include <array>
#include <cctype>
#include <cmath>
#include <optional>
#include <string>

#include "quenchworks/error.hpp"
#include "quenchworks/text.hpp"

namespace qw::units {
namespace {

std::string squeeze(std::string_view s) {
    std::string out;
    for (char c : s) {
        if (c != ' ') {
            out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
    }
    return out;
}

/// A unit's spelling, its kind, and what takes a value in it to the held unit: value times
/// factor, plus offset.
struct Unit {
    const char* spelling;
    Kind kind;
    double factor;
    double offset = 0;
};

constexpr double inch = 0.0254;
constexpr double pound = 0.45359237;
constexpr double fahrenheit = 5.0 / 9.0;
constexpr double btu_per_hour = 0.29307107;

constexpr std::array<Unit, 38> table{{
    {"m", Kind::length, 1},
    {"cm", Kind::length, 0.01},
    {"mm", Kind::length, 0.001},
    {"um", Kind::length, 1e-6},
    {"in", Kind::length, inch},
    {"inch", Kind::length, inch},
    {"inches", Kind::length, inch},
    {"ft", Kind::length, 12 * inch},
    {"c", Kind::temperature, 1},
    {"k", Kind::temperature, 1, -273.15},
    {"f", Kind::temperature, fahrenheit, -32 * fahrenheit},
    {"c", Kind::difference, 1},
    {"k", Kind::difference, 1},
    {"f", Kind::difference, fahrenheit},
    {"s", Kind::time, 1},
    {"sec", Kind::time, 1},
    {"min", Kind::time, 60},
    {"h", Kind::time, 3600},
    {"hr", Kind::time, 3600},
    {"hours", Kind::time, 3600},
    {"d", Kind::time, 86400},
    {"kg", Kind::mass, 1},
    {"g", Kind::mass, 0.001},
    {"t", Kind::mass, 1000},
    {"lb", Kind::mass, pound},
    {"lbs", Kind::mass, pound},
    {"c/s", Kind::rate, 1},
    {"k/s", Kind::rate, 1},
    {"f/s", Kind::rate, fahrenheit},
    {"c/min", Kind::rate, 1.0 / 60},
    {"c/h", Kind::rate, 1.0 / 3600},
    {"f/h", Kind::rate, fahrenheit / 3600},
    {"w/m2k", Kind::coefficient, 1},
    {"btu/hft2f", Kind::coefficient, 5.678263},
    {"w", Kind::power, 1},
    {"kw", Kind::power, 1000},
    {"mw", Kind::power, 1e6},
    {"btu/h", Kind::power, btu_per_hour},
}};

// the unit a bare number is in
constexpr std::array<const char*, 8> bare{"mm", "c", "k", "h", "kg", "k/s", "w/m2k", "kw"};

struct Shown {
    const char* si;
    int si_places;
    const char* us;
    int us_places;
};

constexpr std::array<Shown, 8> shown_as{{
    {"mm", 1, "in", 3},
    {"C", 0, "F", 0},
    {"K", 0, "F", 0},
    {"s", 0, "s", 0},
    {"kg", 1, "lb", 1},
    {"C/s", 1, "F/s", 1},
    {"W/m2K", 0, "Btu/hft2F", 1},
    {"kW", 1, "kW", 1},
}};

const Unit* find(std::string_view spelling, Kind kind) {
    std::string s = squeeze(spelling);
    for (const Unit& u : table) {
        if (u.kind == kind && s == u.spelling) {
            return &u;
        }
    }
    return nullptr;
}

thread_local System current = System::si;

}  // namespace

const char* name(Kind kind) {
    constexpr std::array<const char*, 8> names{
        "length", "temperature",  "temperature difference",    "time",
        "mass",   "cooling rate", "heat transfer coefficient", "power"};
    return names[static_cast<std::size_t>(kind)];
}

bool knows(std::string_view unit, Kind kind) {
    return find(unit, kind) != nullptr;
}

double parse(std::string_view input, Kind kind) {
    std::string_view t = text::trim(input);
    // the number is the longest start that reads as one
    std::size_t split = 0;
    for (std::size_t i = t.size(); i > 0; --i) {
        if (text::number(t.substr(0, i))) {
            split = i;
            break;
        }
    }
    if (split == 0) {
        throw InputError(std::string(name(kind)) + " needs a number, not " + std::string(t));
    }
    double value = *text::number(t.substr(0, split));
    std::string_view rest = text::trim(t.substr(split));
    const Unit* u = find(rest.empty() ? bare[static_cast<std::size_t>(kind)] : rest, kind);
    if (!u) {
        throw InputError(std::string(rest) + " is not a unit of " + name(kind) + ", in " +
                         std::string(t));
    }
    double held = value * u->factor + u->offset;
    if (kind == Kind::temperature && held < -273.15) {
        throw InputError(std::string(t) + " is colder than absolute zero");
    }
    return held;
}

double express(double held, std::string_view unit, Kind kind) {
    const Unit* u = find(unit, kind);
    if (!u) {
        throw InputError(std::string(unit) + " is not a unit of " + name(kind));
    }
    return (held - u->offset) / u->factor;
}

ShowIn::ShowIn(System system) : was_(current) {
    current = system;
}

ShowIn::~ShowIn() {
    current = was_;
}

System shown() {
    return current;
}

const char* unit_of(Kind kind) {
    const Shown& s = shown_as[static_cast<std::size_t>(kind)];
    return current == System::si ? s.si : s.us;
}

std::string figure(double held, Kind kind) {
    const Shown& s = shown_as[static_cast<std::size_t>(kind)];
    bool si = current == System::si;
    return text::fixed(express(held, si ? s.si : s.us, kind), si ? s.si_places : s.us_places);
}

std::string show(double held, Kind kind) {
    if (kind == Kind::time) {
        return duration(held);
    }
    return figure(held, kind) + " " + unit_of(kind);
}

std::string duration(double seconds) {
    if (std::abs(seconds) < 120) {
        return text::fixed(seconds, seconds < 10 ? 1 : 0) + " s";
    }
    if (std::abs(seconds) < 7200) {
        return text::fixed(seconds / 60, 0) + " min";
    }
    return text::fixed(seconds / 3600, 1) + " h";
}

}  // namespace qw::units
