#include "quenchworks/cooling.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/error.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace c = qw::cooling;

namespace {

// the coefficient a Grossmann severity per inch stands for, H = h / 2k with k = 25 W/mK
double qw_h(double severity) {
    return 2 * 25 * severity / 0.0254;
}

}  // namespace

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

TEST_CASE("the end quench cools fastest at the end and slower all the way along") {
    const c::EndQuench& e = c::standard_end_quench();
    REQUIRE(e.distances.size() == 201);
    CHECK_THAT(e.distances[20], WithinAbs(0.010, 1e-12));
    for (std::size_t i = 4; i < 160; ++i) {
        INFO(e.distances[i]);
        CHECK(e.rates[i] > 0);
        CHECK(e.rates[i] < e.rates[i - 1]);
    }
    // a stronger jet cools the end faster, and matters little far along
    c::EndQuench strong = c::end_quench(50000);
    CHECK(strong.rates[3] > 2 * e.rates[3]);
    CHECK_THAT(strong.rates[150], WithinRel(e.rates[150], 0.15));
}

TEST_CASE("a cooling rate's place on the Jominy bar") {
    const c::EndQuench& e = c::standard_end_quench();
    CHECK_THAT(c::equivalent_distance(e.rates[20]), WithinAbs(0.010, 1e-9));
    CHECK_THAT(c::equivalent_distance(e.rates[50]), WithinAbs(0.025, 1e-9));
    double between = std::sqrt(e.rates[20] * e.rates[21]);
    double d = c::equivalent_distance(between);
    CHECK(d > 0.010);
    CHECK(d < 0.0105);
    CHECK(c::equivalent_distance(1e5) == 0.0015);
    CHECK(c::equivalent_distance(0.01) == 0.080);
    double last = 0;
    for (double rate = 500; rate > 1.5; rate *= 0.8) {
        double here = c::equivalent_distance(rate);
        CHECK(here >= last);
        last = here;
    }
}

TEST_CASE("Lamont's benchmarks: a 25 mm bar's centre in water and in oil") {
    // the charts put the centre of a 1 in bar near 9 to 13 mm in water and 16 to 20 mm in oil
    c::Run water = c::cool(c::Shape::round, 0.025, qw_h(1.0), 850, 25);
    c::Run oil = c::cool(c::Shape::round, 0.025, qw_h(0.35), 850, 60);
    double jw = c::equivalent_distance(water.rate_at(0, 700));
    double jo = c::equivalent_distance(oil.rate_at(0, 700));
    CHECK(jw > 0.008);
    CHECK(jw < 0.013);
    CHECK(jo > 0.015);
    CHECK(jo < 0.021);
}

TEST_CASE("a part carried through the air for a while") {
    c::Run run = c::cool_for(c::Shape::round, 0.010, 30, 850, 25, 20);
    CHECK_THAT(run.times.back(), WithinAbs(20, 1e-9));
    CHECK(run.temps.back()[run.surface()] < 850);
    CHECK(run.temps.back()[run.surface()] > 750);
    // a longer transfer leaves it cooler
    c::Run longer = c::cool_for(c::Shape::round, 0.010, 30, 850, 25, 60);
    CHECK(longer.temps.back()[longer.surface()] < run.temps.back()[run.surface()]);
    CHECK_THROWS_AS(c::cool_for(c::Shape::round, 0.010, 30, 850, 25, 0), qw::InputError);
    CHECK_THROWS_AS(c::cool_for(c::Shape::round, 0.010, 30, 20, 25, 5), qw::InputError);
}

TEST_CASE("shapes by name") {
    CHECK(c::shape_named("Round") == c::Shape::round);
    CHECK(c::shape_named(" bar ") == c::Shape::round);
    CHECK(c::shape_named("slab") == c::Shape::plate);
    CHECK_FALSE(c::shape_named("ring").has_value());
}

TEST_CASE("a quench's coefficient from a measured cooling") {
    // cool a probe at a known coefficient, then find it again from the time it took
    double h = 1800;
    c::Run run = c::cool(c::Shape::round, 0.0125, h, 850, 40, 200);
    double took = run.time_to(0, 300) - run.time_to(0, 700);
    double found = c::fit_coefficient(c::Shape::round, 0.0125, 850, 40, 700, 300, took);
    CHECK_THAT(found, WithinRel(h, 0.01));
    // read at the surface instead
    double surface = run.time_to(run.surface(), 300) - run.time_to(run.surface(), 700);
    CHECK_THAT(c::fit_coefficient(c::Shape::round, 0.0125, 850, 40, 700, 300, surface, 1),
               WithinRel(h, 0.02));
    CHECK_THROWS_AS(c::fit_coefficient(c::Shape::round, 0.0125, 850, 40, 300, 700, 5),
                    qw::InputError);
    CHECK_THROWS_AS(c::fit_coefficient(c::Shape::round, 0.0125, 850, 40, 700, 300, 1e-4),
                    qw::ProcessError);
}

TEST_CASE("a measured cooling curve read") {
    // a straight fall of 100 degrees a second with a quicker stretch through 600
    std::vector<double> t{0, 1, 2, 2.5, 3, 4, 5, 6};
    std::vector<double> T{850, 750, 650, 550, 500, 400, 300, 200};
    c::Measured m = c::read_curve(t, T, 700, 300);
    CHECK_THAT(m.from_time, WithinAbs(1.5, 1e-12));
    CHECK_THAT(m.to_time, WithinAbs(5, 1e-12));
    CHECK_THAT(m.fastest, WithinAbs(200, 1e-12));
    CHECK_THAT(m.fastest_at, WithinAbs(600, 1e-12));
    CHECK_THROWS_AS(c::read_curve({0, 1}, {850, 700}, 700, 300), qw::InputError);
    CHECK_THROWS_AS(c::read_curve({0, 1, 1}, {850, 700, 600}, 700, 300), qw::InputError);
    CHECK_THROWS_AS(c::read_curve({0, 1, 2}, {850, 700, 600}, 700, 300), qw::InputError);
}
