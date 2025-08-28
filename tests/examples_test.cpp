#include <filesystem>
#include <map>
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
