#include "quenchworks/purge.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/error.hpp"

using Catch::Matchers::WithinRel;
namespace pg = qw::purge;

TEST_CASE("diluting the air out of a chamber") {
    // 2 m3 at 20 m3/h: from 21% to 1% oxygen takes ln 21 tenths of an hour
    double t = pg::time_to(2, 20.0 / 3600, 0.21, 0.01);
    CHECK_THAT(t, WithinRel(360 * std::log(21.0), 1e-12));
    // which is about three volume changes
    CHECK_THAT(pg::volume_changes(2, 20.0 / 3600, t), WithinRel(std::log(21.0), 1e-12));
    // a bigger flow is quicker
    CHECK(pg::time_to(2, 40.0 / 3600, 0.21, 0.01) < t);
    CHECK_THROWS_AS(pg::time_to(0, 1, 0.21, 0.01), qw::InputError);
    CHECK_THROWS_AS(pg::time_to(2, 1, 0.01, 0.21), qw::InputError);
    CHECK_THROWS_AS(pg::volume_changes(0, 1, 10), qw::InputError);
    CHECK(pg::safe_for_flammable == 760);
}
