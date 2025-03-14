#include "quenchworks/hardness.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "quenchworks/error.hpp"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::WithinAbs;
namespace h = qw::hardness;
using h::Scale;

TEST_CASE("readings in every way they are written") {
    h::Reading a = h::parse("45 HRC");
    CHECK(a.value == 45);
    CHECK(a.scale == Scale::hrc);
    CHECK(h::parse("45HRC").scale == Scale::hrc);
    CHECK(h::parse("HRC 45").value == 45);
    CHECK(h::parse("520 HV10").scale == Scale::hv);
    CHECK(h::parse("520 hv0.5").scale == Scale::hv);
    CHECK(h::parse("300 HBW").scale == Scale::hb);
    CHECK(h::parse("88 HRB").scale == Scale::hrb);
    CHECK(h::parse("75.9HRA").scale == Scale::hra);
    CHECK_FALSE(h::scale("HRD").has_value());
    CHECK_FALSE(h::scale("HVx").has_value());
}

TEST_CASE("what is not a reading") {
    CHECK_THROWS_AS(h::parse("45"), qw::InputError);
    CHECK_THROWS_AS(h::parse("HRC"), qw::InputError);
    CHECK_THROWS_AS(h::parse("45 HRD"), qw::InputError);
    CHECK_THROWS_AS(h::parse("forty HRC"), qw::InputError);
    try {
        h::parse("72 HRC");
        FAIL("read 72 HRC");
    } catch (const qw::InputError& e) {
        CHECK_THAT(e.what(), ContainsSubstring("off the scale, which E140 reads from 20 to 68"));
    }
    CHECK_THROWS_AS(h::parse("15 HRC"), qw::InputError);
    CHECK_THROWS_AS(h::to_vickers({110, Scale::hrb}), qw::InputError);
}

TEST_CASE("the table's own rows convert exactly") {
    CHECK(h::to_vickers({50, Scale::hrc}) == 513);
    CHECK(h::to_vickers({20, Scale::hrc}) == 238);
    CHECK(h::to_vickers({68, Scale::hrc}) == 940);
    CHECK(h::to_vickers({481, Scale::hb}) == 513);
    CHECK(h::to_vickers({90, Scale::hrb}) == 185);
    CHECK(*h::from_vickers(513, Scale::hrc) == 50);
    CHECK(*h::from_vickers(392, Scale::hb) == 371);
    CHECK_THAT(*h::from_vickers(302, Scale::hra), WithinAbs(65.3, 1e-12));
}

TEST_CASE("between rows a reading is interpolated") {
    CHECK_THAT(h::to_vickers({45.5, Scale::hrc}), WithinAbs(452, 1e-9));
    CHECK_THAT(*h::from_vickers(452, Scale::hrc), WithinAbs(45.5, 1e-9));
    CHECK_THAT(*h::convert({45.5, Scale::hrc}, Scale::hb), WithinAbs(426.5, 1e-9));
    // a round trip comes back where it started
    for (double hrc = 20; hrc <= 68; hrc += 0.7) {
        INFO(hrc);
        double hv = h::to_vickers({hrc, Scale::hrc});
        CHECK_THAT(*h::from_vickers(hv, Scale::hrc), WithinAbs(hrc, 1e-9));
    }
}

TEST_CASE("a scale that does not reach a hardness says nothing") {
    CHECK_FALSE(h::convert({150, Scale::hv}, Scale::hrc).has_value());
    CHECK_FALSE(h::convert({60, Scale::hrc}, Scale::hrb).has_value());
    CHECK_FALSE(h::convert({67, Scale::hrc}, Scale::hb).has_value());
    CHECK(h::convert({95, Scale::hrb}, Scale::hrc) == std::nullopt);
    CHECK_THAT(*h::convert({20, Scale::hrc}, Scale::hrb), WithinAbs(99.667, 0.001));
    CHECK(*h::convert({300, Scale::hv}, Scale::hv) == 300);
}

TEST_CASE("tensile strength and how a reading is written") {
    CHECK_THAT(h::tensile(300), WithinAbs(990e6, 1e-3));
    CHECK(h::str(45, Scale::hrc) == "45.0 HRC");
    CHECK(h::str(512.6, Scale::hv) == "513 HV");
    CHECK(h::least(Scale::hv) == 85);
    CHECK(h::most(Scale::hb) == 739);
    CHECK(h::least(Scale::hb) == 93);
    CHECK(h::to_vickers({200, Scale::hb}) == 210.5);
    CHECK(h::name(Scale::hra) == "HRA");
}
