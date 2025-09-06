#include <filesystem>
#include <map>
#include <set>
#include <sstream>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "quenchworks/cli.hpp"
#include "quenchworks/job.hpp"
#include "quenchworks/treat.hpp"

using Catch::Matchers::ContainsSubstring;
namespace fs = std::filesystem;

namespace {

std::string example(const std::string& name) {
    return std::string(QUENCHWORKS_EXAMPLES) + "/" + name;
}

}  // namespace

TEST_CASE("every example job reads and works through as it says") {
    // the axle is there to show a job that falls short; the rest are sound
    const std::map<std::string, bool> sound{
        {"austempered-clips.ini", true},  {"axle-induction.ini", true},
        {"bearing-races.ini", true},      {"blanking-die.ini", true},
        {"carbonitrided-pins.ini", true}, {"leaf-spring.ini", true},
        {"pinion-shafts.ini", true},      {"ring-gear.ini", true},
        {"spindle-nitrided.ini", true},   {"trailer-axle.ini", false}};
    std::size_t seen = 0;
    for (const auto& entry : fs::directory_iterator(QUENCHWORKS_EXAMPLES)) {
        if (entry.path().extension() != ".ini") {
            continue;
        }
        std::string name = entry.path().filename().string();
        INFO(name);
        REQUIRE(sound.count(name) == 1);
        qw::Job job = qw::load_job(entry.path().string());
        CHECK_FALSE(job.name.empty());
        qw::Treated t = qw::treat(job);
        CHECK(t.findings.empty() == sound.at(name));
        CHECK((job.surface || job.core));
        ++seen;
    }
    CHECK(seen == sound.size());
}

TEST_CASE("the axle falls short where its comment says") {
    qw::Treated t = qw::treat(qw::load_job(example("trailer-axle.ini")));
    bool core = false;
    for (const std::string& f : t.findings) {
        core = core || f.rfind("the core comes to", 0) == 0;
    }
    CHECK(core);
}

TEST_CASE("check over every example at once") {
    std::vector<std::string> words{"check"};
    for (const char* name :
         {"pinion-shafts.ini", "leaf-spring.ini", "bearing-races.ini", "trailer-axle.ini"}) {
        words.push_back(example(name));
    }
    std::istringstream in;
    std::ostringstream out;
    std::ostringstream err;
    int code = qw::cli::run(words, in, out, err);
    CHECK(code == qw::cli::findings);
    CHECK_THAT(out.str(), ContainsSubstring("job                          surface HRC"));
    CHECK_THAT(out.str(), ContainsSubstring("pinion shafts, order 4471"));
    CHECK_THAT(out.str(), ContainsSubstring("- trailer axle beam: the core comes to"));
    words.push_back("--json");
    std::ostringstream again;
    CHECK(qw::cli::run(words, in, again, err) == qw::cli::findings);
    CHECK_THAT(again.str(), ContainsSubstring("\"kind\": \"check\""));
}

namespace {

// Whether a text is one JSON object: it opens and closes with braces that balance, brackets
// included, outside the strings, and nothing follows but a newline.
bool one_object(const std::string& text) {
    if (text.empty() || text.front() != '{') {
        return false;
    }
    int depth = 0;
    bool quoted = false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        char c = text[i];
        if (quoted) {
            if (c == '\\') {
                ++i;
            } else if (c == '"') {
                quoted = false;
            }
            continue;
        }
        if (c == '"') {
            quoted = true;
        } else if (c == '{' || c == '[') {
            ++depth;
        } else if (c == '}' || c == ']') {
            if (--depth == 0) {
                return text.substr(i + 1) == "\n";
            }
        }
    }
    return false;
}

struct Reading {
    std::vector<std::string> words;
    std::string says;
};

}  // namespace

TEST_CASE("JSON objects are told from what is not one") {
    CHECK(one_object("{\"a\": [1, {\"b\": \"}\"}]}\n"));
    CHECK_FALSE(one_object("{\"a\": 1}\n{}\n"));
    CHECK_FALSE(one_object("{\"a\": [1}\n"));
    CHECK_FALSE(one_object("[1]\n"));
    CHECK_FALSE(one_object(""));
}

TEST_CASE("every example table reads through its command, as text and as JSON") {
    const std::vector<Reading> readings{
        {{"survey", example("furnace-4-survey.csv"), "--setpoint", "845C", "--from", "6"},
         "furnace"},
        {{"traverse", example("ring-gear-traverse.csv"), "--case", "0.8-1.2mm"}, "case"},
        {{"calibrate", "--size", "12.5mm", "--file", example("oil-probe-curve.csv")}, "probe"},
        {{"stats", example("shaft-hardness-checks.csv"), "--column", "hrc", "--range", "28-36HRC"},
         "Cpk"},
        {{"jominy", "4140", "--analysis", "0.41C 0.88Mn 0.24Si 0.98Cr 0.21Mo", "--file",
          example("heat-4471-jominy.csv")},
         "measured"},
    };
    std::set<std::string> tables;
    for (const auto& entry : fs::directory_iterator(QUENCHWORKS_EXAMPLES)) {
        if (entry.path().extension() == ".csv") {
            tables.insert(entry.path().filename().string());
        }
    }
    for (const Reading& r : readings) {
        INFO(r.words.front());
        std::istringstream in;
        std::ostringstream out;
        std::ostringstream err;
        CHECK(qw::cli::run(r.words, in, out, err) == 0);
        CHECK(err.str().empty());
        CHECK_THAT(out.str(), ContainsSubstring(r.says));
        std::vector<std::string> json = r.words;
        json.push_back("--json");
        std::ostringstream again;
        CHECK(qw::cli::run(json, in, again, err) == 0);
        CHECK(one_object(again.str()));
        CHECK_THAT(again.str(), ContainsSubstring("\"kind\": \"" + r.words.front() + "\""));
        for (const std::string& w : r.words) {
            tables.erase(fs::path(w).filename().string());
        }
    }
    // a table added to the examples wants a reading here
    CHECK(tables.empty());
}
