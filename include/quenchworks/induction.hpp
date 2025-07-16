#pragma once

#include <vector>

#include "quenchworks/composition.hpp"

namespace qw::induction {

/// The Curie temperature, degrees Celsius, above which steel is no longer magnetic and the
/// current spreads deeper.
inline constexpr double curie = 770;

/// The electrical resistivity of steel, ohm metres, rising from 0.2 micro ohm metres cold to 1.2
/// at the Curie temperature and held there.
double resistivity(double celsius);

/// The relative permeability the current sees: about 30 below the Curie temperature at the field
/// strengths of hardening coils, 1 above it.
double permeability(double celsius);

/// The reference depth the current flows in, metres: 503 sqrt(rho / (mu f)).
double reference_depth(double celsius, double frequency);

/// The frequencies, hertz, that suit a hardened depth: those whose hot reference depth is from
/// 1.2 to 2 times it, so the heat goes in where the case is wanted without overheating the
/// surface.
struct Band {
    double low;
    double high;
};

Band frequencies(double depth);

/// What heating a surface by induction does.
struct Heating {
    /// The seconds the power is on.
    double seconds;
    /// The surface's temperature when it goes off, degrees Celsius.
    double surface;
    /// How deep the steel is over its hardening temperature then, metres.
    double hardened;
    /// The hardening temperature: Ac3 and 100 degrees, as rapid heating wants.
    double austenitize;
};

/// Heats a steel surface by a power density, W/m2, at a frequency, by an implicit finite volume
/// method in depth with the heat put in falling away as exp(-2x / d), d the reference depth at
/// each point's temperature, until the steel `depth` below the surface reaches Ac3 and 100
/// degrees. Throws ProcessError when the power cannot get there in a minute.
Heating heat(const Composition& k, double power, double frequency, double depth);

/// One depth of an induction hardened part and its hardness, HV.
struct Layer {
    double depth;
    double hv;
};

/// The hardness through an induction hardened skin as sprayed: the martensite hardness of the
/// steel's carbon over the depth heated past its hardening temperature, then a transition a
/// fifth as deep again in which it falls to the core's, and the core below. The spray quench of a
/// thin skin over a cold core is fast enough to harden whatever was austenite.
std::vector<Layer> hardness_profile(const Composition& k, const Heating& h, double core_hv,
                                    int points = 16);

}  // namespace qw::induction
