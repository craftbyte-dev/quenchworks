#include "quenchworks/units.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "quenchworks/error.hpp"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::WithinAbs;
using qw::units::Kind;
namespace u = qw::units;

TEST_CASE("temperatures in Celsius, Fahrenheit and kelvin") {
    CHECK_THAT(u::parse("845C", Kind::temperature), WithinAbs(845, 1e-12));
    CHECK_THAT(u::parse("1550 F", Kind::temperature), WithinAbs(843.333333333, 1e-6));
    CHECK_THAT(u::parse("1118.15K", Kind::temperature), WithinAbs(845, 1e-9));
    CHECK_THAT(u::parse("-40F", Kind::temperature), WithinAbs(-40, 1e-12));
    // a bare number is Celsius
    CHECK_THAT(u::parse("205", Kind::temperature), WithinAbs(205, 1e-12));
    CHECK_THROWS_AS(u::parse("-300C", Kind::temperature), qw::InputError);
}

TEST_CASE("a difference of temperature is not a temperature") {
    CHECK_THAT(u::parse("50F", Kind::difference), WithinAbs(27.7777777778, 1e-9));
    CHECK_THAT(u::parse("30K", Kind::difference), WithinAbs(30, 1e-12));
    CHECK_THAT(u::parse("30", Kind::difference), WithinAbs(30, 1e-12));
}

TEST_CASE("lengths, times, masses and rates, and the unit a bare number is in") {
    CHECK_THAT(u::parse("25", Kind::length), WithinAbs(0.025, 1e-15));
    CHECK_THAT(u::parse("1.5in", Kind::length), WithinAbs(0.0381, 1e-15));
    CHECK_THAT(u::parse("0.8 mm", Kind::length), WithinAbs(0.0008, 1e-15));
    CHECK_THAT(u::parse("2", Kind::time), WithinAbs(7200, 1e-12));
    CHECK_THAT(u::parse("90 min", Kind::time), WithinAbs(5400, 1e-12));
    CHECK_THAT(u::parse("45s", Kind::time), WithinAbs(45, 1e-12));
    CHECK_THAT(u::parse("100 lb", Kind::mass), WithinAbs(45.359237, 1e-9));
    CHECK_THAT(u::parse("2t", Kind::mass), WithinAbs(2000, 1e-12));
    CHECK_THAT(u::parse("30 C/min", Kind::rate), WithinAbs(0.5, 1e-12));
    CHECK_THAT(u::parse("100 F/h", Kind::rate), WithinAbs(100 * 5.0 / 9 / 3600, 1e-12));
    CHECK_THAT(u::parse("1", Kind::coefficient), WithinAbs(1, 1e-12));
    CHECK_THAT(u::parse("100 Btu/h ft2 F", Kind::coefficient), WithinAbs(567.8263, 1e-9));
    CHECK_THAT(u::parse("120", Kind::power), WithinAbs(120000, 1e-9));
    CHECK_THAT(u::parse("1e6 Btu/h", Kind::power), WithinAbs(293071.07, 1e-6));
}

TEST_CASE("what does not read as a quantity") {
    try {
        u::parse("25 kg", Kind::length);
        FAIL("read a mass as a length");
    } catch (const qw::InputError& e) {
        CHECK_THAT(e.what(), ContainsSubstring("kg is not a unit of length"));
    }
    CHECK_THROWS_AS(u::parse("mm", Kind::length), qw::InputError);
    CHECK_THROWS_AS(u::parse("", Kind::time), qw::InputError);
    CHECK_THROWS_AS(u::parse("nan C", Kind::temperature), qw::InputError);
    CHECK(u::knows("IN", Kind::length));
    CHECK_FALSE(u::knows("in", Kind::time));
}

TEST_CASE("quantities shown in metric and in US units") {
    CHECK(u::show(845, Kind::temperature) == "845 C");
    CHECK(u::show(0.025, Kind::length) == "25.0 mm");
    CHECK(u::show(5.5, Kind::rate) == "5.5 C/s");
    {
        u::ShowIn us(u::System::us);
        CHECK(u::shown() == u::System::us);
        CHECK(u::show(845, Kind::temperature) == "1553 F");
        CHECK(u::show(0.025, Kind::length) == "0.984 in");
        CHECK(u::show(100, Kind::mass) == "220.5 lb");
        CHECK(u::figure(50, Kind::difference) == "90");
        CHECK(std::string(u::unit_of(Kind::rate)) == "F/s");
    }
    CHECK(u::shown() == u::System::si);
    CHECK_THAT(u::express(845, "F", Kind::temperature), WithinAbs(1553, 1e-9));
    CHECK_THROWS_AS(u::express(1, "lb", Kind::length), qw::InputError);
}

TEST_CASE("durations in the unit that reads best") {
    CHECK(u::duration(4.3) == "4.3 s");
    CHECK(u::duration(45) == "45 s");
    CHECK(u::duration(1080) == "18 min");
    CHECK(u::duration(6.5 * 3600) == "6.5 h");
    CHECK(u::show(7200, Kind::time) == "2.0 h");
    CHECK_THAT(u::kelvin(0), WithinAbs(273.15, 1e-12));
}
