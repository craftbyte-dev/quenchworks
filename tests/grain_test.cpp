#include "quenchworks/grain.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using qw::Composition;
namespace gr = qw::grain;

TEST_CASE("ASTM grain sizes and diameters") {
    // ASTM 7 is a mean intercept of 28.3 um in the E112 table, ASTM 5 twice that
    CHECK_THAT(gr::diameter(7) * 1e6, WithinAbs(28.3, 0.2));
    CHECK_THAT(gr::diameter(5) / gr::diameter(7), WithinRel(2.0, 0.005));
    for (double g = 1; g <= 12; g += 0.5) {
        CHECK_THAT(gr::astm(gr::diameter(g)), WithinAbs(g, 1e-9));
    }
    CHECK_THROWS_AS(gr::diameter(20), qw::InputError);
    CHECK_THROWS_AS(gr::astm(0), qw::InputError);
}

TEST_CASE("a fine grained steel and where it stops being one") {
    CHECK(gr::fine_grained(Composition::parse("0.40C 0.8Mn 0.025Al")));
    CHECK(gr::fine_grained(Composition::parse("0.20C 1.2Mn 0.03Nb")));
    CHECK_FALSE(gr::fine_grained(Composition::parse("0.40C 0.8Mn")));
    CHECK(gr::coarsening(Composition::parse("0.40C 0.025Al")) == 1000);
    CHECK(gr::coarsening(Composition::parse("0.40C 0.03Nb 0.02Ti")) == 1000 + 60 + 60);
}

TEST_CASE("Beck's parabolic growth") {
    Composition plain = Composition::parse("0.40C 0.80Mn");
    double start = 10e-6;
    // about 100 um after an hour at 1050 C
    double hot = gr::grow(plain, start, {{1050, 3600}});
    CHECK_THAT(hot * 1e6, WithinRel(100, 0.05));
    // hotter and longer both grow more
    CHECK(gr::grow(plain, start, {{870, 7200}}) > gr::grow(plain, start, {{870, 3600}}));
    CHECK(gr::grow(plain, start, {{900, 3600}}) > gr::grow(plain, start, {{870, 3600}}));
    // two holds at one temperature are one as long
    CHECK_THAT(gr::grow(plain, start, {{900, 1800}, {900, 1800}}),
               WithinRel(gr::grow(plain, start, {{900, 3600}}), 1e-12));
    // under Ac1 nothing grows
    CHECK(gr::grow(plain, start, {{650, 36000}}) == start);
    CHECK_THROWS_AS(gr::grow(plain, 0, {{900, 60}}), qw::InputError);
    CHECK_THROWS_AS(gr::grow(plain, start, {{900, -1}}), qw::InputError);
}

TEST_CASE("pinned grains hold until the coarsening temperature") {
    Composition killed = Composition::parse("0.40C 0.80Mn 0.03Al");
    double start = 10e-6;
    double warm = gr::grow(killed, start, {{960, 36000}});
    CHECK(warm <= gr::pinned_limit + 1e-12);
    double hot = gr::grow(killed, start, {{1060, 3600}});
    CHECK(hot > 2 * gr::pinned_limit);
    // a grain already past the limit does not shrink
    CHECK(gr::grow(killed, 50e-6, {{900, 3600}}) == 50e-6);
}
