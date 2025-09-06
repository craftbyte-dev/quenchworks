#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include "quenchworks/cli.hpp"
#include "quenchworks/job.hpp"

namespace {

std::string readme() {
    std::ifstream in(QUENCHWORKS_README);
    std::stringstream text;
    text << in.rdbuf();
    return text.str();
}

// every name in backquotes in the first cell of each row of the commands table
std::set<std::string> listed(const std::string& text) {
    std::set<std::string> out;
    std::istringstream lines(text);
    std::string line;
    bool in_table = false;
    while (std::getline(lines, line)) {
        if (line.rfind("| command |", 0) == 0) {
            in_table = true;
            continue;
        }
        if (in_table && line.rfind("|", 0) != 0) {
            break;
        }
        if (!in_table || line.rfind("| ---", 0) == 0) {
            continue;
        }
        std::string first = line.substr(1, line.find('|', 1) - 1);
        std::size_t at = 0;
        while ((at = first.find('`', at)) != std::string::npos) {
            std::size_t end = first.find('`', at + 1);
            out.insert(first.substr(at + 1, end - at - 1));
            at = end + 1;
        }
    }
    return out;
}

}  // namespace

TEST_CASE("the README's table names every command and no other") {
    std::set<std::string> in_readme = listed(readme());
    REQUIRE_FALSE(in_readme.empty());
    std::vector<std::string> all = qw::cli::all_commands();
    std::set<std::string> commands(all.begin(), all.end());
    for (const std::string& c : commands) {
        INFO(c);
        CHECK(in_readme.count(c) == 1);
    }
    for (const std::string& c : in_readme) {
        INFO(c);
        CHECK(commands.count(c) == 1);
    }
}

TEST_CASE("the README's job file reads") {
    std::string text = readme();
    std::size_t start = text.find("```ini\n");
    REQUIRE(start != std::string::npos);
    std::size_t end = text.find("```", start + 7);
    std::string ini = text.substr(start + 7, end - start - 7);
    qw::Job job = qw::read_job(ini);
    CHECK(job.grade == "4140");
    CHECK(job.tempers.size() == 1);
    CHECK(job.surface.has_value());
}

TEST_CASE("the README names every example") {
    std::string text = readme();
    std::size_t seen = 0;
    for (const auto& entry : std::filesystem::directory_iterator(QUENCHWORKS_EXAMPLES)) {
        std::string name = entry.path().filename().string();
        INFO(name);
        CHECK(text.find("`" + name + "`") != std::string::npos);
        ++seen;
    }
    CHECK(seen >= 15);
}
