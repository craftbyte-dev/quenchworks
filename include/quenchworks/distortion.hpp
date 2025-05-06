#pragma once

#include <string>
#include <string_view>

#include "quenchworks/composition.hpp"

namespace qw::distortion {

/// How likely a quench is to crack a part.
enum class Risk { low, moderate, high };

std::string_view label(Risk r);

/// The risk of quench cracking and why. What cracks a part is a quench far more severe than its
/// steel needs: one that hardens through in oil but is quenched in water, so the surface turns to
/// martensite and the core follows late and swells against it. High: carbon of 0.30% or more in a
/// water quench of a steel whose ideal diameter is half again the section, or carbon of 0.55% or
/// more in any water quench. Moderate: carbon of 0.35% or more in a quench of 0.6 per inch or
/// more on a steel that hardens the section through, or an Ms under 200 C in anything brisker
/// than still oil, where the martensite forms late and all at once.
struct Cracking {
    Risk risk;
    /// Why, in words; empty when the risk is low.
    std::string reason;
};

Cracking cracking(const Composition& k, double severity, double ms, double di, double size);

/// The specific volume of each structure, cm3/g, by Lement (1959), for a carbon content.
double austenite_volume(double carbon);
double martensite_volume(double carbon);
double annealed_volume(double carbon);

/// The change in length on hardening from annealed, as a share: a part that ends `martensite`
/// martensite and `austenite` retained austenite, the rest as it was, grows by a third of the
/// change in volume. A temper of parameter `p` takes back the martensite's share of the growth as
/// it gives up its carbon, all of it by a parameter of 18000; 0 is no temper.
double growth(double carbon, double martensite, double austenite, double p = 0);

}  // namespace qw::distortion
