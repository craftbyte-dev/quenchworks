#include "quenchworks/basket.hpp"

#include <catch2/catch_test_macros.hpp>

#include "quenchworks/error.hpp"

namespace bk = qw::basket;

TEST_CASE("round parts in a basket") {
    // 30 mm pins 100 mm long in a 600 by 400 by 300 basket, 10 mm apart: stood on end 10 across,
    // 15 along and 2 high make 300; laid down 10 across, 5 along and 7 high make 350
    bk::Fill f = bk::fill(0.6, 0.4, 0.3, 0.030, 0.100, 0.010);
    CHECK(f.way == bk::Way::lying);
    CHECK(f.across == 10);
    CHECK(f.along == 5);
    CHECK(f.layers == 7);
    CHECK(f.count() == 350);
    // short stubs stand
    bk::Fill stubs = bk::fill(0.6, 0.4, 0.3, 0.030, 0.040, 0.010);
    CHECK(stubs.way == bk::Way::standing);
    CHECK(stubs.count() == 10 * 15 * 6);
    // long shafts only lie down
    bk::Fill shafts = bk::fill(0.6, 0.4, 0.3, 0.030, 0.500, 0.010);
    CHECK(shafts.way == bk::Way::lying);
    CHECK(shafts.along == 1);
    CHECK(shafts.layers == 7);
}

TEST_CASE("the gap a quench needs") {
    CHECK(bk::least_gap(0.006) == 0.005);
    CHECK(bk::least_gap(0.060) == 0.020);
    // asked for no gap, the parts still get the least
    bk::Fill tight = bk::fill(0.6, 0.4, 0.3, 0.030, 0.100, 0);
    CHECK(tight.across == 10);
    CHECK_THROWS_AS(bk::fill(0.6, 0.4, 0.3, 0.5, 0.7, 0.01), qw::InputError);
    CHECK_THROWS_AS(bk::fill(0, 0.4, 0.3, 0.03, 0.1, 0.01), qw::InputError);
}
