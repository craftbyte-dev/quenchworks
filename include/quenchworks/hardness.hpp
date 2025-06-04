#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace qw::hardness {

/// The hardness scales a heat treater reads and writes: Rockwell C, A and B, Vickers, and Brinell
/// with a tungsten carbide ball under 3000 kgf.
enum class Scale { hrc, hv, hb, hra, hrb };

/// A reading on a scale.
struct Reading {
    double value;
    Scale scale;
};

/// The scale's name as written after a number, as "HRC".
std::string_view name(Scale s);

/// The scale a name means: HRC, HV with or without its load as HV10, HB or HBW, HRA, HRB; empty
/// when it is none of them.
std::optional<Scale> scale(std::string_view name);

/// Reads "45 HRC", "45HRC", "HRC 45" or "520 HV10". Throws InputError when it is not a reading or
/// lies off its scale.
Reading parse(std::string_view text);

/// The least and most a scale is read over for steel by the ASTM E140 tables.
double least(Scale s);
double most(Scale s);

/// The Vickers hardness a reading converts to, by interpolating the E140 tables between their
/// rows. Throws InputError for a reading off its scale.
double to_vickers(const Reading& r);

/// A Vickers hardness on another scale; empty when the scale does not reach it, as HRC under 20
/// or HRB over 100.
std::optional<double> from_vickers(double hv, Scale s);

/// A reading on another scale, empty when the scale does not reach it.
std::optional<double> convert(const Reading& r, Scale to);

/// The tensile strength a hardness stands for, in pascals, by the rule of thumb Rm = 3.3 HV MPa
/// that holds for quenched and tempered steels from 200 to 650 HV.
double tensile(double hv);

/// The reading written for people to the places its scale is read to, as "45.0 HRC".
std::string str(double value, Scale s);

/// A Vickers hardness as a Rockwell C figure to a tenth, or `below` when it is under the scale.
std::string hrc_text(double hv, std::string_view below = "<20");

/// How deep a Rockwell indenter goes for a reading, metres: two micrometres a point under 100 on
/// the C and A scales, under 130 on the B scale. Throws InputError for a Vickers or Brinell
/// reading.
double rockwell_depth(const Reading& r);

/// The thinnest piece a reading is good on, metres: ten times the indentation's depth for
/// Rockwell, and one and a half diagonals for Vickers under a load in kgf.
double least_thickness(const Reading& r, double load_kgf = 10);

/// What a Rockwell C or A reading on a convex cylinder of a diameter, metres, is to be raised by
/// to stand for a flat piece: 0.006 (100 - H)^2 / d with d in millimetres, the form of the ASTM E18
/// and ISO 6508 correction tables.
double cylinder_correction(const Reading& r, double diameter);

/// The diagonal of a Vickers indentation, metres, for a hardness under a load in kgf:
/// sqrt(1.8544 F / HV) mm.
double vickers_diagonal(double hv, double load_kgf);

}  // namespace qw::hardness
