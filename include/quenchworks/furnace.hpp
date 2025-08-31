#pragma once

#include "quenchworks/cooling.hpp"

namespace qw::furnace {

/// Stefan and Boltzmann's constant, W/m2K4.
inline constexpr double stefan = 5.670374419e-8;

/// The coefficient radiation from furnace walls at `furnace` gives a surface at `surface`, W/m2K,
/// taking the walls as black and the steel at `emissivity`: e sigma (Ts2 + Tf2)(Ts + Tf) in
/// kelvin.
double radiant(double surface, double furnace, double emissivity);

/// How a section comes up to temperature in a furnace.
struct HeatUp {
    /// When the surface and the centre come within 10 degrees of the furnace, seconds.
    double surface;
    double centre;
    /// The soak the shop rule wants once the surface is at temperature.
    double soak;
    /// The time in the furnace: the surface's time and the soak, and never less than a quarter
    /// of an hour past the centre's.
    double total;
    /// How the section heated, to draw.
    cooling::Run run;
};

/// Heats a section from `start` in a furnace at `furnace` by radiation, the steel at `emissivity`,
/// and convection at `convection` W/m2K, and gives when its surface and centre come to within
/// `within` degrees, and the furnace time.
HeatUp heat_up(cooling::Shape shape, double size, double furnace, double start = 20,
               double emissivity = 0.8, double convection = 15, double within = 10);

/// The mass of a part, kilograms: a round bar of a diameter and length, or a plate of a thickness
/// and a face area in square metres.
double mass(cooling::Shape shape, double size, double extent);

/// The heat a kilogram of steel takes to go from one temperature to another, J/kg, the specific
/// heat integrated over the climb, without the latent heat of transformation.
double heat_per_kilogram(double from, double to);

/// The time a furnace of a power, watts, takes to put `joules` into a load when only a share
/// `efficiency` of its power reaches the work, seconds. Throws InputError for no power.
double power_limited(double joules, double power, double efficiency = 0.6);

/// The latent heat taken up at Ac1 as the steel turns to austenite, J/kg.
inline constexpr double transformation_heat = 70000;

}  // namespace qw::furnace
