#include "quenchworks/distortion.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
namespace ds = qw::distortion;
using qw::Composition;

TEST_CASE("the risk of quench cracking") {
    Composition nickel = qw::grade("4340").nominal();
    // a steel that hardens through in oil, quenched in brine
    ds::Cracking brine = ds::cracking(nickel, 2.0, 300, 0.17, 0.04);
    CHECK(brine.risk == ds::Risk::high);
    CHECK(brine.reason == "a water quench of a steel that hardens through in oil");
    // the same in a brisk polymer is moderate, and in still oil low
    CHECK(ds::cracking(nickel, 0.75, 300, 0.17, 0.04).risk == ds::Risk::moderate);
    ds::Cracking oil = ds::cracking(nickel, 0.27, 300, 0.17, 0.04);
    CHECK(oil.risk == ds::Risk::low);
    CHECK(oil.reason.empty());
    // high carbon in water cracks whatever its hardenability
    CHECK(ds::cracking(qw::grade("1095").nominal(), 1.25, 230, 0.02, 0.05).reason ==
          "a water quench of 0.97% carbon");
    // a late Ms in oil is moderate
    CHECK(ds::cracking(qw::grade("52100").nominal(), 0.45, 97, 0.09, 0.012).reason ==
          "martensite that starts late, at 97 C");
    // a low carbon steel in water is safe
    CHECK(ds::cracking(Composition::parse("0.20C 0.8Mn"), 1.0, 420, 0.02, 0.03).risk ==
          ds::Risk::low);
    CHECK(ds::label(ds::Risk::moderate) == "moderate");
    CHECK_THROWS_AS(ds::cracking(nickel, 1, 300, 0.1, 0), qw::InputError);
}

TEST_CASE("Lement's specific volumes") {
    CHECK_THAT(ds::martensite_volume(0.4), WithinAbs(0.12814, 1e-12));
    CHECK(ds::martensite_volume(0.4) > ds::annealed_volume(0.4));
    CHECK(ds::austenite_volume(0.4) < ds::annealed_volume(0.4));
}

TEST_CASE("growth on hardening and what a temper gives back") {
    // all martensite at 0.4% carbon: (0.00265 - 0.00087) x 0.4 / 0.127428 / 3
    double full = ds::growth(0.4, 1, 0);
    CHECK_THAT(full, WithinRel(0.4 * 0.00178 / (0.12708 + 0.000348) / 3, 1e-9));
    CHECK(full > 0.0015);
    // retained austenite shrinks against annealed, so it takes some growth away
    CHECK(ds::growth(0.4, 0.8, 0.2) < full);
    CHECK(ds::growth(0.4, 0, 0) == 0);
    // a temper takes the martensite's growth back, all of it by 18000
    CHECK(ds::growth(0.4, 1, 0, 13000) < full);
    CHECK_THAT(ds::growth(0.4, 1, 0, 19000), WithinAbs(0, 1e-15));
    CHECK_THROWS_AS(ds::growth(0.4, 0.8, 0.4), qw::InputError);
    CHECK_THROWS_AS(ds::growth(0.4, -0.1, 0), qw::InputError);
}
