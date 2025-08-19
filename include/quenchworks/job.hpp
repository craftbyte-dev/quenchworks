#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "quenchworks/composition.hpp"
#include "quenchworks/cooling.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/quench.hpp"

namespace qw {

/// A hardness a job asks for: from a least to a most, both held as Vickers, with the scale it was
/// written in to show it back.
struct Requirement {
    double least;
    /// Infinite when only a least is asked for.
    double most;
    hardness::Scale scale;

    /// Whether a hardness, HV, meets it.
    bool met(double hv) const { return hv >= least && hv <= most; }

    /// The requirement as written, as "28 to 34 HRC" or "at least 50 HRC".
    std::string str() const;
};

/// Reads a requirement: "28-34 HRC", "28 to 34 HRC", or "50 HRC" or "at least 50 HRC" for at
/// least that much.
Requirement parse_requirement(std::string_view text);

/// One temper of a job.
struct Temper {
    double celsius;
    double seconds;
};

/// A depth a job asks of a carburized case, from a least to a most, metres.
struct DepthRequirement {
    double least;
    double most;

    bool met(double depth) const { return depth >= least && depth <= most; }
    std::string str() const;
};

/// Reads a depth wanted: "0.8-1.2 mm", "0.8 to 1.2 mm" or "0.03-0.05 in".
DepthRequirement parse_depth(std::string_view text);

/// One stage of carburizing before the quench.
struct CaseStage {
    double celsius;
    double seconds;
    /// The carbon potential, percent; 0 for a diffuse with no gas.
    double potential;
    /// Ammonia added to the gas, percent, which carbonitrides; 0 for none.
    double ammonia = 0;
};

/// A gas nitriding cycle run on the hardened and tempered part.
struct NitrideCycle {
    double celsius;
    double seconds;
    /// The nitriding potential, atm^-1/2.
    double kn;
};

/// An austemper: the part quenched into salt above Ms and held there until it is bainite.
struct AustemperHold {
    double celsius;
    double seconds;
};

/// An induction hardening of the skin after the part is hardened and tempered through.
struct InductionPass {
    /// Hertz, watts a square metre, and the depth to harden, metres.
    double frequency;
    double power;
    double depth;
};

/// A heat treatment job as its file describes it.
struct Job {
    std::string name;
    /// The file it was read from, for messages.
    std::string source;
    /// The grade named, or empty when only an analysis is given.
    std::string grade;
    Composition composition;
    double grain;
    cooling::Shape shape;
    /// The bar's diameter or the plate's thickness, metres.
    double size;
    /// Its length, metres, or 0 when not given.
    double length;
    /// Whether its hardness is worked from the transformation kinetics rather than by Lamont's
    /// method from the Jominy curve.
    bool kinetics = false;
    double austenitize;
    /// The soak at temperature, seconds.
    double soak;
    /// Whether the soak was worked out rather than given.
    bool soak_given;
    Quench quench;
    /// The seconds the part spends in the air between the furnace and the quench.
    double delay = 0;
    std::vector<Temper> tempers;
    /// A cold treatment after the quench, degrees Celsius, when there is one.
    std::optional<double> cold;
    std::optional<Requirement> surface;
    std::optional<Requirement> core;
    /// The carburizing stages, in order, before the part is quenched; none for a through
    /// hardening job.
    std::vector<CaseStage> carburize;
    /// The effective case depth to 550 HV the job asks, or for a nitrided job the depth of its
    /// diffusion zone.
    std::optional<DepthRequirement> case_depth;
    /// The coarsest ASTM grain size the job allows, and the most retained austenite, as a share.
    std::optional<double> grain_at_least;
    std::optional<double> retained_at_most;
    /// The induction hardening of the skin after the tempers, when there is one.
    std::optional<InductionPass> induction;
    /// The austemper the part is quenched into instead of hardening to martensite.
    std::optional<AustemperHold> austemper;
    /// The nitriding cycle after the tempers, when there is one.
    std::optional<NitrideCycle> nitride;
};

/// The soak a section wants once its surface is at temperature, by the shop rule of an hour for
/// every 25 mm of section and never under half an hour.
double soak_for(double size);

/// Reads a job from the text of its file. Sections: [job] name; [steel] grade, analysis, grain;
/// [part] shape, size, length; [austenitize] temperature, time; [quench] medium, agitation, bath;
/// [temper] temperature, time, as many as are done; [cold] temperature; [carburize] temperature,
/// time, potential, as many stages as are run; [nitride] temperature, time, and kn or
/// dissociation; [require] surface, core, case.
/// [steel], [part], [austenitize] and [quench] are needed. Mistakes are InputErrors naming the
/// line, and the file once `source` is given.
Job read_job(std::string_view text, const std::string& source = "");

/// Reads a job file from disk; "-" is not a file here.
Job load_job(const std::string& path);

}  // namespace qw
