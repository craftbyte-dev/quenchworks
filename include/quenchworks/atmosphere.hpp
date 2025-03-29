#pragma once

namespace qw::atmosphere {

/// A carrier gas by the shares of carbon monoxide and hydrogen in it, by volume; endothermic gas
/// cracked from natural gas is 20% CO and 40% H2, the rest nitrogen.
struct Carrier {
    double co = 0.20;
    double h2 = 0.40;
};

/// The pressure of water vapour at a dew point, atmospheres, by Buck's (1981) formula over water,
/// or over ice below 0 C.
double water_vapour(double dew_point);

/// The activity of carbon, against graphite, that a gas of `co` and `co2`, in atmospheres, holds
/// at a temperature by the Boudouard equilibrium C + CO2 = 2 CO.
double activity_from_co2(double celsius, double co, double co2);

/// The activity of carbon in a carrier at a dew point: the water gas shift CO + H2O = CO2 + H2
/// gives its CO2, then the Boudouard equilibrium its activity.
double activity_from_dew_point(double celsius, double dew_point, Carrier gas = {});

/// The activity of carbon an oxygen probe reading stands for, in millivolts against air, by the
/// probe's Nernst law and the equilibrium C + 1/2 O2 = CO.
double activity_from_probe(double celsius, double millivolts, Carrier gas = {});

/// The carbon in plain austenite at an activity and temperature, percent, by Gunnarson's relation
/// log10 a = 2300 / T - 2.21 + 0.15 C + log10 C. An activity of 1 or more saturates it, and the
/// answer is the carbon at saturation.
double carbon_at(double celsius, double activity);

/// The activity of a carbon content in plain austenite, the inverse of carbon_at.
double activity_of(double celsius, double carbon);

/// The dew point that gives a carbon potential in a carrier at a temperature, degrees Celsius.
double dew_point_for(double celsius, double carbon, Carrier gas = {});

}  // namespace qw::atmosphere
