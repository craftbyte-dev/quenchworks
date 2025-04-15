#include "quenchworks/nitride.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "quenchworks/error.hpp"
#include "quenchworks/text.hpp"
#include "quenchworks/units.hpp"

namespace qw::nitride {
namespace {

using E = Element;

constexpr double activation = 160000;
// millimetres a root hour before the Arrhenius term
constexpr double growth = 24200;
// micrometres of compound layer a root hour, at a potential ten times the gamma prime boundary
constexpr double compound_growth = 4;

}  // namespace

double potential(double d) {
    if (!(d > 0 && d < 1)) {
        throw InputError("a dissociation lies between none and all of the ammonia");
    }
    double total = 1 + d;
    double nh3 = (1 - d) / total;
    double h2 = 1.5 * d / total;
    return nh3 / std::pow(h2, 1.5);
}

double dissociation_for(double kn) {
    if (!(kn > 0)) {
        throw InputError("a nitriding potential is more than nothing");
    }
    double lo = 1e-6;
    double hi = 1 - 1e-9;
    for (int i = 0; i < 100; ++i) {
        double mid = (lo + hi) / 2;
        // the potential falls as more of the ammonia splits
        (potential(mid) > kn ? lo : hi) = mid;
    }
    return (lo + hi) / 2;
}

std::string_view label(Layer l) {
    constexpr std::array<std::string_view, 3> names{"nitrogen in ferrite", "gamma prime Fe4N",
                                                    "epsilon Fe2-3N"};
    return names[static_cast<std::size_t>(l)];
}

double gamma_prime_boundary(double celsius) {
    return std::pow(10.0, 2000 / units::kelvin(celsius) - 2.9);
}

double epsilon_boundary(double celsius) {
    return std::pow(10.0, 2300 / units::kelvin(celsius) - 2.4);
}

Layer layer(double celsius, double kn) {
    if (kn >= epsilon_boundary(celsius)) {
        return Layer::epsilon;
    }
    return kn >= gamma_prime_boundary(celsius) ? Layer::gamma_prime : Layer::alpha;
}

double Result::hv_at(double depth) const {
    if (depth <= 0) {
        return surface_hv;
    }
    // the zone ends where the hardness is within 50 HV of the core, so the error function's
    // argument there is the one at which erfc falls to 50 over the whole drop
    double drop = std::max(surface_hv - core_hv, 1.0);
    double target = std::min(50 / drop, 1.0);
    double lo = 0;
    double hi = 6;
    for (int i = 0; i < 60; ++i) {
        double mid = (lo + hi) / 2;
        (std::erfc(mid) > target ? lo : hi) = mid;
    }
    double z = (lo + hi) / 2;
    return core_hv + drop * std::erfc(z * depth / std::max(diffusion, 1e-9));
}

Result run(const Composition& k, double celsius, double seconds, double kn, double core_hv) {
    if (!(celsius >= 450 && celsius <= 600)) {
        throw InputError("gas nitriding runs between 450 and 600 C, not " +
                         text::fixed(celsius, 0) + " C");
    }
    if (!(seconds > 0)) {
        throw InputError("a nitriding cycle lasts some time");
    }
    if (!(kn > 0)) {
        throw InputError("a nitriding potential is more than nothing");
    }
    Result r{};
    r.kn = kn;
    r.surface = layer(celsius, kn);
    double hours = seconds / 3600;
    double slowed = 1 / std::sqrt(1 + 1.2 * k[E::Cr] + 4 * k[E::Al] + k[E::Mo] + 2 * k[E::V]);
    double t = units::kelvin(celsius);
    r.diffusion = growth * slowed * std::sqrt(hours) *
                  std::exp(-activation / (2 * units::gas_constant * t)) / 1000;
    double over = kn / gamma_prime_boundary(celsius);
    r.compound =
        over > 1 ? compound_growth * std::sqrt(hours) * std::min(std::log10(over), 1.5) * 1e-6 : 0;
    r.core_hv = core_hv;
    r.surface_hv =
        std::min(300 + 300 * k[E::Cr] + 700 * k[E::Al] + 200 * k[E::Mo] + 300 * k[E::V], 1100.0);
    r.surface_hv = std::max(r.surface_hv, core_hv);
    return r;
}

}  // namespace qw::nitride
