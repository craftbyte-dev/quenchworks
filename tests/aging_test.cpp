#include "quenchworks/aging.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using Catch::Matchers::WithinAbs;
namespace ag = qw::aging;

TEST_CASE("the H conditions of 17-4 PH") {
    REQUIRE(ag::conditions().size() == 6);
    for (std::size_t i = 1; i < ag::conditions().size(); ++i) {
        CHECK(ag::conditions()[i].celsius > ag::conditions()[i - 1].celsius);
        CHECK(ag::conditions()[i].hrc < ag::conditions()[i - 1].hrc);
        CHECK(ag::conditions()[i].tensile < ag::conditions()[i - 1].tensile);
    }
    CHECK(ag::condition("h1025")->celsius == 552);
    CHECK_FALSE(ag::condition("H1000").has_value());
}

TEST_CASE("aging read between the conditions") {
    // each condition's own aging reads its own figures
    for (const ag::Condition& c : ag::conditions()) {
        INFO(c.name);
        CHECK_THAT(ag::aged_hrc(c.celsius, c.seconds), WithinAbs(c.hrc, 1e-9));
        CHECK_THAT(ag::aged_tensile(c.celsius, c.seconds), WithinAbs(c.tensile, 1e-3));
    }
    // between H1025 and H1075
    double mid = ag::aged_hrc(565, 14400);
    CHECK(mid < 35);
    CHECK(mid > 32);
    // colder than H900 holds its peak, hotter than H1150 its softest
    CHECK(ag::aged_hrc(450, 3600) == 40);
    CHECK(ag::aged_hrc(700, 14400) == 28);
}
