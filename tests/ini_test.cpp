#include "quenchworks/ini.hpp"

#include <catch2/catch_test_macros.hpp>

#include "quenchworks/error.hpp"

namespace {

std::string message(std::string_view text) {
    try {
        qw::ini::parse(text);
    } catch (const qw::InputError& e) {
        return e.what();
    }
    return "";
}

}  // namespace

TEST_CASE("sections and keys") {
    auto s = qw::ini::parse(
        "# pinion shafts\n[Steel]\nGrade = 4140\ngrain = 7\n\n[austenitize]\ntemperature = 845 "
        "C\n");
    REQUIRE(s.size() == 2);
    CHECK(s[0].name() == "steel");
    CHECK(s[0].written() == "Steel");
    CHECK(s[1].written() == "austenitize");
    CHECK(s[0].get("grade") == "4140");
    CHECK(s[0].line("grain") == 4);
    CHECK(s[0].line("missing") == 2);
    CHECK(s[0].keys() == std::vector<std::string>{"grade", "grain"});
    CHECK(s[1].get("temperature") == "845 C");
    CHECK(s[1].get("time", "1 h") == "1 h");
    CHECK(s[0].has("grade"));
    CHECK_FALSE(s[0].has("time"));
}

TEST_CASE("a section may come more than once") {
    auto s = qw::ini::parse("[temper]\ntemperature = 550 C\n[temper]\ntemperature = 540 C\n");
    REQUIRE(s.size() == 2);
    CHECK(s[0].name() == s[1].name());
    CHECK(s[1].get("temperature") == "540 C");
    CHECK(s[1].line() == 3);
}

TEST_CASE("comments after a value, and a hash that belongs to it") {
    auto s = qw::ini::parse("[job]   # the order\nname = pinions ; rush\nheat = Heat #2\n");
    CHECK(s[0].get("name") == "pinions");
    CHECK(s[0].get("heat") == "Heat #2");
    CHECK(qw::ini::uncomment("a #") == "a ");
}

TEST_CASE("a byte order mark and Windows line ends") {
    auto s = qw::ini::parse("\xEF\xBB\xBF[steel]\r\ngrade = 8620\r\n");
    REQUIRE(s.size() == 1);
    CHECK(s[0].get("grade") == "8620");
}

TEST_CASE("only the keys a section takes") {
    auto s = qw::ini::parse("[quench]\nmedium = oil\ncolour = black\nagitaton = good\n");
    try {
        s[0].only({"medium", "agitation", "colour"});
        FAIL("no throw");
    } catch (const qw::InputError& e) {
        CHECK(std::string(e.what()) ==
              "line 4: [quench] has no key agitaton; did you mean agitation?");
    }
    try {
        s[0].only({"medium", "bath"});
        FAIL("no throw");
    } catch (const qw::InputError& e) {
        CHECK(std::string(e.what()) == "line 3: [quench] has no key colour; it takes medium, bath");
    }
}

TEST_CASE("mistakes say where they are") {
    CHECK(message("grade = 4140\n") == "line 1: a key before any [section]");
    CHECK(message("[steel\n") == "line 1: a section is written [name], not [steel");
    CHECK(message("[steel]\ngrade 4140\n") ==
          "line 2: a line is written key = value, not grade 4140");
    CHECK(message("[steel]\ngrade = 1\n\ngrade = 2\n") ==
          "line 4: grade is given twice in [steel]");
    CHECK(message("[steel]\n= 2\n") == "line 2: a line is written key = value, not = 2");
    CHECK(message("[]\n") == "line 1: a section is written [name], not []");
}
