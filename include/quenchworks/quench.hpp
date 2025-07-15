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

/// How a liquid that boils on the hot part draws heat as the part's surface cools: slowly under a
/// blanket of vapour, fastest as it boils on the surface, then by convection alone. The stages end
/// at surface temperatures, and each coefficient is a share of the medium's Grossmann average, so
/// the curve keeps the severity its table gives. A medium with no curve draws heat evenly.
struct Boiling {
    /// Where the vapour blanket collapses with no agitation, degrees Celsius; each step of
    /// agitation breaks it sooner, at a surface 40 degrees hotter.
    double leidenfrost;
    /// Where boiling is fiercest, and where it stops, degrees Celsius.
    double peak_at;
    double boiling;
    /// The coefficient under the vapour, at the peak, and in convection, as shares of the average.
    double vapour;
    double peak;
    double convection;

    bool none() const { return peak == 0; }
};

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
    Boiling stages;
    /// The liquid's density, kg/m3, and specific heat, J/kgK, which say how much heat a tank of
    /// it soaks up for each degree it rises; 0 for air.
    double density;
    double specific_heat;
};

/// How far a load warms a tank of a medium: the heat the steel gives up between `from` and the
/// bath, over the heat the liquid takes per degree. Throws InputError for air or an empty tank.
double bath_rise(const Quenchant& q, double load, double from, double bath, double litres);

/// The litres a tank needs so a load warms it no more than `rise` degrees.
double litres_for(const Quenchant& q, double load, double from, double bath, double rise);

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
    /// A polymer's concentration, percent; the table is for 15%, and a stronger solution lays a
    /// thicker film on the part and quenches more gently. Ignored for any other medium.
    double concentration = 15;

    /// Grossmann's severity per inch; an InputError when the medium is not used at that
    /// agitation.
    double severity() const;

    /// The heat transfer coefficient, W/m2K, on average over the quench.
    double h() const { return coefficient(severity()); }

    /// The coefficient while the part's surface is at a temperature, W/m2K, along the medium's
    /// boiling curve.
    double h_at(double surface) const;

    /// The quench in words, as "oil, moderate, at 60 C".
    std::string str() const;
};

/// What a polymer's concentration does to its severity against the table's 15%: (15 / c)^0.6,
/// from the makers' cooling curves of polyalkylene glycol from 5 to 30%. An InputError outside
/// that range.
double concentration_factor(double percent);

/// A quench in a named medium at an agitation, the bath at its usual temperature.
Quench make_quench(std::string_view medium, std::string_view agitation = "none");

}  // namespace qw
