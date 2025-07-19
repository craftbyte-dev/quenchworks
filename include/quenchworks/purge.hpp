#pragma once

namespace qw::purge {

/// The seconds a flow of inert gas takes to dilute what a well mixed chamber holds from one share
/// to another: the share falls as exp(-Q t / V), so t = V / Q ln(from / to). Throws InputError for
/// a chamber or flow of nothing, or shares that do not fall.
double time_to(double volume, double flow, double from, double to);

/// How many times the chamber's volume the gas puts through in that time.
double volume_changes(double volume, double flow, double seconds);

/// The furnace temperature, degrees Celsius, below which a flammable atmosphere such as
/// endothermic gas must not be let in, lest it gather unburned: 760 C, the 1400 F of NFPA 86.
inline constexpr double safe_for_flammable = 760;

/// The volume changes an hour a sealed quench furnace's carrier gas is usually run at.
inline constexpr double changes_an_hour = 5;

}  // namespace qw::purge
