#include "quenchworks/martensite.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/critical.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"

using Catch::Matchers::WithinAbs;
using qw::Composition;
namespace m = qw::martensite;

TEST_CASE("Koistinen and Marburger") {
    CHECK(m::fraction(300, 310) == 0);
    CHECK(m::fraction(300, 300) == 0);
    CHECK_THAT(m::fraction(300, 200), WithinAbs(1 - std::exp(-1.1), 1e-12));
    CHECK_THAT(m::fraction(300, 20), WithinAbs(0.954, 0.001));
    CHECK_THAT(m::temperature_for(300, 0.9), WithinAbs(300 - std::log(10.0) / 0.011, 1e-9));
    CHECK_THAT(m::fraction(250, m::temperature_for(250, 0.5)), WithinAbs(0.5, 1e-12));
    CHECK_THROWS_AS(m::temperature_for(300, 1), qw::InputError);
    CHECK_THROWS_AS(m::temperature_for(300, -0.1), qw::InputError);
}

TEST_CASE("a steel under its eutectoid dissolves all its carbon above Ac3") {
    Composition k = qw::grade("4140").nominal();
    qw::Critical c = qw::critical(k);
    CHECK(m::dissolved_carbon(k, c.ac3 + 30) == k.carbon());
    CHECK(m::dissolved_carbon(k, c.ac1 - 1) == 0);
    CHECK(m::austenite(k, 850) == k);
}

TEST_CASE("a steel over its eutectoid holds back carbide until Acm") {
    Composition k = qw::grade("52100").nominal();
    qw::Critical c = qw::critical(k);
    double at_ac1 = m::dissolved_carbon(k, c.ac1);
    double mid = m::dissolved_carbon(k, (c.ac1 + c.acm) / 2);
    CHECK_THAT(at_ac1, WithinAbs(c.eutectoid, 1e-12));
    CHECK_THAT(mid, WithinAbs((c.eutectoid + k.carbon()) / 2, 1e-12));
    CHECK(m::dissolved_carbon(k, c.acm + 10) == k.carbon());
    // a hotter austenitize dissolves more carbon, so Ms falls and more austenite is kept
    m::Outcome cool = m::transform(k, 820, 25, 25);
    m::Outcome hot = m::transform(k, 900, 25, 25);
    CHECK(hot.ms < cool.ms);
    CHECK(hot.retained() > cool.retained());
}

TEST_CASE("a cold treatment turns more of the austenite") {
    Composition k = qw::grade("52100").nominal();
    m::Outcome o = m::transform(k, 845, 25, -80);
    CHECK(o.after_cold > o.quenched);
    CHECK_THAT(o.retained_after_cold(), WithinAbs(std::exp(-0.011 * (o.ms + 80)), 1e-12));
    // a cold treatment warmer than the quench does nothing
    m::Outcome warm = m::transform(k, 845, 25, 40);
    CHECK(warm.after_cold == warm.quenched);
    // a steel whose Ms is under room temperature keeps all its austenite at room temperature
    m::Outcome d2 = m::transform(qw::grade("D2").nominal(), 1100, 25, 25);
    CHECK(d2.quenched == 0);
    CHECK(d2.retained() == 1);
    CHECK_THROWS_AS(m::transform(k, 650, 25, 25), qw::ProcessError);
}

TEST_CASE("a part settles at the room's temperature after a warm bath") {
    CHECK(m::settles_at(60) == m::room);
    CHECK(m::settles_at(205) == m::room);
    CHECK(m::settles_at(5) == 5);
}
