#include "quenchworks/stats.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/error.hpp"

using Catch::Matchers::WithinAbs;
namespace st = qw::stats;

TEST_CASE("a sample summed up") {
    st::Summary s = st::summarize({58, 59, 60, 61, 62});
    CHECK(s.count == 5);
    CHECK(s.mean == 60);
    CHECK_THAT(s.deviation, WithinAbs(std::sqrt(2.5), 1e-12));
    CHECK(s.least == 58);
    CHECK(s.most == 62);
    CHECK_THROWS_AS(st::summarize({60}), qw::InputError);
}

TEST_CASE("process capability against the limits") {
    st::Summary s = st::summarize({58, 59, 60, 61, 62});
    auto both = st::capability(s, 55.0, 65.0);
    REQUIRE(both.has_value());
    CHECK_THAT(*both->cp, WithinAbs(10 / (6 * std::sqrt(2.5)), 1e-12));
    CHECK_THAT(both->cpk, WithinAbs(5 / (3 * std::sqrt(2.5)), 1e-12));
    // off centre, Cpk falls below Cp
    auto off = st::capability(s, 57.0, 67.0);
    CHECK(off->cpk < *off->cp);
    // a least alone has no Cp
    auto least = st::capability(s, 55.0, std::nullopt);
    CHECK_FALSE(least->cp.has_value());
    CHECK_THAT(least->cpk, WithinAbs(5 / (3 * std::sqrt(2.5)), 1e-12));
    CHECK_FALSE(st::capability(st::summarize({60, 60, 60}), 55.0, 65.0).has_value());
    CHECK_FALSE(st::capability(s, std::nullopt, std::nullopt).has_value());
}
