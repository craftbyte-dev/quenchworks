#include "quenchworks/austemper.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/error.hpp"
#include "quenchworks/grades.hpp"
#include "quenchworks/jominy.hpp"

using Catch::Matchers::WithinAbs;
namespace au = qw::austemper;
using qw::cooling::Shape;

TEST_CASE("austempering a thin spring steel part") {
    qw::Composition k = qw::grade("5160").nominal();
    au::Plan p = au::plan(k, 7, Shape::plate, 0.006, 347);
    CHECK(p.bath > p.ms);
    CHECK(p.bath < p.bs);
    CHECK(p.equalized > 0);
    CHECK(p.on_the_way < 0.05);
    CHECK(std::isfinite(p.bainite_starts));
    CHECK(p.bainite_ends > p.bainite_starts);
    CHECK_THAT(p.hardness,
               WithinAbs(qw::jominy::martensite_hrc(k.carbon()) - 0.1 * (347 - p.ms), 1e-9));
}

TEST_CASE("a heavy plain carbon section makes pearlite before it reaches the bath") {
    qw::Composition k = qw::grade("1080").nominal();
    au::Plan heavy = au::plan(k, 7, Shape::round, 0.060, 300);
    au::Plan thin = au::plan(k, 7, Shape::plate, 0.004, 300);
    CHECK(heavy.on_the_way > thin.on_the_way);
    CHECK(heavy.on_the_way > 0.05);
    CHECK(heavy.equalized > thin.equalized);
}

TEST_CASE("a hotter bath makes softer bainite faster") {
    qw::Composition k = qw::grade("5160").nominal();
    au::Plan low = au::plan(k, 7, Shape::plate, 0.006, 290);
    au::Plan high = au::plan(k, 7, Shape::plate, 0.006, 370);
    CHECK(high.hardness < low.hardness);
    CHECK(high.bainite_ends < low.bainite_ends);
    CHECK_THROWS_AS(au::plan(k, 7, Shape::plate, 0.006, 800), qw::InputError);
}
