#include "quenchworks/critical.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/grades.hpp"

using Catch::Matchers::WithinAbs;
using qw::Composition;

TEST_CASE("Andrews's critical temperatures of a plain carbon steel") {
    qw::Critical c = qw::critical(Composition::parse("0.45C 0.75Mn"));
    CHECK_THAT(c.ac1, WithinAbs(723 - 10.7 * 0.75, 1e-9));
    CHECK_THAT(c.ac3, WithinAbs(910 - 203 * std::sqrt(0.45) - 30 * 0.75, 1e-9));
    CHECK_THAT(c.ms, WithinAbs(539 - 423 * 0.45 - 30.4 * 0.75, 1e-9));
    CHECK_THAT(c.bs, WithinAbs(830 - 270 * 0.45 - 90 * 0.75, 1e-9));
    CHECK_THAT(c.mf, WithinAbs(c.ms - 209.32, 0.01));
    CHECK_FALSE(c.hypereutectoid);
    CHECK_THAT(c.eutectoid, WithinAbs(0.77 - 0.07 * 0.75, 1e-12));
    CHECK(c.acm == c.ac1);
    // Ac3 is 751.3, so hardening starts at 780 and runs to 810
    CHECK(c.austenitize_low() == 780);
    CHECK(c.austenitize_high() == 810);
}

TEST_CASE("alloying moves each temperature its own way") {
    Composition plain = Composition::parse("0.40C 0.80Mn 0.25Si");
    qw::Critical p = qw::critical(plain);
    // chromium raises Ac1, nickel lowers it, and both lower Ms
    qw::Critical cr = qw::critical(Composition::parse("0.40C 0.80Mn 0.25Si 1.0Cr"));
    qw::Critical ni = qw::critical(Composition::parse("0.40C 0.80Mn 0.25Si 1.8Ni"));
    CHECK_THAT(cr.ac1 - p.ac1, WithinAbs(16.9, 1e-9));
    CHECK_THAT(ni.ac1 - p.ac1, WithinAbs(-16.9 * 1.8, 1e-9));
    CHECK(cr.ms < p.ms);
    CHECK(ni.ms < p.ms);
    CHECK(ni.ac3 < p.ac3);
    // phosphorus and aluminium raise Ac3, by 700 and 400 degrees a percent
    qw::Critical al = qw::critical(Composition::parse("0.40C 0.80Mn 0.25Si 0.03Al 0.02P"));
    CHECK_THAT(al.ac3 - p.ac3, WithinAbs(400 * 0.03 + 700 * 0.02, 1e-9));
    // molybdenum pulls bainite down hardest after manganese
    qw::Critical mo = qw::critical(Composition::parse("0.40C 0.80Mn 0.25Si 0.25Mo"));
    CHECK_THAT(mo.bs - p.bs, WithinAbs(-83 * 0.25, 1e-9));
}

TEST_CASE("a steel over its eutectoid is austenitized from Ac1") {
    qw::Critical c = qw::critical(qw::grade("52100").nominal());
    CHECK(c.hypereutectoid);
    CHECK(c.ac3 == c.ac1);
    CHECK(c.acm > c.ac1 + 100);
    CHECK(c.austenitize_low() >= c.ac1 + 30);
    CHECK(c.austenitize_low() < c.ac1 + 35);
    CHECK(std::fmod(c.austenitize_low(), 5.0) == 0);
    // the eutectoid at 0.77% carbon is where the iron carbon diagram puts it
    qw::Critical eut = qw::critical(Composition::parse("0.77C"));
    CHECK_FALSE(eut.hypereutectoid);
    CHECK_THAT(eut.ac3, WithinAbs(910 - 203 * std::sqrt(0.77), 1e-9));
    CHECK(qw::critical(Composition::parse("0.78C")).hypereutectoid);
}

TEST_CASE("the eutectoid never falls below 0.3% however much alloy") {
    qw::Critical d2 = qw::critical(qw::grade("D2").nominal());
    CHECK(d2.eutectoid == 0.3);
    CHECK(d2.hypereutectoid);
    CHECK(d2.ms < 0);
}

TEST_CASE("Ac3 is never below Ac1") {
    // so much nickel and manganese that Andrews's Ac3 falls under his Ac1
    qw::Critical c = qw::critical(Composition::parse("0.10C 8Mn 10Ni"));
    CHECK(c.ac3 == c.ac1);
    for (const qw::Grade& g : qw::grades()) {
        INFO(g.name);
        qw::Critical k = qw::critical(g.nominal());
        CHECK(k.ac3 >= k.ac1);
        CHECK(k.ms > k.mf);
        CHECK(k.austenitize_high() > k.austenitize_low());
    }
}
