#include "quenchworks/toolsteel.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/grades.hpp"
#include "quenchworks/tempering.hpp"

using Catch::Matchers::WithinAbs;
namespace ts = qw::toolsteel;

TEST_CASE("every tool steel in the library has its data, and only those") {
    for (const qw::Grade& g : qw::grades()) {
        bool tool = g.use == qw::Use::tool || g.name == "440C";
        INFO(g.name);
        CHECK(ts::find(g.name).has_value() == tool);
    }
    for (const ts::Data& d : ts::all()) {
        INFO(d.grade);
        CHECK(d.low < d.high);
        CHECK(d.temperatures.size() == d.hardness.size());
        CHECK(d.hardness.front() <= d.quenched);
        for (std::size_t i = 1; i < d.temperatures.size(); ++i) {
            CHECK(d.temperatures[i] > d.temperatures[i - 1]);
        }
    }
}

TEST_CASE("reading a tempering curve") {
    ts::Data d2 = *ts::find("D2");
    // the curve's own temper reads its own points
    CHECK_THAT(ts::tempered(d2, ts::curve_parameter(510)), WithinAbs(58, 1e-9));
    CHECK_THAT(ts::tempered(d2, ts::curve_parameter(495)), WithinAbs(57.5, 1e-6));
    // D2 hardens again near 510 C, where a low alloy steel would keep softening
    CHECK(ts::tempered(d2, ts::curve_parameter(510)) > ts::tempered(d2, ts::curve_parameter(425)));
    // off the ends it holds the ends
    CHECK(ts::tempered(d2, ts::curve_parameter(100)) == 62);
    CHECK(ts::tempered(d2, ts::curve_parameter(700)) == 40);
    // one temper of two hours does less than two, so it reads harder past the peak
    double once = ts::tempered(d2, qw::tempering::parameter(595, 7200));
    CHECK(once > ts::tempered(d2, ts::curve_parameter(595)));
    CHECK_FALSE(ts::find("4140").has_value());
}

TEST_CASE("the hottest temper that leaves a hardness") {
    ts::Data d2 = *ts::find("D2");
    // 58 HRC comes at the secondary peak, 510 C, not back at the soft side of 315 C
    CHECK_THAT(*ts::temperature_for(d2, 58), WithinAbs(510, 1e-9));
    CHECK_THAT(*ts::temperature_for(d2, 55), WithinAbs(540, 1e-9));
    CHECK_FALSE(ts::temperature_for(d2, 63).has_value());
    ts::Data h13 = *ts::find("H13");
    CHECK_THAT(*ts::temperature_for(h13, 46), WithinAbs(595, 1e-9));
}
