#pragma once

#include <optional>
#include <string>
#include <vector>

#include "quenchworks/composition.hpp"

namespace qw::tempering {

/// The constant of Hollomon and Jaffe's parameter that the hardness model is fitted with.
inline constexpr double constant = 20;

/// Hollomon and Jaffe's tempering parameter, T (C + log10 t), with T in kelvin and t in hours: a
/// temper at one temperature and time softens a steel as much as any other with the same value.
double parameter(double celsius, double seconds, double c = constant);

/// Grange and Baughman's constant for a carbon content, 21.3 - 5.8 C, for those who prefer it to
/// the usual 20.
double grange_baughman(double carbon);

/// The seconds at a temperature that give a parameter.
double time_for(double p, double celsius, double c = constant);

/// The temperature, degrees Celsius, at which a time gives a parameter.
double temperature_for(double p, double seconds, double c = constant);

/// One temper: its temperature and time at temperature.
struct Step {
    double celsius;
    double seconds;
};

/// The parameter of several tempers one after another: each earlier temper is turned into the time
/// at the next one's temperature that softens as much, and added to it. Two tempers at the same
/// temperature are the same as one twice as long.
double combined(const std::vector<Step>& steps, double c = constant);

/// The Vickers hardness a fully martensitic structure of a composition tempers to at a parameter.
/// Carbon sets a base curve that falls from the martensite hardness at a parameter of 9000 to
/// near annealed at 20000; manganese, silicon, chromium, molybdenum and vanadium each add hardness
/// that grows with the parameter, which is how they resist softening and, for the last two, bring
/// secondary hardening. The increments follow the trend of Grange, Hribal and Porter's (1977)
/// tables.
double martensite_tempered(const Composition& k, double p);

/// The hardness a structure quenched to `as_quenched` HV tempers to. The part of its hardness
/// above an annealed structure's that is martensite softens as martensite does; the rest does not
/// soften. Never harder than it was as quenched.
double tempered(const Composition& k, double as_quenched, double p);

/// The parameter at which a structure tempers down to a hardness; empty when no temper between
/// 9000 and 20000 brings it there.
std::optional<double> parameter_for(const Composition& k, double as_quenched, double hv);

/// The Vickers hardness of the steel annealed, which tempering never goes below.
double annealed(const Composition& k);

/// Watanabe's J factor, (Mn + Si)(P + Sn) x 10000 with the elements in percent: a low alloy steel
/// held or cooled slowly between 375 and 575 C loses toughness the more its J factor passes 150.
/// The program has no tin in an analysis, so it reads phosphorus alone.
double j_factor(const Composition& k);

/// What wants care in a run of tempers of a steel: a temper too cold to do anything, one hot
/// enough to make austenite again, one in the window where tempered martensite turns brittle, and
/// one in the temper embrittlement range for a steel whose J factor says it is prone. Each is a
/// plain sentence; nothing is said of a temper that wants no care.
std::vector<std::string> cautions(const Composition& k, const std::vector<Step>& steps);

/// The window, degrees Celsius, where tempered martensite embrittlement sets in.
inline constexpr double brittle_low = 250;
inline constexpr double brittle_high = 400;

/// The range, degrees Celsius, of temper embrittlement.
inline constexpr double temper_brittle_low = 375;
inline constexpr double temper_brittle_high = 575;

}  // namespace qw::tempering
