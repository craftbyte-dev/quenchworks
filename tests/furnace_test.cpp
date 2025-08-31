#include "quenchworks/furnace.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/error.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace fu = qw::furnace;
using qw::cooling::Shape;

TEST_CASE("radiation from the walls") {
    // a surface at the walls' own temperature: 4 e sigma T3
    double t = 1118.15;
    CHECK_THAT(fu::radiant(845, 845, 0.8), WithinRel(4 * 0.8 * fu::stefan * t * t * t, 1e-12));
    // a cold part takes in less per degree than a hot one
    CHECK(fu::radiant(20, 845, 0.8) < fu::radiant(600, 845, 0.8));
    CHECK_THROWS_AS(fu::radiant(20, 845, 0), qw::InputError);
    CHECK_THROWS_AS(fu::radiant(20, 845, 1.2), qw::InputError);
}

TEST_CASE("a section comes up to temperature, the surface first") {
    fu::HeatUp h = fu::heat_up(Shape::round, 0.050, 845);
    CHECK(h.surface > 0);
    CHECK(h.centre > h.surface);
    CHECK(h.soak == 7200);
    CHECK(h.total >= h.surface + h.soak);
    CHECK(h.total >= h.centre + 900);
    // a bigger bar takes longer; a hotter, blacker furnace less
    fu::HeatUp big = fu::heat_up(Shape::round, 0.150, 845);
    CHECK(big.centre > 2 * h.centre);
    CHECK(fu::heat_up(Shape::round, 0.050, 845, 20, 0.95).centre < h.centre);
    CHECK(fu::heat_up(Shape::round, 0.050, 845, 20, 0.8, 80).centre < h.centre);
    // a plate as thick as a bar is wide heats slower, having less surface
    CHECK(fu::heat_up(Shape::plate, 0.050, 845).centre > h.centre);
    CHECK_THROWS_AS(fu::heat_up(Shape::round, 0.05, 845, 840), qw::InputError);
    CHECK_THROWS_AS(fu::heat_up(Shape::round, 0.05, 845, 20, 0.8, -1), qw::InputError);
}

TEST_CASE("the mass of a part and the heat it takes") {
    CHECK_THAT(fu::mass(Shape::round, 0.1, 1), WithinRel(7850 * 3.14159265358979 / 400, 1e-12));
    CHECK_THAT(fu::mass(Shape::plate, 0.02, 0.5), WithinAbs(78.5, 1e-9));
    CHECK_THROWS_AS(fu::mass(Shape::plate, 0, 1), qw::InputError);
    // from 20 to 845 C at 470 + 0.25 T, held at 650 above 720 C
    double expected = 470 * 700 + 0.125 * (720 * 720 - 20 * 20) + 650 * 125;
    CHECK_THAT(fu::heat_per_kilogram(20, 845), WithinRel(expected, 1e-6));
    CHECK_THAT(fu::heat_per_kilogram(845, 20), WithinRel(-expected, 1e-6));
    CHECK(fu::heat_per_kilogram(100, 100) == 0);
}

TEST_CASE("a furnace's power sets a heavy load's heat up") {
    CHECK_THAT(fu::power_limited(3.6e8, 100000, 0.6), WithinRel(6000.0, 1e-12));
    // six tenths of the power reaches the work unless said otherwise
    CHECK_THAT(fu::power_limited(3.6e8, 100000), WithinRel(6000.0, 1e-12));
    CHECK(fu::power_limited(3.6e8, 100000, 1.0) < fu::power_limited(3.6e8, 100000));
    CHECK_THROWS_AS(fu::power_limited(1e8, 0), qw::InputError);
    CHECK_THROWS_AS(fu::power_limited(1e8, 1e5, 1.5), qw::InputError);
}

TEST_CASE("the heat up's run is kept to draw") {
    fu::HeatUp h = fu::heat_up(Shape::round, 0.050, 845);
    REQUIRE(h.run.times.size() > 10);
    CHECK(h.run.temps.front()[h.run.centre()] == 20);
    CHECK(h.run.temps.back()[h.run.centre()] >= 835 - 1e-9);
}
