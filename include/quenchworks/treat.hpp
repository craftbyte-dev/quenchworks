#pragma once

#include <optional>
#include <string>
#include <vector>

#include "quenchworks/carburize.hpp"
#include "quenchworks/cooling.hpp"
#include "quenchworks/critical.hpp"
#include "quenchworks/distortion.hpp"
#include "quenchworks/job.hpp"
#include "quenchworks/martensite.hpp"
#include "quenchworks/nitride.hpp"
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
    /// The ASTM grain size the austenite has grown to by the quench, which is what the
    /// hardenability is worked at.
    double grain;
    /// The tempers' combined parameter, or 0 when there are none.
    double parameter;
    martensite::Outcome martensite;
    /// For a carburized job, the carbon through the case, its hardness as quenched and after
    /// the tempers, HV, and the effective case depth to 550 HV after them.
    std::optional<carburize::Profile> carbon;
    std::optional<carburize::CaseHardness> case_quenched;
    std::vector<double> case_tempered;
    double effective_case = 0;
    /// For a nitrided job, what the nitriding leaves on the tempered part.
    std::optional<nitride::Result> nitrided;
    /// The surface's temperature as it enters the quench, after the delay in the air.
    double entering = 0;
    /// The risk the quench cracks the part.
    distortion::Cracking cracking;
    /// How much the part grows in each dimension through the job, as a share.
    double growth = 0;
    /// What to do about a through hardened surface out of its range: the temper that brings a
    /// part too hard into it, or that a part too soft must be hardened again. Empty when the
    /// surface is in range or nothing helps.
    std::string suggestion;
    /// What falls short of the job's requirements or wants care, each a plain sentence.
    std::vector<std::string> findings;

    /// The final hardness at the surface, the case's when there is one, and at the centre, HV.
    double surface() const {
        if (nitrided) {
            return nitrided->surface_hv;
        }
        return case_tempered.empty() ? tempered.front() : case_tempered.front();
    }
    double centre() const { return tempered.back(); }
};

/// Works a job through: its critical temperatures, how its section cools, the hardness through it
/// as quenched by Lamont's method, the martensite and retained austenite, and the tempers. Then
/// checks the austenitize against the steel's range, the soak against the section, the bath
/// against its medium, the tempers for the embrittlement ranges, and the hardness against what the
/// job requires.
Treated treat(const Job& job);

}  // namespace qw
