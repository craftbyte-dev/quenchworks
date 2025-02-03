#include "quenchworks/composition.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "quenchworks/error.hpp"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::WithinAbs;
using qw::Composition;
using qw::Element;

TEST_CASE("an analysis reads in every way a certificate writes one") {
    Composition a = Composition::parse("0.40C 0.85Mn 0.25Si 1.80Ni 0.80Cr 0.25Mo");
    Composition b = Composition::parse("C0.40, Mn0.85, Si0.25, Ni1.80, Cr0.80, Mo0.25");
    Composition c = Composition::parse("C=0.40 Mn=0.85 Si=0.25 Ni=1.80 Cr=0.80 Mo=0.25");
    Composition d = Composition::parse("c 0.40 mn 0.85 si .25 ni 1.8 cr 0.8 mo 0.25");
    CHECK(a == b);
    CHECK(a == c);
    CHECK(a == d);
    CHECK_THAT(a.carbon(), WithinAbs(0.40, 1e-12));
    CHECK_THAT(a[Element::Ni], WithinAbs(1.80, 1e-12));
    CHECK_THAT(a[Element::V], WithinAbs(0, 1e-12));
    CHECK_THAT(a.iron(), WithinAbs(95.65, 1e-9));
}

TEST_CASE("an analysis is written back carbon first in a fixed order") {
    Composition k = Composition::parse("0.25Mo 0.0005B 0.80Cr 0.40C 0.85Mn");
    CHECK(k.str() == "0.40C 0.85Mn 0.80Cr 0.25Mo 0.001B");
    CHECK(Composition::parse(k.str()).str() == k.str());
    CHECK(Composition::parse("0.05Mn 0C").str() == "0.00C 0.050Mn");
}

TEST_CASE("the IIW carbon equivalent") {
    // 4140: 0.40 + 0.875/6 + (0.95 + 0.20)/5 = 0.7758
    Composition k = Composition::parse("0.40C 0.875Mn 0.95Cr 0.20Mo");
    CHECK_THAT(k.carbon_equivalent(), WithinAbs(0.40 + 0.875 / 6 + 1.15 / 5, 1e-12));
    // a plain carbon steel is its carbon and a sixth of its manganese
    CHECK_THAT(Composition::parse("0.20C 0.60Mn").carbon_equivalent(), WithinAbs(0.30, 1e-12));
}

TEST_CASE("symbols in any case and their element") {
    CHECK(qw::element("mn") == Element::Mn);
    CHECK(qw::element(" NB ") == Element::Nb);
    CHECK_FALSE(qw::element("Fe").has_value());
    CHECK(qw::symbol(Element::Mo) == "Mo");
    for (std::size_t i = 0; i < qw::element_count; ++i) {
        auto e = static_cast<Element>(i);
        CHECK(qw::element(qw::symbol(e)) == e);
        CHECK(qw::most(e) > 0);
    }
}

TEST_CASE("what an analysis cannot say") {
    auto refuses = [](const char* text, const char* why) {
        INFO(text);
        try {
            Composition::parse(text);
            FAIL("read " << text);
        } catch (const qw::InputError& e) {
            CHECK_THAT(e.what(), ContainsSubstring(why));
        }
    };
    refuses("", "at least its carbon");
    refuses("0.40C 0.40C", "given twice");
    refuses("0.40C Mn=0.8 mn 0.7", "given twice");
    refuses("0.40C 0.8Mnn", "did you mean Mn?");
    refuses("0.40C 0.8Mm", "no element Mm");
    refuses("0.40C 1.0Fe", "no element Fe");
    refuses("2.5C", "more than a steel holds");
    refuses("C -0.1", "less than nothing");
    refuses("0.40C Cr", "needs an amount");
    refuses("0.40C Cr Mo 0.2", "needs an amount");
    refuses("0.40C 1.2.3Mn", "needs an amount in percent, not 1.2.3");
    refuses("0.40C 0.8", "cannot read 0.8");
    refuses("0.40C 30Cr 20Mn 5Si", "too much for a steel");
}

TEST_CASE("setting one element") {
    Composition k;
    k.set(Element::C, 1.0);
    k.set(Element::Cr, 1.45);
    CHECK(k.str() == "1.00C 1.45Cr");
    CHECK_THROWS_AS(k.set(Element::B, 0.5), qw::InputError);
    CHECK_THROWS_AS(k.set(Element::Mn, std::nan("")), qw::InputError);
    CHECK(k.str() == "1.00C 1.45Cr");
}
