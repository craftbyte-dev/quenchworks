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

TEST_CASE("Watanabe's J factor") {
    Composition k = Composition::parse("0.40C 0.80Mn 0.30Si 0.020P");
    CHECK_THAT(t::j_factor(k), WithinAbs(1.10 * 0.020 * 1e4, 1e-9));
    CHECK(t::j_factor(Composition::parse("0.40C 0.80Mn")) == 0);
}

TEST_CASE("cautions about a run of tempers") {
    Composition k = qw::grade("4140").nominal();
    CHECK(t::cautions(k, {{550, 7200}}).empty());
    auto brittle = t::cautions(k, {{315, 7200}});
    REQUIRE(brittle.size() == 1);
    CHECK(brittle[0] ==
          "the temper at 315 C lies where tempered martensite turns brittle, 250 to "
          "400 C");
    auto low = t::cautions(k, {{120, 7200}});
    REQUIRE(low.size() == 1);
    CHECK(low[0] ==
          "the temper at 120 C is too cool to temper martensite; it only relieves stress");
    auto hot = t::cautions(k, {{550, 7200}, {760, 3600}});
    REQUIRE(hot.size() == 1);
    CHECK(hot[0].rfind("temper 2 at 760 C is over Ac1", 0) == 0);
    auto close = t::cautions(k, {{715, 3600}});
    REQUIRE(close.size() == 1);
    CHECK(close[0].find("within 30 degrees of Ac1") != std::string::npos);
    // a low carbon steel is not troubled by the brittle window
    CHECK(t::cautions(qw::grade("8620").nominal(), {{300, 3600}}).empty());
    // a dirty heat is warned about the temper embrittlement range
    Composition dirty = Composition::parse("0.40C 1.0Mn 0.35Si 1.8Ni 0.8Cr 0.25Mo 0.025P");
    auto te = t::cautions(dirty, {{500, 7200}});
    REQUIRE(te.size() == 1);
    CHECK(te[0].find("the J factor is 338") != std::string::npos);
}
