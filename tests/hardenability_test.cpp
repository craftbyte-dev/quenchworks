#include "quenchworks/hardenability.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;
using qw::Composition;
using qw::Element;

constexpr double inch = 0.0254;

TEST_CASE("A255's carbon base runs on without a step") {
    CHECK_THAT(qw::carbon_base(0.20), WithinAbs(0.108 * inch, 1e-12));
    CHECK_THAT(qw::carbon_base(0.40), WithinAbs((0.171 + 0.0004 + 0.0424) * inch, 1e-12));
    for (double c : {0.39, 0.55, 0.65, 0.75}) {
        INFO(c);
        CHECK_THAT(qw::carbon_base(c - 1e-9), WithinRel(qw::carbon_base(c + 1e-9), 0.01));
    }
    CHECK(qw::carbon_base(1.0) == qw::carbon_base(0.90));
    CHECK_THROWS_AS(qw::carbon_base(0), qw::InputError);
}

TEST_CASE("each element's multiplying factor") {
    CHECK_THAT(qw::multiplying_factor(Element::Mn, 0.75), WithinAbs(3.4999750, 1e-9));
    CHECK_THAT(qw::multiplying_factor(Element::Mn, 1.20), WithinAbs(4.99996, 1e-9));
    CHECK_THAT(qw::multiplying_factor(Element::Mn, 1.50), WithinAbs(6.53, 1e-9));
    CHECK_THAT(qw::multiplying_factor(Element::Cr, 1.0), WithinAbs(3.16, 1e-12));
    CHECK_THAT(qw::multiplying_factor(Element::Mo, 0.25), WithinAbs(1.75, 1e-12));
    CHECK_THAT(qw::multiplying_factor(Element::Ni, 1.8), WithinAbs(1.6534, 1e-12));
    CHECK_THAT(qw::multiplying_factor(Element::Si, 0.25), WithinAbs(1.175, 1e-12));
    CHECK_THAT(qw::multiplying_factor(Element::Cu, 0.2), WithinAbs(1.073, 1e-12));
    CHECK_THAT(qw::multiplying_factor(Element::V, 0.1), WithinAbs(1.173, 1e-12));
    CHECK(qw::multiplying_factor(Element::P, 0.03) == 1);
}

TEST_CASE("the ideal diameter of 4140 is the base times its factors") {
    Composition k = Composition::parse("0.40C 0.875Mn 0.25Si 0.95Cr 0.20Mo");
    qw::Hardenability h = qw::ideal_diameter(k);
    double expected = qw::carbon_base(0.40) * (3.3333 * 0.875 + 1) * 1.175 * 3.052 * 1.6;
    CHECK_THAT(h.di, WithinAbs(expected, 1e-12));
    CHECK_THAT(h.di / inch, WithinAbs(4.80, 0.01));
    CHECK(h.factors.size() == 4);
    CHECK(h.factors[0].first == Element::Mn);
    CHECK(h.boron == 1);
    CHECK(h.grain == 1);
    CHECK(h.notes.empty());
}

TEST_CASE("boron multiplies a low carbon steel most") {
    Composition plain = Composition::parse("0.20C 0.85Mn");
    Composition treated = Composition::parse("0.20C 0.85Mn 0.002B");
    qw::Hardenability p = qw::ideal_diameter(plain);
    qw::Hardenability b = qw::ideal_diameter(treated);
    CHECK_THAT(b.boron, WithinAbs(1 + 1.5 * 0.7, 1e-12));
    CHECK_THAT(b.di / p.di, WithinAbs(2.05, 1e-12));
    // boron under 5 ppm does nothing
    CHECK(qw::ideal_diameter(Composition::parse("0.20C 0.85Mn 0.0003B")).boron == 1);
    // nor in a steel past 0.9% carbon
    CHECK(qw::ideal_diameter(Composition::parse("1.0C 0.3Mn 0.002B")).boron == 1);
}

TEST_CASE("a coarser grain hardens deeper") {
    Composition k = qw::grade("1045").nominal();
    double fine = qw::ideal_diameter(k, 8).di;
    double usual = qw::ideal_diameter(k, 7).di;
    double coarse = qw::ideal_diameter(k, 5).di;
    CHECK(coarse > usual);
    CHECK(usual > fine);
    CHECK_THAT(coarse / usual, WithinAbs(1.197, 0.001));
    CHECK_THROWS_AS(qw::ideal_diameter(k, 0.5), qw::InputError);
    CHECK_THROWS_AS(qw::ideal_diameter(k, 13), qw::InputError);
}

TEST_CASE("amounts past A255's ranges are capped and said so") {
    qw::Hardenability h = qw::ideal_diameter(qw::grade("D2").nominal());
    REQUIRE(h.notes.size() >= 2);
    CHECK_THAT(h.notes[0], ContainsSubstring("carbon over 0.90%"));
    bool chromium = false;
    for (const auto& n : h.notes) {
        chromium = chromium || n == "Cr over 1.75% is taken at 1.75%";
    }
    CHECK(chromium);
    // 4340 sits inside every range
    CHECK(qw::ideal_diameter(qw::grade("4340").nominal()).notes.empty());
    // more alloy never hardens less
    double lean = qw::ideal_diameter(qw::grade("8640").nominal()).di;
    double rich = qw::ideal_diameter(qw::grade("4340").nominal()).di;
    CHECK(rich > lean);
}
