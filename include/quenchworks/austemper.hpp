#pragma once

#include "quenchworks/composition.hpp"
#include "quenchworks/cooling.hpp"
#include "quenchworks/kinetics.hpp"

namespace qw::austemper {

/// What quenching into a hot salt bath and holding there does to a section.
struct Plan {
    /// The bath, degrees Celsius, and the steel's Ms and Bs.
    double bath;
    double ms;
    double bs;
    /// When the centre comes within 10 degrees of the bath, seconds.
    double equalized;
    /// The ferrite and pearlite the centre makes on its way down, as a share.
    double on_the_way;
    /// When bainite starts and finishes at the bath, held there, seconds.
    double bainite_starts;
    double bainite_ends;
    /// The hardness of bainite formed at the bath, HRC: the martensite hardness of the carbon,
    /// less a tenth of a point for each degree the bath stands over Ms.
    double hardness;
};

/// Quenches a section from `from` into salt at `bath` with the agitation's severity, follows its
/// centre down by the additivity rule, and reads the bainite reaction at the bath from the
/// isothermal model.
Plan plan(const Composition& k, double grain, cooling::Shape shape, double size, double bath,
          double from = 850, double severity = 1.0);

}  // namespace qw::austemper
