#include "quenchworks/json.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>

#include "quenchworks/error.hpp"

using qw::json::Value;

TEST_CASE("an object keeps its keys in order") {
    Value v = Value::object();
    v.put("grade", "4140H").put("di_mm", 313.44).put("points", 5).put("boron", false);
    CHECK(v.str() ==
          "{\n  \"grade\": \"4140H\",\n  \"di_mm\": 313.44,\n  \"points\": 5,\n"
          "  \"boron\": false\n}\n");
    v.put("di_mm", 300.0);
    CHECK(v.str().find("\"grade\": \"4140H\",\n  \"di_mm\": 300.0") != std::string::npos);
}

TEST_CASE("arrays and nesting") {
    Value hardness = Value::array();
    hardness.add(0.0).add(0.287).add(1.009);
    Value v = Value::object();
    v.put("hardness", hardness).put("empty", Value::array()).put("none", Value::object());
    CHECK(v.str() ==
          "{\n  \"hardness\": [\n    0.0,\n    0.287,\n    1.009\n  ],\n  \"empty\": [],\n"
          "  \"none\": {}\n}\n");
}

TEST_CASE("what JSON cannot hold") {
    Value v = Value::array();
    v.add(std::nan("")).add(INFINITY).add(1e300);
    CHECK(v.str() == "[\n  null,\n  null,\n  1e+300\n]\n");
    CHECK(qw::json::quote("a \"b\"\n\\\x01") == "\"a \\\"b\\\"\\n\\\\\\u0001\"");
    CHECK_THROWS_AS(Value::array().put("k", 1), qw::InputError);
    CHECK_THROWS_AS(Value::object().add(1), qw::InputError);
}

TEST_CASE("a count is written as a count, a whole double with its point") {
    auto v = qw::json::Value::array();
    v.add(19).add(19.0).add(-3).add(0).add(27999.99999999).add(-1234567890.4);
    CHECK(v.str() == "[\n  19,\n  19.0,\n  -3,\n  0,\n  28000.0,\n  -1234567890.0\n]\n");
}

TEST_CASE("text is escaped as JSON wants") {
    auto v = qw::json::Value::array();
    v.add("tab\there")
        .add("two\nlines")
        .add("back\rup")
        .add("say \"so\" \\ there")
        .add(std::string("bell\x07"));
    CHECK(v.str() ==
          "[\n  \"tab\\there\",\n  \"two\\nlines\",\n  \"back\\rup\",\n"
          "  \"say \\\"so\\\" \\\\ there\",\n  \"bell\\u0007\"\n]\n");
}
