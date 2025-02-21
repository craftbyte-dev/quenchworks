#include "quenchworks/cooling.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/error.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace c = qw::cooling;

TEST_CASE("the properties of steel hot and cold") {
    CHECK_THAT(c::conductivity(20), WithinAbs(44.55, 1e-12));
    CHECK_THAT(c::conductivity(800), WithinAbs(27, 1e-12));
    CHECK(c::conductivity(1000) == 25);
    CHECK_THAT(c::heat_capacity(20), WithinAbs(7850 * 475, 1e-6));
    CHECK(c::heat_capacity(900) == 7850 * 650);
    CHECK(c::label(c::Shape::plate) == "plate");
}

TEST_CASE("a thin plate in a gentle quench cools as one lump") {
    // a 2 mm plate in air: Biot is tiny, so the centre and faces cool together, and the time to
    // fall from 850 to 500 is the lumped one, rho c t / 2h ln(...) with c held at 650
    double h = 30;
    c::Run run = c::cool(c::Shape::plate, 0.002, h, 850, 25, 500, 11);
    double centre = run.time_to(run.centre(), 500);
    double face = run.time_to(run.surface(), 500);
    CHECK_THAT(face, WithinRel(centre, 0.001));
    // the lumped time with the heat capacity varying is bracketed by the two ends of it
    double fast = 7850 * 470 * 0.001 / h * std::log(825.0 / 475.0);
    double slow = 7850 * 650 * 0.001 / h * std::log(825.0 / 475.0);
    CHECK(centre > fast);
    CHECK(centre < slow);
}

TEST_CASE("the surface leads the centre and both fall without turning back") {
    c::Run run = c::cool(c::Shape::round, 0.050, 2000, 850, 25);
    for (std::size_t m = 1; m < run.times.size(); ++m) {
        CHECK(run.times[m] > run.times[m - 1]);
        CHECK(run.temps[m][run.surface()] <= run.temps[m - 1][run.surface()] + 1e-9);
        CHECK(run.temps[m][run.centre()] <= run.temps[m - 1][run.centre()] + 1e-9);
        CHECK(run.temps[m][run.surface()] <= run.temps[m][run.centre()] + 1e-9);
    }
    CHECK(run.time_to(run.surface(), 700) < run.time_to(run.centre(), 700));
    CHECK(run.rate_at(run.surface(), 700) > run.rate_at(run.centre(), 700));
    CHECK(run.temps.back()[run.centre()] <= 100);
}

TEST_CASE("a bigger bar and a slower quench both cool its centre slower") {
    double small = c::cool(c::Shape::round, 0.025, 2000, 850, 25).rate_at(0, 700);
    double big = c::cool(c::Shape::round, 0.075, 2000, 850, 25).rate_at(0, 700);
    double oil = c::cool(c::Shape::round, 0.025, 700, 850, 60).rate_at(0, 700);
    CHECK(big < small / 3);
    CHECK(oil < small);
    // a round bar cools faster than a plate as thick as it is wide, having more surface
    double plate = c::cool(c::Shape::plate, 0.025, 2000, 850, 25).rate_at(0, 700);
    CHECK(plate < small);
}

TEST_CASE("readings off a run") {
    c::Run run = c::cool(c::Shape::round, 0.030, 1500, 860, 40, 150);
    CHECK(run.node_at(0) == 0);
    CHECK(run.node_at(1) == run.surface());
    CHECK(run.node_at(0.5) == 20);
    CHECK(run.node_at(2) == run.surface());
    CHECK(run.time_to(0, 900) == 0);
    CHECK(run.time_to(0, 20) < 0);
    CHECK(run.rate_at(0, 20) == 0);
    double t85 = run.t85(run.centre());
    CHECK(t85 > 0);
    CHECK_THAT(t85, WithinAbs(run.time_to(0, 500) - run.time_to(0, 800), 1e-12));
    double when = run.time_to(0, 600);
    CHECK_THAT(run.temperature(0, when), WithinAbs(600, 0.5));
    CHECK(run.temperature(0, -1) == 860);
    CHECK(run.temperature(0, 1e9) == run.temps.back()[0]);
    c::Run hot = c::cool(c::Shape::round, 0.030, 1500, 860, 40, 600);
    CHECK(hot.t85(0) < 0);
}

TEST_CASE("a quench that cannot be run") {
    CHECK_THROWS_AS(c::cool(c::Shape::round, 0, 1000, 850, 25), qw::InputError);
    CHECK_THROWS_AS(c::cool(c::Shape::round, 0.02, 0, 850, 25), qw::InputError);
    CHECK_THROWS_AS(c::cool(c::Shape::round, 0.02, 1000, 80, 25), qw::InputError);
    CHECK_THROWS_AS(c::cool(c::Shape::round, 0.02, 1000, 850, 120), qw::InputError);
    CHECK_THROWS_AS(c::cool(c::Shape::round, 0.02, 1000, 850, 25, 100, 3), qw::InputError);
}
