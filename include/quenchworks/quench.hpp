#pragma once

#include <array>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace qw {

/// How hard a bath is stirred or the part moved in it, the rows of Grossmann's table.
enum class Agitation { none, mild, moderate, good, strong, violent };

/// The word for an agitation, as "moderate".
std::string_view label(Agitation a);

/// The agitation a word names; an InputError naming the choices when none.
Agitation agitation(std::string_view word);

/// A quenching medium and how severely it draws heat at each agitation.
struct Quenchant {
    std::string_view name;
    std::string_view description;
    /// Grossmann's severity H, per inch, for each agitation; 0 where the medium is not used so.
    std::array<double, 6> severity;
    /// The temperature the bath is usually held at, degrees Celsius.
    double bath;
    /// The hottest the bath may run before it boils, flashes or breaks down, degrees Celsius.
    double hottest;
};

/// Every quenchant the program knows, slowest first.
std::span<const Quenchant> quenchants();

/// The quenchant a name means, ignoring case; an InputError suggesting the nearest when none.
const Quenchant& quenchant(std::string_view name);

/// The names of every quenchant.
std::vector<std::string> quenchant_names();

/// The heat transfer coefficient, W/m2K, that a Grossmann severity per inch stands for: H is
/// h / 2k, with k the conductivity of austenite, 25 W/mK.
double coefficient(double severity_per_inch);

/// The severity per inch a heat transfer coefficient stands for.
double severity_of(double coefficient);

/// The conductivity of austenite the severity is taken against, W/mK.
inline constexpr double austenite_conductivity = 25;

/// A quench as it is run: the medium, how it is stirred, and the bath's temperature.
struct Quench {
    const Quenchant* medium;
    Agitation agitation;
    double bath;

    /// Grossmann's severity per inch; an InputError when the medium is not used at that
    /// agitation.
    double severity() const;

    /// The heat transfer coefficient, W/m2K.
    double h() const { return coefficient(severity()); }

    /// The quench in words, as "oil, moderate, at 60 C".
    std::string str() const;
};

/// A quench in a named medium at an agitation, the bath at its usual temperature.
Quench make_quench(std::string_view medium, std::string_view agitation = "none");

}  // namespace qw
