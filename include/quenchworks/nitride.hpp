#pragma once

#include <string_view>
#include <vector>

#include "quenchworks/composition.hpp"

namespace qw::nitride {

/// The nitriding potential, KN = p(NH3) / p(H2)^1.5 in atm^-1/2, of ammonia that has dissociated
/// by a share `dissociation` in the furnace: each mole that splits gives half a mole of nitrogen
/// and a mole and a half of hydrogen.
double potential(double dissociation);

/// The dissociation that gives a nitriding potential.
double dissociation_for(double kn);

/// What forms at the surface at a temperature and potential, by Lehrer's diagram: nitrogen in
/// ferrite alone, the gamma prime nitride Fe4N, or the epsilon nitride Fe2-3N over it.
enum class Layer { alpha, gamma_prime, epsilon };

std::string_view label(Layer l);

/// The potentials of Lehrer's two boundaries at a temperature, degrees Celsius: where gamma prime
/// first forms, and where epsilon does.
double gamma_prime_boundary(double celsius);
double epsilon_boundary(double celsius);

Layer layer(double celsius, double kn);

/// What a nitriding cycle leaves.
struct Result {
    double kn;
    Layer surface;
    /// The compound layer, metres; none when only nitrogen in ferrite forms.
    double compound;
    /// The diffusion zone, to where the hardness comes within 50 HV of the core, metres.
    double diffusion;
    /// The hardness at the surface under the compound layer, and of the core, HV.
    double surface_hv;
    double core_hv;

    /// The hardness at a depth, falling from the surface to the core over the diffusion zone as
    /// the complementary error function does.
    double hv_at(double depth) const;
};

/// Nitrides a steel tempered to `core_hv` for `seconds` at `celsius` at a potential `kn`. The
/// diffusion zone grows as the root of the time, x = A f sqrt(t) exp(-Q / 2RT) with Q 160 kJ/mol,
/// the nitride formers slowing it by f = 1 / sqrt(1 + 1.2 Cr + 4 Al + Mo + 2 V); A is fitted to
/// 0.45 mm on 4140 after 24 h at 525 C. The compound layer grows as the root of the time too, by
/// how far the potential stands over the gamma prime boundary. The surface hardness comes from the
/// nitride formers, 300 + 300 Cr + 700 Al + 200 Mo + 300 V HV, held at 1100.
Result run(const Composition& k, double celsius, double seconds, double kn, double core_hv);

}  // namespace qw::nitride
