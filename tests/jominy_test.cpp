#include "quenchworks/jominy.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"

using Catch::Matchers::WithinAbs;
using qw::Composition;
namespace j = qw::jominy;

TEST_CASE("the hardness of martensite rises with carbon to a plateau") {
    CHECK_THAT(j::martensite_hrc(0.40), WithinAbs(56.06, 0.01));
    CHECK_THAT(j::martensite_hrc(0.20), WithinAbs(44.16, 0.01));
    CHECK_THAT(j::half_martensite_hrc(0.40), WithinAbs(42.44, 0.01));
    CHECK(j::martensite_hrc(1.0) == j::martensite_hrc(0.65));
    double last = 0;
    for (double c = 0.1; c <= 0.65; c += 0.05) {
        INFO(c);
        CHECK(j::martensite_hrc(c) > last);
        CHECK(j::half_martensite_hrc(c) < j::martensite_hrc(c));
        last = j::martensite_hrc(c);
    }
}

TEST_CASE("Just's regression along a 4140 bar") {
    Composition k = Composition::parse("0.40C 0.875Mn 0.25Si 0.95Cr 0.20Mo");
    double rc = std::sqrt(0.40);
    double at10 = 88 * rc - 0.0135 * 100 * rc + 19 * 0.95 + 16 * 0.875 + 35 * 0.20 + 5 * 0.25 -
                  0.82 * 7 - 20 * std::sqrt(10.0) + 2.11 * 10 - 2;
    CHECK_THAT(j::hardness_at(k, 7, 0.010), WithinAbs(at10, 1e-9));
    // at the quenched end it is the martensite's hardness
    CHECK_THAT(j::hardness_at(k, 7, 0.0015), WithinAbs(j::martensite_hrc(0.40), 1e-12));
    CHECK_THAT(j::hardness_at(k, 7, 0), WithinAbs(j::martensite_hrc(0.40), 1e-12));
    // between the end and 6 mm it runs straight
    double at6 = j::hardness_at(k, 7, 0.006);
    double top = j::martensite_hrc(0.40);
    CHECK_THAT(j::hardness_at(k, 7, 0.00375), WithinAbs((top + at6) / 2, 1e-9));
    CHECK_THROWS_AS(j::hardness_at(k, 7, -0.001), qw::InputError);
}

TEST_CASE("the curve never rises and alloy holds it up") {
    for (const qw::Grade& g : qw::grades()) {
        INFO(g.name);
        auto c = j::curve(g.nominal(), g.grain, 0.080, 0.002);
        for (std::size_t i = 1; i < c.size(); ++i) {
            CHECK(c[i].hrc <= c[i - 1].hrc + 1e-12);
            CHECK(c[i].distance > c[i - 1].distance);
        }
    }
    double plain = j::hardness_at(qw::grade("1045").nominal(), 7, 0.020);
    double alloy = j::hardness_at(qw::grade("4340").nominal(), 7, 0.020);
    CHECK(alloy > plain + 15);
}

TEST_CASE("a lean bar's regression turns up far along, and the curve does not follow") {
    Composition lean = Composition::parse("0.10C 0.40Mn");
    double at40 = j::hardness_at(lean, 7, 0.040);
    double at70 = j::hardness_at(lean, 7, 0.070);
    CHECK(at70 <= at40);
}

TEST_CASE("the curve's points") {
    auto c = j::curve(qw::grade("4140").nominal(), 7, 0.010, 0.0025);
    REQUIRE(c.size() == 5);
    CHECK(c[0].distance == j::first);
    CHECK_THAT(c[1].distance, WithinAbs(0.0025, 1e-15));
    CHECK_THAT(c[4].distance, WithinAbs(0.010, 1e-15));
    CHECK_THROWS_AS(j::curve(qw::grade("4140").nominal(), 7, 0.010, 0), qw::InputError);
    CHECK_THROWS_AS(j::curve(qw::grade("4140").nominal(), 7, 0.001), qw::InputError);
}

TEST_CASE("where the curve falls to a hardness") {
    Composition k = qw::grade("4140").nominal();
    auto d = j::distance_to(k, 7, 45);
    REQUIRE(d.has_value());
    CHECK_THAT(j::hardness_at(k, 7, *d), WithinAbs(45, 1e-6));
    // harder than the quenched end, or softer than the far end, has no distance
    CHECK_FALSE(j::distance_to(k, 7, 70).has_value());
    CHECK_FALSE(j::distance_to(k, 7, 5).has_value());
    // a deeper hardening steel holds a hardness further along
    auto deep = j::distance_to(qw::grade("4340").nominal(), 7, 45);
    REQUIRE(deep.has_value());
    CHECK(*deep > *d);
}

TEST_CASE("a measured curve against the prediction") {
    Composition k = qw::grade("4140").nominal();
    std::vector<j::Point> exact;
    for (double d : {0.0015, 0.005, 0.010, 0.020}) {
        exact.push_back({d, j::hardness_at(k, 7, d)});
    }
    j::Comparison same = j::compare(k, 7, exact);
    CHECK_THAT(same.bias, WithinAbs(0, 1e-12));
    CHECK_THAT(same.rms, WithinAbs(0, 1e-12));
    std::vector<j::Point> harder = exact;
    for (j::Point& p : harder) {
        p.hrc += 4;
    }
    j::Comparison up = j::compare(k, 7, harder);
    CHECK_THAT(up.bias, WithinAbs(4, 1e-9));
    CHECK_THAT(up.rms, WithinAbs(4, 1e-9));
    CHECK_THROWS_AS(j::compare(k, 7, {{0.002, 55}}), qw::InputError);
}
