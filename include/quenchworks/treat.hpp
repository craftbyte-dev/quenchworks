#pragma once

#include <string>
#include <vector>

#include "quenchworks/cooling.hpp"
#include "quenchworks/critical.hpp"
#include "quenchworks/job.hpp"
#include "quenchworks/martensite.hpp"
#include "quenchworks/profile.hpp"

namespace qw {

/// What a job does to its part.
struct Treated {
    Critical critical;
    cooling::Run run;
    /// The hardness through the section as quenched.
    Profile quenched;
    /// The hardness at each of its points after the tempers, HV; the same as quenched when there
    /// are none.
    std::vector<double> tempered;
    /// The tempers' combined parameter, or 0 when there are none.
    double parameter;
    martensite::Outcome martensite;
    /// What falls short of the job's requirements or wants care, each a plain sentence.
    std::vector<std::string> findings;

    /// The final hardness at the surface and the centre, HV.
    double surface() const { return tempered.front(); }
    double centre() const { return tempered.back(); }
};

/// Works a job through: its critical temperatures, how its section cools, the hardness through it
/// as quenched by Lamont's method, the martensite and retained austenite, and the tempers. Then
/// checks the austenitize against the steel's range, the soak against the section, the bath
/// against its medium, the tempers for the embrittlement ranges, and the hardness against what the
/// job requires.
Treated treat(const Job& job);

}  // namespace qw
