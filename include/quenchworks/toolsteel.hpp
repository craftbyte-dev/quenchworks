#pragma once

#include <optional>
#include <span>
#include <string_view>

namespace qw::toolsteel {

/// A tool steel's hardening and tempering as its makers publish them, which the low alloy models
/// cannot give: its carbides dissolve only partly, and molybdenum, vanadium and tungsten harden
/// it again as it tempers.
struct Data {
    std::string_view grade;
    /// The austenitizing range, degrees Celsius.
    double low;
    double high;
    /// The quench it takes.
    std::string_view quench;
    /// Its hardness as quenched from the middle of the range, HRC.
    double quenched;
    /// The tempering curve: the hardness after two tempers of two hours at each temperature.
    std::span<const double> temperatures;
    std::span<const double> hardness;
};

/// Every tool steel the program has data for.
std::span<const Data> all();

/// The data for a grade, by its name as the library writes it; empty when there is none.
std::optional<Data> find(std::string_view grade);

/// The hardness after tempering, HRC, read off the curve: the temper given is first turned into
/// the temperature that does as much in two tempers of two hours, by Hollomon and Jaffe's
/// parameter, then the curve is read there. Off the ends of the curve, the hardness of its end.
double tempered(const Data& d, double parameter);

/// The hottest temperature on the curve, read every degree, whose two tempers of two hours leave
/// at least a hardness, HRC; tempering as hot as the hardness allows gives the most toughness and
/// the steadiest size. Empty when no temper on the curve leaves it that hard.
std::optional<double> temperature_for(const Data& d, double hrc);

/// The parameter of the curve's own temper, two of two hours, at a temperature.
double curve_parameter(double celsius);

}  // namespace qw::toolsteel
