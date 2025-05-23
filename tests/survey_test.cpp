#include "quenchworks/survey.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/error.hpp"

using Catch::Matchers::WithinAbs;
namespace sv = qw::survey;

namespace {

const char* readings =
    "time,front left,front right,back top,centre\n"
    "0,820,815,818,810\n"
    "10,843,842,846,840\n"
    "20,845,844,849,843\n"
    "30,846,843,850,842\n"
    "40,845,844,848,843\n";

}  // namespace

TEST_CASE("AMS 2750's furnace classes") {
    REQUIRE(sv::classes().size() == 6);
    CHECK(sv::furnace_class(1).uniformity == 3);
    CHECK(sv::furnace_class(6).uniformity == 28);
    CHECK(sv::furnace_class(2).accuracy == 1.7);
    for (std::size_t i = 1; i < sv::classes().size(); ++i) {
        CHECK(sv::classes()[i].uniformity > sv::classes()[i - 1].uniformity);
    }
    CHECK_THROWS_AS(sv::furnace_class(7), qw::InputError);
}

TEST_CASE("a survey judged over its soak") {
    sv::Result r = sv::evaluate(qw::csv::parse(readings), 845, 20);
    CHECK(r.readings == 3);
    CHECK(r.hot == 850);
    CHECK(r.hot_sensor == "back top");
    CHECK(r.cold == 842);
    CHECK(r.cold_sensor == "centre");
    REQUIRE(r.sensors.size() == 4);
    CHECK(r.sensors[0].least == 845);
    CHECK(r.sensors[0].most == 846);
    // 5 degrees hot is class 2, plus or minus 6
    CHECK(r.achieved == 2);
    // judged from the start, the warm up is 35 degrees cold and fails every class
    sv::Result early = sv::evaluate(qw::csv::parse(readings), 845, 0);
    CHECK(early.achieved == 0);
    CHECK(early.cold == 810);
}

TEST_CASE("surveys that cannot be judged, and system accuracy") {
    CHECK_THROWS_AS(sv::evaluate(qw::csv::parse("time\n0\n"), 845), qw::InputError);
    CHECK_THROWS_AS(sv::evaluate(qw::csv::parse(readings), 845, 100), qw::InputError);
    CHECK_THROWS_AS(sv::evaluate(qw::csv::parse("minute,a\n0,845\n"), 845), qw::InputError);
    sv::Result none = sv::evaluate(qw::csv::parse("time,a,b\n0,800,890\n"), 845);
    CHECK(none.achieved == 0);
    CHECK(sv::accurate(2, 845, 846.5));
    CHECK_FALSE(sv::accurate(2, 845, 847));
    CHECK(sv::accurate(6, 845, 850));
}

TEST_CASE("a system accuracy test with its corrections") {
    sv::Accuracy a{845.0, -0.3, 846.0, 0.4};
    CHECK_THAT(a.difference(), WithinAbs(-1.7, 1e-12));
    CHECK(sv::accuracy_class(a) == 2);
    CHECK(sv::accuracy_class({845.0, 0, 845.5, 0}) == 1);
    CHECK(sv::accuracy_class({845.0, 0, 847.0, 0}) == 3);
    CHECK(sv::accuracy_class({845.0, 0, 852.0, 0}) == 0);
    CHECK(sv::accuracy_class({845.0, 0, 850.0, 0}) == 6);
}
