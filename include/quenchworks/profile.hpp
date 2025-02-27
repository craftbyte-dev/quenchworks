#pragma once

#include <optional>
#include <vector>

#include "quenchworks/composition.hpp"
#include "quenchworks/cooling.hpp"

namespace qw {

/// The hardness at one point through a quenched section.
struct ProfilePoint {
    /// How far in from the surface, metres.
    double depth;
    /// The cooling rate it passed 700 C at, kelvin a second.
    double rate;
    /// The distance along a Jominy bar that cooled as fast, metres.
    double jominy;
    /// The hardness as quenched, HRC.
    double hrc;
};

/// The hardness through a section as quenched, from its surface to its centre.
struct Profile {
    std::vector<ProfilePoint> points;

    double surface() const { return points.front().hrc; }
    double centre() const { return points.back().hrc; }

    /// How deep the section is at least a hardness, metres from the surface: the whole half
    /// section when even the centre is, and empty when not even the surface is.
    std::optional<double> depth_to(double hrc) const;
};

/// The as quenched hardness at `points` depths from the surface to the centre of a cooled section,
/// by Lamont's method: each depth shows the hardness of the point on the steel's Jominy curve that
/// cooled through 700 C as fast, taking no point as cooling faster than the one outside it.
Profile as_quenched(const Composition& k, double grain, const cooling::Run& run, int points = 11);

}  // namespace qw
