#include "quenchworks/nitride.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace nt = qw::nitride;
using nt::Layer;

TEST_CASE("the nitriding potential of dissociated ammonia") {
    // a third split: NH3 2/4, H2 1.5/4 of the gas
    double kn = nt::potential(1.0 / 3);
    CHECK_THAT(kn, WithinRel((2.0 / 4) / std::pow(1.5 / 4, 1.5), 1e-12));
    // more dissociation, less potential
    CHECK(nt::potential(0.6) < kn);
    CHECK_THAT(nt::dissociation_for(kn), WithinAbs(1.0 / 3, 1e-9));
    CHECK_THROWS_AS(nt::potential(0), qw::InputError);
    CHECK_THROWS_AS(nt::potential(1), qw::InputError);
    CHECK_THROWS_AS(nt::dissociation_for(0), qw::InputError);
}

TEST_CASE("Lehrer's diagram") {
    // at 570 C gamma prime forms over about 0.3 and epsilon over about 2
    CHECK_THAT(nt::gamma_prime_boundary(570), WithinRel(0.29, 0.05));
    CHECK_THAT(nt::epsilon_boundary(570), WithinRel(2.1, 0.05));
    // a cooler furnace needs a higher potential for each
    CHECK(nt::gamma_prime_boundary(500) > nt::gamma_prime_boundary(570));
    CHECK(nt::layer(525, 0.1) == Layer::alpha);
    CHECK(nt::layer(525, 1.0) == Layer::gamma_prime);
    CHECK(nt::layer(525, 10) == Layer::epsilon);
    CHECK(nt::label(Layer::gamma_prime) == "gamma prime Fe4N");
}

TEST_CASE("a nitrided case on 4140 and on Nitralloy") {
    qw::Composition k = qw::grade("4140").nominal();
    nt::Result r = nt::run(k, 525, 24 * 3600, 3, 300);
    CHECK_THAT(r.diffusion, WithinAbs(0.00045, 0.00002));
    CHECK(r.compound > 5e-6);
    CHECK(r.compound < 30e-6);
    CHECK(r.surface == Layer::gamma_prime);
    CHECK_THAT(r.surface_hv, WithinAbs(300 + 300 * 0.95 + 200 * 0.20, 1e-9));
    // twice as long, the zone is root two deeper
    CHECK_THAT(nt::run(k, 525, 48 * 3600, 3, 300).diffusion / r.diffusion,
               WithinRel(std::sqrt(2.0), 1e-9));
    // aluminium makes the hardest case and the shallowest
    nt::Result al = nt::run(qw::grade("135M").nominal(), 525, 24 * 3600, 3, 300);
    CHECK(al.surface_hv == 1100);
    CHECK(al.diffusion < r.diffusion);
    // under the gamma prime boundary there is no compound layer
    CHECK(nt::run(k, 525, 24 * 3600, 0.1, 300).compound == 0);
}

TEST_CASE("the hardness through a nitrided case") {
    nt::Result r = nt::run(qw::grade("4140").nominal(), 525, 24 * 3600, 3, 300);
    CHECK(r.hv_at(0) == r.surface_hv);
    CHECK_THAT(r.hv_at(r.diffusion), WithinAbs(r.core_hv + 50, 1e-6));
    CHECK(r.hv_at(r.diffusion / 2) > r.hv_at(r.diffusion));
    CHECK(r.hv_at(5 * r.diffusion) < r.core_hv + 1);
    CHECK_THROWS_AS(nt::run(qw::grade("4140").nominal(), 700, 3600, 3, 300), qw::InputError);
    CHECK_THROWS_AS(nt::run(qw::grade("4140").nominal(), 525, 0, 3, 300), qw::InputError);
    CHECK_THROWS_AS(nt::run(qw::grade("4140").nominal(), 525, 3600, 0, 300), qw::InputError);
}
