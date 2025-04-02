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
