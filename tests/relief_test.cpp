#include "quenchworks/relief.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace rl = qw::relief;
using qw::Composition;

TEST_CASE("Larson and Miller's parameter and the stress it leaves") {
    CHECK_THAT(rl::larson_miller(620, 3600), WithinAbs(893.15 * 20, 1e-9));
    CHECK_THAT(rl::remaining(16800), WithinAbs(0.5, 1e-12));
    CHECK(rl::remaining(19000) < 0.03);
    CHECK(rl::remaining(14000) > 0.97);
    // a longer or hotter hold leaves less
    CHECK(rl::remaining(rl::larson_miller(620, 7200)) <
          rl::remaining(rl::larson_miller(620, 3600)));
    CHECK_THROWS_AS(rl::larson_miller(620, 0), qw::InputError);
}

TEST_CASE("the range each kind of steel is relieved in") {
    CHECK(rl::range(Composition::parse("0.20C 1.2Mn")).low == 595);
    CHECK(rl::range(qw::grade("4140").nominal()).low == 650);
    CHECK(rl::range(Composition::parse("0.12C 0.5Mn 2.25Cr 1.0Mo")).high == 760);
}

TEST_CASE("the hold and the rates the codes allow") {
    CHECK(rl::hold(0.010) == 3600);
    CHECK(rl::hold(0.050) == 7200);
    CHECK_THAT(rl::rate_limit(0.025), WithinRel(222.0 / 3600, 1e-12));
    CHECK_THAT(rl::rate_limit(0.050), WithinRel(111.0 / 3600, 1e-12));
    CHECK_THAT(rl::rate_limit(0.5), WithinRel(55.0 / 3600, 1e-12));
    CHECK_THAT(rl::rate_limit(0.005), WithinRel(222.0 / 3600, 1e-12));
    CHECK_THROWS_AS(rl::hold(0), qw::InputError);
    CHECK_THROWS_AS(rl::rate_limit(-1), qw::InputError);
}
