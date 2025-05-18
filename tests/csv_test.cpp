#include "quenchworks/csv.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "quenchworks/error.hpp"

using Catch::Matchers::ContainsSubstring;
namespace cv = qw::csv;

namespace {

std::string message(std::string_view text) {
    try {
        cv::parse(text);
    } catch (const qw::InputError& e) {
        return e.what();
    }
    return "";
}

}  // namespace

TEST_CASE("a table with a heading, comments and quotes") {
    cv::Table t = cv::parse(
        "\xEF\xBB\xBF# survey of furnace 4\r\nPosition, Reading C\r\n\r\nfront left, 846.5\r\n"
        "\"back, top\", 851\r\n\"say \"\"hi\"\"\",849.0\r\n");
    CHECK(t.heading() == std::vector<std::string>{"position", "reading c"});
    REQUIRE(t.size() == 3);
    CHECK(t.text(0, 0) == "front left");
    CHECK(t.text(1, 0) == "back, top");
    CHECK(t.text(2, 0) == "say \"hi\"");
    CHECK(t.number(0, t.column("Reading C")) == 846.5);
    CHECK(t.line(1) == 5);
    CHECK(t.has("position"));
    CHECK_FALSE(t.has("depth"));
}

TEST_CASE("mistakes in a table say where they are") {
    CHECK(message("a,b\n1\n") == "line 2: a row has 1 fields where the heading has 2");
    CHECK(message("a,b\n\"1,2\n") == "line 2: a quote is opened and not closed");
    CHECK(message("# nothing\n\n") == "a table needs a heading row");
    cv::Table t = cv::parse("depth,hv\n0.1,six hundred\n0.2,\n");
    CHECK_THROWS_WITH(t.number(0, 1), "line 2: hv is a number, not six hundred");
    CHECK_THROWS_WITH(t.number(1, 1), "line 3: hv is a number, not nothing");
    CHECK_THROWS_WITH(t.column("load"),
                      ContainsSubstring("no column load; the columns are depth, hv"));
    CHECK_THROWS_AS(cv::load("no/such/table.csv"), qw::InputError);
}
