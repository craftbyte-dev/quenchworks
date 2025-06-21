#include "quenchworks/grades.hpp"

#include <set>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "quenchworks/error.hpp"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::WithinAbs;
using qw::Element;

TEST_CASE("every grade reads, and its least never passes its most") {
    std::set<std::string> names;
    for (const qw::Grade& g : qw::grades()) {
        INFO(g.name);
        CHECK(names.insert(std::string(g.name)).second);
        qw::Composition lo = g.minimum();
        qw::Composition hi = g.maximum();
        for (std::size_t i = 0; i < qw::element_count; ++i) {
            auto e = static_cast<Element>(i);
            INFO(qw::symbol(e));
            CHECK(lo[e] <= hi[e]);
        }
        CHECK(lo.carbon() > 0);
        CHECK(g.grain >= 5);
        CHECK_FALSE(g.description.empty());
    }
    CHECK(names.size() == qw::grade_names().size());
}

TEST_CASE("a grade's nominal analysis is the middle of its range") {
    qw::Composition k = qw::grade("4140").nominal();
    CHECK_THAT(k.carbon(), WithinAbs(0.405, 1e-12));
    CHECK_THAT(k[Element::Mn], WithinAbs(0.875, 1e-12));
    CHECK_THAT(k[Element::Cr], WithinAbs(0.95, 1e-12));
    CHECK_THAT(k[Element::Mo], WithinAbs(0.20, 1e-12));
    // phosphorus is capped and not asked for, so a clean heat holds a third of the cap
    CHECK_THAT(k[Element::P], WithinAbs(0.035 / 3, 1e-12));
    CHECK_THAT(k[Element::Ni], WithinAbs(0, 1e-12));
    // boron is asked for in 10B21, so it is the middle of its range
    CHECK_THAT(qw::grade("10B21").nominal()[Element::B], WithinAbs(0.00175, 1e-12));
}

TEST_CASE("grades are found however they are written") {
    CHECK(qw::find_grade("4340")->name == "4340");
    CHECK(qw::find_grade("AISI 4340")->name == "4340");
    CHECK(qw::find_grade("sae4340")->name == "4340");
    CHECK(qw::find_grade("AISI/SAE 52100")->name == "52100");
    CHECK(qw::find_grade("d2")->name == "D2");
    CHECK(qw::find_grade("10 B 21")->name == "10B21");
    CHECK(qw::find_grade("aisi") == nullptr);
    CHECK(qw::find_grade("4155") == nullptr);
    CHECK(qw::grade("H13").use == qw::Use::tool);
    CHECK(qw::label(qw::grade("8620").use) == "carburizing");
    CHECK(qw::label(qw::Use::stainless) == "stainless");
}

TEST_CASE("an unknown grade is refused with the nearest one") {
    try {
        qw::grade("4104");
        FAIL("found 4104");
    } catch (const qw::InputError& e) {
        CHECK_THAT(e.what(), ContainsSubstring("no grade called 4104"));
    }
    try {
        qw::grade("SAE 52010");
        FAIL("found 52010");
    } catch (const qw::InputError& e) {
        CHECK_THAT(e.what(), ContainsSubstring("did you mean 52100?"));
    }
    try {
        qw::grade("mystery metal");
        FAIL("found a mystery");
    } catch (const qw::InputError& e) {
        CHECK_THAT(e.what(), ContainsSubstring("see quenchworks grades"));
    }
}

TEST_CASE("prices run from plain carbon steel to tool steel") {
    CHECK(qw::grade("1018").price == 1.0);
    for (const qw::Grade& g : qw::grades()) {
        INFO(g.name);
        CHECK(g.price >= 1.0);
        CHECK(g.price <= 10);
    }
    CHECK(qw::grade("4340").price > qw::grade("4140").price);
    CHECK(qw::grade("D2").price > qw::grade("O1").price);
}

TEST_CASE("the wider library") {
    CHECK(qw::grades().size() == 35);
    CHECK(qw::grade("300M").nominal()[Element::Si] > 1.5);
    CHECK(qw::grade("9260").use == qw::Use::spring);
    CHECK(qw::grade("4820").use == qw::Use::carburizing);
    CHECK(qw::grade("15B37").nominal()[Element::B] > 0.0005);
    // grades come carbon steels first and stainless last
    CHECK(qw::grades().front().name == "1018");
    CHECK(qw::grades().back().name == "440C");
    // a richer grade of the same family is dearer
    CHECK(qw::grade("4150").price > qw::grade("4140").price);
    CHECK(qw::grade("4820").price > qw::grade("4620").price);
}
