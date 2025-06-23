#include "quenchworks/aging.hpp"

#include <array>

#include "quenchworks/tempering.hpp"
#include "quenchworks/text.hpp"

namespace qw::aging {
namespace {

// the H conditions by their aging temperature in Fahrenheit, an hour for H900 and four for the rest
constexpr std::array<Condition, 6> table{{
    {"H900", 482, 3600, 40, 1310e6},
    {"H925", 496, 14400, 38, 1170e6},
    {"H1025", 552, 14400, 35, 1070e6},
    {"H1075", 579, 14400, 32, 1000e6},
    {"H1100", 593, 14400, 31, 965e6},
    {"H1150", 621, 14400, 28, 930e6},
}};

double read(double celsius, double seconds, bool strength) {
    double p = tempering::parameter(celsius, seconds);
    auto value = [&](const Condition& c) { return strength ? c.tensile : c.hrc; };
    auto at = [](const Condition& c) { return tempering::parameter(c.celsius, c.seconds); };
    if (p <= at(table.front())) {
        return value(table.front());
    }
    for (std::size_t i = 1; i < table.size(); ++i) {
        if (p <= at(table[i])) {
            double f = (p - at(table[i - 1])) / (at(table[i]) - at(table[i - 1]));
            return value(table[i - 1]) + f * (value(table[i]) - value(table[i - 1]));
        }
    }
    return value(table.back());
}

}  // namespace

std::span<const Condition> conditions() {
    return table;
}

std::optional<Condition> condition(std::string_view name) {
    std::string n = text::lower(text::trim(name));
    for (const Condition& c : table) {
        if (text::lower(c.name) == n) {
            return c;
        }
    }
    return std::nullopt;
}

double aged_hrc(double celsius, double seconds) {
    return read(celsius, seconds, false);
}

double aged_tensile(double celsius, double seconds) {
    return read(celsius, seconds, true);
}

}  // namespace qw::aging
