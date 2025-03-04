#include "quenchworks/tempering.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"
#include "quenchworks/hardness.hpp"

using Catch::Matchers::WithinAbs;
using qw::Composition;
namespace t = qw::tempering;

TEST_CASE("Hollomon and Jaffe's parameter") {
    // an hour at 600 C is 873.15 x 20
    CHECK_THAT(t::parameter(600, 3600), WithinAbs(17463, 1e-9));
    CHECK_THAT(t::parameter(600, 36000), WithinAbs(873.15 * 21, 1e-9));
    CHECK_THAT(t::parameter(600, 3600, 18), WithinAbs(873.15 * 18, 1e-9));
    CHECK_THAT(t::grange_baughman(0.4), WithinAbs(18.98, 1e-12));
    CHECK_THROWS_AS(t::parameter(600, 0), qw::InputError);
    CHECK_THROWS_AS(t::parameter(-10, 3600), qw::InputError);
}

TEST_CASE("equivalent tempers") {
    double p = t::parameter(550, 7200);
    CHECK_THAT(t::time_for(p, 550), WithinAbs(7200, 1e-6));
    CHECK_THAT(t::temperature_for(p, 7200), WithinAbs(550, 1e-9));
    // hotter is quicker: the same softening at 575 C takes well under two hours
    CHECK(t::time_for(p, 575) < 3600);
    // two hours twice at one temperature is four hours
    double twice = t::combined({{550, 7200}, {550, 7200}});
    CHECK_THAT(twice, WithinAbs(t::parameter(550, 14400), 1e-9));
    // a cooler temper first adds less than its own length at the hotter one
    double mixed = t::combined({{450, 7200}, {550, 7200}});
    CHECK(mixed > p);
    CHECK(mixed < twice);
    CHECK(t::combined({{550, 7200}}) == p);
    CHECK_THROWS_AS(t::combined({}), qw::InputError);
}

TEST_CASE("tempered martensite softens with the parameter, alloy holding it up") {
    Composition plain = Composition::parse("0.40C 0.75Mn");
    Composition moly = Composition::parse("0.40C 0.75Mn 1.0Cr 0.25Mo");
    double last = 1e9;
    for (double p = 8000; p <= 21000; p += 250) {
        double hv = t::martensite_tempered(plain, p);
        CHECK(hv <= last + 1e-9);
        CHECK(hv >= t::annealed(plain) - 1e-9);
        CHECK(t::martensite_tempered(moly, p) >= hv);
        last = hv;
    }
    // 1045 an hour at 600 C comes out near 23 HRC, and 4140 well above it
    double p600 = t::parameter(600, 3600);
    double soft =
        *qw::hardness::from_vickers(t::martensite_tempered(plain, p600), qw::hardness::Scale::hrc);
    double hard =
        *qw::hardness::from_vickers(t::martensite_tempered(moly, p600), qw::hardness::Scale::hrc);
    CHECK(soft > 20);
    CHECK(soft < 26);
    CHECK(hard > soft + 4);
}

TEST_CASE("a part that was not all martensite softens less") {
    Composition k = qw::grade("4140").nominal();
    double full = qw::hardness::to_vickers({56.3, qw::hardness::Scale::hrc});
    double p = t::parameter(500, 7200);
    double from_full = t::tempered(k, full, p);
    double from_half = t::tempered(k, 400, p);
    CHECK(from_half < from_full);
    CHECK(full - from_full > 400 - from_half);
    CHECK(t::tempered(k, 400, p) <= 400);
    // a structure no harder than annealed does not soften at all
    CHECK(t::tempered(k, 200, p) == 200);
}

TEST_CASE("the temper that brings a part to a hardness") {
    Composition k = qw::grade("4140").nominal();
    double q = qw::hardness::to_vickers({55, qw::hardness::Scale::hrc});
    double want = qw::hardness::to_vickers({32, qw::hardness::Scale::hrc});
    auto p = t::parameter_for(k, q, want);
    REQUIRE(p.has_value());
    CHECK_THAT(t::tempered(k, q, *p), WithinAbs(want, 1e-6));
    double at = t::temperature_for(*p, 7200);
    CHECK(at > 450);
    CHECK(at < 680);
    // harder than it was quenched, or softer than annealed, cannot be tempered to
    CHECK_FALSE(t::parameter_for(k, q, q + 10).has_value());
    CHECK_FALSE(t::parameter_for(k, q, 150).has_value());
}
