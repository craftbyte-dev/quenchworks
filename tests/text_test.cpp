#include "quenchworks/text.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "quenchworks/error.hpp"

using Catch::Matchers::WithinAbs;
namespace tx = qw::text;

TEST_CASE("trimming and splitting") {
    CHECK(tx::trim("  4140 steel \t\r") == "4140 steel");
    CHECK(tx::split("850, 870 ,900", ',') == std::vector<std::string>{"850", "870", "900"});
    CHECK(tx::split("a,,b", ',') == std::vector<std::string>{"a", "", "b"});
    CHECK(tx::split("  ", ',').empty());
    CHECK(tx::lower("AISI 4140H") == "aisi 4140h");
}

TEST_CASE("plain numbers and what is not one") {
    CHECK_THAT(*tx::number(" 12.5 "), WithinAbs(12.5, 1e-15));
    CHECK_THAT(*tx::number("-0.25"), WithinAbs(-0.25, 1e-15));
    CHECK_THAT(*tx::number("1.5e-3"), WithinAbs(0.0015, 1e-15));
    CHECK_THAT(*tx::number("+3."), WithinAbs(3, 1e-15));
    CHECK_THAT(*tx::number(".5"), WithinAbs(0.5, 1e-15));
    for (const char* bad : {"", "nan", "inf", "Infinity", "0x1p3", "1e", "1e999", "1.2.3", "12f",
                            "--1", "1 2", "."}) {
        INFO(bad);
        CHECK_FALSE(tx::number(bad).has_value());
    }
}

TEST_CASE("fixed places without a negative zero") {
    CHECK(tx::fixed(1.2345, 2) == "1.23");
    CHECK(tx::fixed(-0.0001, 2) == "0.00");
    CHECK(tx::fixed(-1.5, 1) == "-1.5");
    CHECK(tx::fixed(845, 0) == "845");
}

TEST_CASE("a table lines up its columns") {
    tx::Table t({"grade", "DI mm", "Ms C"});
    t.row({"1045", "21.3", "339"});
    t.row({"4340", "152.7", "-1"});
    t.row({"52100 bearing", "88.0", ""});
    CHECK(t.str() ==
          "grade          DI mm  Ms C\n"
          "1045            21.3   339\n"
          "4340           152.7    -1\n"
          "52100 bearing   88.0\n");
    CHECK_THROWS_AS(t.row({"too", "few"}), qw::InputError);
}

TEST_CASE("the distance between words, and the one nearest a word mistyped") {
    CHECK(tx::edit_distance("kitten", "sitting") == 3);
    CHECK(tx::edit_distance("", "di") == 2);
    CHECK(tx::edit_distance("temper", "temper") == 0);
    std::vector<std::string> commands{"temper", "jominy", "grades", "critical", "carburize"};
    CHECK(tx::nearest("tempre", commands) == "temper");
    CHECK(tx::nearest("jominey", commands) == "jominy");
    CHECK(tx::nearest("carburise", commands) == "carburize");
    CHECK(tx::nearest("Temper", commands) == std::nullopt);
    CHECK(tx::nearest("anneal", commands) == std::nullopt);
    // two equally near say nothing rather than guess
    CHECK(tx::nearest("ab", {"aa", "bb"}) == std::nullopt);
}

TEST_CASE("a table as comma separated values") {
    tx::Table t({"grade", "note"});
    t.row({"4140", "oil, then temper"});
    t.row({"D2", "say \"air\""});
    CHECK(t.csv() == "grade,note\n4140,\"oil, then temper\"\nD2,\"say \"\"air\"\"\"\n");
}
