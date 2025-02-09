#pragma once

#include "quenchworks/composition.hpp"

namespace qw {

/// The temperatures at which a steel changes, in degrees Celsius, from its composition.
struct Critical {
    /// Where austenite starts to form on heating, by Andrews (1965).
    double ac1;
    /// Where the last ferrite goes into austenite on heating, by Andrews (1965).
    double ac3;
    /// Where the last cementite dissolves in a steel over the eutectoid carbon; the same as Ac1
    /// in one under it.
    double acm;
    /// The carbon at which ferrite and cementite give way to austenite together, percent.
    double eutectoid;
    /// Whether the steel holds more carbon than its eutectoid.
    bool hypereutectoid;
    /// Where martensite starts on quenching, by Andrews's linear formula.
    double ms;
    /// Where it is all but finished: 90% martensite by Koistinen and Marburger.
    double mf;
    /// Where bainite starts, by Steven and Haynes (1956).
    double bs;

    /// The lowest the steel is austenitized for hardening: 25 degrees over Ac3 when it is under
    /// the eutectoid, or 30 over Ac1 when over it, where some cementite is left undissolved on
    /// purpose. Rounded up to 5 degrees.
    double austenitize_low() const;
    /// The highest, 30 degrees on from the lowest, past which grains grow for nothing.
    double austenitize_high() const;
};

/// The critical temperatures of a composition.
Critical critical(const Composition& k);

}  // namespace qw
