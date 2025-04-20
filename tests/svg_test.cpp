#include "quenchworks/svg.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "quenchworks/error.hpp"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::EndsWith;
using Catch::Matchers::StartsWith;
namespace sv = qw::svg;

TEST_CASE("ticks at round numbers") {
    CHECK(sv::ticks(0, 50) == std::vector<double>{0, 10, 20, 30, 40, 50});
    CHECK(sv::ticks(20, 66) == std::vector<double>{20, 30, 40, 50, 60});
    auto fine = sv::ticks(0, 1.2);
    REQUIRE(fine.size() == 7);
    CHECK_THAT(fine[3], Catch::Matchers::WithinAbs(0.6, 1e-12));
    CHECK_THAT(fine.back(), Catch::Matchers::WithinAbs(1.2, 1e-12));
    CHECK(sv::ticks(5, 5) == std::vector<double>{5});
    CHECK(sv::ticks(-10, 10).front() == -10);
}

TEST_CASE("text made safe for SVG") {
    CHECK(sv::escape("a < b & \"c\" > d") == "a &lt; b &amp; &quot;c&quot; &gt; d");
}

TEST_CASE("a chart with a series, a level and a legend") {
    sv::Chart c;
    c.title = "4140 & 4340";
    c.x_label = "distance mm";
    c.y_label = "HRC";
    c.y_min = 20;
    c.y_max = 60;
    c.series.push_back({"4140", {1.5, 10, 20}, {56, 45, 38}, "#1f6f8b", false});
    c.series.push_back({"4340", {1.5, 10, 20}, {56, 54, 50}, "#b0413e", true});
    c.levels.push_back({42.7, "half martensite"});
    std::string s = c.str();
    CHECK_THAT(s, StartsWith("<svg xmlns=\"http://www.w3.org/2000/svg\""));
    CHECK_THAT(s, EndsWith("</svg>\n"));
    CHECK_THAT(s, ContainsSubstring("4140 &amp; 4340"));
    CHECK_THAT(s, ContainsSubstring("half martensite"));
    CHECK_THAT(s, ContainsSubstring("stroke-dasharray=\"6 4\""));
    CHECK_THAT(s, ContainsSubstring("<polyline"));
    // the y axis runs from the limits given
    CHECK_THAT(s, ContainsSubstring(">20</text>"));
    CHECK_THAT(s, ContainsSubstring(">60</text>"));
}

TEST_CASE("a log axis has a line at each decade") {
    sv::Chart c;
    c.log_x = true;
    c.series.push_back({"start", {0.5, 5, 500}, {700, 600, 500}});
    std::string s = c.str();
    CHECK_THAT(s, ContainsSubstring(">1</text>"));
    CHECK_THAT(s, ContainsSubstring(">10</text>"));
    CHECK_THAT(s, ContainsSubstring(">100</text>"));
    sv::Chart bad;
    bad.log_x = true;
    bad.series.push_back({"bad", {0, 1}, {1, 2}});
    CHECK_THROWS_AS(bad.str(), qw::InputError);
    CHECK_THROWS_AS(sv::Chart{}.str(), qw::InputError);
}
