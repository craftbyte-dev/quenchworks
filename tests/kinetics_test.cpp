#include "quenchworks/kinetics.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"

using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using qw::Composition;
namespace kn = qw::kinetics;
using kn::Phase;

TEST_CASE("Kirkaldy's integral S(X)") {
    CHECK(kn::progress(0) == 0);
    // near nothing it is the integral of x^-0.4
    CHECK_THAT(kn::progress(0.001), WithinRel(std::pow(0.001, 0.6) / 0.6, 0.01));
    double last = 0;
    for (double x = 0.05; x < 0.99; x += 0.05) {
        double s = kn::progress(x);
        CHECK(s > last);
        CHECK_THAT(kn::fraction_at(s), WithinAbs(x, 1e-6));
        last = s;
    }
    CHECK(kn::fraction_at(-1) == 0);
    CHECK(kn::fraction_at(1e9) == 1);
    CHECK_THROWS_AS(kn::progress(1), qw::InputError);
}

TEST_CASE("the reactions start below their own temperatures") {
    Composition k = qw::grade("4140").nominal();
    kn::Limits l = kn::limits(k);
    CHECK(l.ae3 > l.ae1);
    CHECK(l.ae1 > l.bs);
    CHECK(l.bs > l.ms);
    CHECK(std::isinf(kn::time_to(Phase::ferrite, k, 7, l.ae3 + 1)));
    CHECK(std::isinf(kn::time_to(Phase::pearlite, k, 7, l.ae1)));
    CHECK(std::isinf(kn::time_to(Phase::bainite, k, 7, l.bs + 5)));
    CHECK(std::isfinite(kn::time_to(Phase::bainite, k, 7, l.bs - 5)));
    CHECK(kn::label(Phase::pearlite) == "pearlite");
}

TEST_CASE("each reaction has its nose, and alloy pushes it later") {
    Composition plain = qw::grade("1045").nominal();
    Composition alloy = qw::grade("4340").nominal();
    // the pearlite start falls to a least somewhere between Ae1 and Bs, then rises again
    double nose = 1e18;
    double at = 0;
    for (double c = 700; c > 450; c -= 5) {
        double t = kn::time_to(Phase::pearlite, plain, 7, c, 0.01);
        if (t < nose) {
            nose = t;
            at = c;
        }
    }
    CHECK(at < 690);
    CHECK(at > 455);
    // a plain carbon steel starts within seconds at its nose
    CHECK(nose < 10);
    CHECK(kn::time_to(Phase::pearlite, alloy, 7, at, 0.01) > 100 * nose);
    // a coarse grain is slower to start
    CHECK(kn::time_to(Phase::ferrite, plain, 5, 700) > kn::time_to(Phase::ferrite, plain, 8, 700));
    // finishing takes longer than starting
    CHECK(kn::time_to(Phase::bainite, plain, 7, 450, 0.99) >
          kn::time_to(Phase::bainite, plain, 7, 450, 0.01));
}

TEST_CASE("the isothermal diagram") {
    Composition k = qw::grade("4140").nominal();
    auto rows = kn::diagram(k, 7, 25);
    kn::Limits l = kn::limits(k);
    REQUIRE(rows.size() > 10);
    CHECK(rows.front().celsius < l.ae3);
    CHECK(rows.back().celsius > l.ms);
    CHECK(std::fmod(rows.front().celsius, 25.0) == 0);
    for (const kn::Row& r : rows) {
        for (int i = 0; i < 3; ++i) {
            if (std::isfinite(r.start[i])) {
                CHECK(r.finish[i] > r.start[i]);
            }
        }
    }
    CHECK_THROWS_AS(kn::diagram(k, 7, 0), qw::InputError);
}

namespace {

double total(const kn::Phases& p) {
    return p.ferrite + p.pearlite + p.bainite + p.martensite + p.austenite;
}

}  // namespace

TEST_CASE("a quench makes martensite and a slow cool ferrite and pearlite") {
    Composition k = qw::grade("1045").nominal();
    kn::Phases fast = kn::at_rate(k, 7, 500);
    kn::Phases slow = kn::at_rate(k, 7, 0.05);
    CHECK_THAT(total(fast), WithinAbs(1, 1e-12));
    CHECK_THAT(total(slow), WithinAbs(1, 1e-12));
    CHECK(fast.martensite > 0.9);
    CHECK(fast.ferrite + fast.pearlite < 0.02);
    CHECK(slow.martensite < 0.01);
    CHECK(slow.ferrite > 0.3);
    CHECK(slow.pearlite > 0.3);
    // the ferrite never passes what the lever rule allows at the eutectoid
    CHECK(slow.ferrite < (0.7175 - 0.465) / (0.7175 - 0.02) + 1e-9);
}

TEST_CASE("alloy makes martensite at rates that make pearlite in plain steel") {
    double rate = 20;
    kn::Phases plain = kn::at_rate(qw::grade("1045").nominal(), 7, rate);
    kn::Phases alloy = kn::at_rate(qw::grade("4340").nominal(), 7, rate);
    CHECK(alloy.martensite > plain.martensite + 0.3);
    CHECK(alloy.ferrite + alloy.pearlite < plain.ferrite + plain.pearlite);
    // somewhere between, the rates bring bainite
    bool any_bainite = false;
    for (double r = 0.2; r < 50; r *= 1.6) {
        any_bainite = any_bainite || kn::at_rate(qw::grade("4340").nominal(), 7, r).bainite > 0.2;
    }
    CHECK(any_bainite);
}

TEST_CASE(
    "a steel over its eutectoid makes no ferrite, and a path that stops above Ms none of "
    "the martensite") {
    kn::Phases bearing = kn::at_rate(qw::grade("52100").nominal(), 8, 0.1);
    CHECK(bearing.ferrite == 0);
    kn::Phases warm = kn::at_rate(qw::grade("4340").nominal(), 7, 50, 850, 400);
    CHECK(warm.martensite == 0);
    CHECK(warm.austenite > 0.5);
    CHECK_THROWS_AS(kn::at_rate(qw::grade("4340").nominal(), 7, 0), qw::InputError);
    CHECK_THROWS_AS(kn::at_rate(qw::grade("4340").nominal(), 7, 1, 25, 850), qw::InputError);
    CHECK_THROWS_AS(kn::transform(qw::grade("4340").nominal(), 7, {0}, {850}), qw::InputError);
}

TEST_CASE("Maynier's hardness of each phase") {
    Composition k = Composition::parse("0.40C 0.80Mn 0.25Si 1.0Cr 0.2Mo");
    kn::PhaseHardness h = kn::phase_hardness(k, 10);
    double lv = std::log10(36000.0);
    CHECK_THAT(h.martensite,
               WithinAbs(127 + 949 * 0.4 + 27 * 0.25 + 11 * 0.8 + 16 + 21 * lv, 1e-9));
    CHECK(h.martensite > h.bainite);
    CHECK(h.bainite > h.ferrite_pearlite);
    // faster cooling hardens every phase
    kn::PhaseHardness fast = kn::phase_hardness(k, 100);
    CHECK(fast.martensite > h.martensite);
    CHECK(fast.ferrite_pearlite > h.ferrite_pearlite);
    CHECK_THROWS_AS(kn::phase_hardness(k, 0), qw::InputError);
}

TEST_CASE("the hardness of a mix") {
    Composition k = qw::grade("4140").nominal();
    kn::Phases all_m{0, 0, 0, 1, 0};
    CHECK_THAT(kn::hardness(k, all_m, 50), WithinAbs(kn::phase_hardness(k, 50).martensite, 1e-12));
    kn::Phases half{0.25, 0.25, 0, 0.4, 0.1};
    kn::PhaseHardness h = kn::phase_hardness(k, 5);
    CHECK_THAT(kn::hardness(k, half, 5),
               WithinAbs(0.5 * h.ferrite_pearlite + 0.4 * h.martensite + 25, 1e-12));
    // a quench hardens 4140 to near its martensite, a slow cool leaves it soft
    double quenched = kn::hardness(k, kn::at_rate(k, 7, 100), 100);
    double annealed = kn::hardness(k, kn::at_rate(k, 7, 0.02), 0.02);
    CHECK(quenched > 600);
    CHECK(annealed < 260);
}
