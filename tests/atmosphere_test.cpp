#include "quenchworks/atmosphere.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/error.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace at = qw::atmosphere;

TEST_CASE("water vapour at a dew point") {
    CHECK_THAT(at::water_vapour(0), WithinRel(6.1121 / 1013.25, 1e-9));
    CHECK_THAT(at::water_vapour(20), WithinRel(23.39 / 1013.25, 0.002));
    CHECK_THAT(at::water_vapour(-10), WithinRel(2.60 / 1013.25, 0.005));
    CHECK(at::water_vapour(-20) < at::water_vapour(-10));
    CHECK_THROWS_AS(at::water_vapour(-90), qw::InputError);
}

TEST_CASE("Gunnarson's carbon and activity") {
    // at 925 C, 0.80% carbon sits a little over half way to saturation
    double a = at::activity_of(925, 0.80);
    CHECK_THAT(a, WithinAbs(0.80 * std::pow(10.0, 2300 / 1198.15 - 2.21 + 0.12), 1e-12));
    CHECK(a > 0.5);
    CHECK(a < 0.6);
    CHECK_THAT(at::carbon_at(925, a), WithinAbs(0.80, 1e-9));
    // austenite saturates at an activity of one, near 1.26% carbon at 925 C
    double saturated = at::carbon_at(925, 1);
    CHECK(saturated > 1.2);
    CHECK(saturated < 1.32);
    CHECK(at::carbon_at(925, 3) == saturated);
    CHECK(at::carbon_at(950, 1) > saturated);
    CHECK_THROWS_AS(at::carbon_at(925, 0), qw::InputError);
    CHECK_THROWS_AS(at::activity_of(925, 0), qw::InputError);
    CHECK_THROWS_AS(at::carbon_at(600, 0.5), qw::InputError);
}

TEST_CASE("an endothermic gas's potential by its dew point") {
    // dew point 0 C at 925 C in endothermic gas is the familiar 0.8% carbon
    double c = at::carbon_at(925, at::activity_from_dew_point(925, 0));
    CHECK(c > 0.75);
    CHECK(c < 0.88);
    // a drier gas carburizes more
    double dry = at::carbon_at(925, at::activity_from_dew_point(925, -5));
    CHECK(dry > c);
    // the dew point for a potential comes back to it
    double dew = at::dew_point_for(925, 0.9);
    CHECK_THAT(at::carbon_at(925, at::activity_from_dew_point(925, dew)), WithinAbs(0.9, 1e-6));
    CHECK_THROWS_AS(at::dew_point_for(925, 1.5), qw::ProcessError);
    CHECK_THROWS_AS(at::activity_from_dew_point(925, 0, {0.6, 0.6}), qw::InputError);
}

TEST_CASE("the potential by CO2 and by an oxygen probe") {
    // the two routes agree when the CO2 is what the shift gives at the dew point
    double h2o = at::water_vapour(0);
    double co2 = std::pow(10.0, 2073 / 1198.15 - 2.029) * 0.20 * h2o / 0.40;
    CHECK_THAT(at::activity_from_co2(925, 0.20, co2),
               WithinRel(at::activity_from_dew_point(925, 0), 1e-12));
    // a higher probe reading means less oxygen, so more carbon
    double low = at::carbon_at(925, at::activity_from_probe(925, 1120));
    double high = at::carbon_at(925, at::activity_from_probe(925, 1160));
    CHECK(high > low);
    CHECK(low > 0.5);
    CHECK_THROWS_AS(at::activity_from_probe(925, 500), qw::InputError);
    CHECK_THROWS_AS(at::activity_from_co2(925, 0.2, 0), qw::InputError);
}

TEST_CASE("carriers and the probe reading for an activity") {
    CHECK(at::carrier("endo").co == 0.20);
    CHECK_THAT(at::carrier("methanol").h2, WithinAbs(2.0 / 3, 1e-12));
    CHECK(at::carrier("NM40").h2 == 0.40);
    CHECK_THROWS_AS(at::carrier("argon"), qw::InputError);
    // the probe reading that gives an activity comes back to it
    double a = at::activity_from_dew_point(925, 0);
    double mv = at::probe_for(925, a);
    CHECK(mv > 1050);
    CHECK(mv < 1250);
    CHECK_THAT(at::activity_from_probe(925, mv), WithinRel(a, 1e-9));
    // a richer carrier holds more carbon at the same dew point
    double endo = at::activity_from_dew_point(925, 0);
    double methanol = at::activity_from_dew_point(925, 0, at::carrier("methanol"));
    CHECK(methanol > endo);
    CHECK_THROWS_AS(at::probe_for(925, 0), qw::InputError);
}
