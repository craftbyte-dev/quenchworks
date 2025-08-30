// Every reader is fed random text, some of it close to what it takes, and must either read it or
// refuse it with an InputError: never crash, never throw anything else, never hang.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <random>
#include <sstream>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include "quenchworks/cli.hpp"
#include "quenchworks/composition.hpp"
#include "quenchworks/csv.hpp"
#include "quenchworks/error.hpp"
#include "quenchworks/hardness.hpp"
#include "quenchworks/ini.hpp"
#include "quenchworks/job.hpp"
#include "quenchworks/treat.hpp"
#include "quenchworks/units.hpp"

namespace {

// random text from pieces a reader is likely to see, and bytes it is not
std::string noise(std::mt19937& rng, const std::vector<std::string>& pieces, int length) {
    std::uniform_int_distribution<int> kind(0, 3);
    std::uniform_int_distribution<std::size_t> pick(0, pieces.size() - 1);
    std::uniform_int_distribution<int> byte(0, 255);
    std::string out;
    for (int i = 0; i < length; ++i) {
        switch (kind(rng)) {
            case 0:
                out += static_cast<char>(byte(rng));
                break;
            case 1:
                out += ' ';
                break;
            default:
                out += pieces[pick(rng)];
        }
    }
    return out;
}

struct Tally {
    int read = 0;
    int refused = 0;
};

// anything but an InputError or a ProcessError escapes and fails the test
template <typename Read>
Tally survives(Read read, const std::vector<std::string>& pieces, unsigned seed, int length) {
    std::mt19937 rng(seed);
    Tally t;
    for (int i = 0; i < 500; ++i) {
        std::string text = noise(rng, pieces, length);
        try {
            read(text);
            ++t.read;
        } catch (const qw::InputError&) {
            ++t.refused;
        } catch (const qw::ProcessError&) {
            ++t.refused;
        }
    }
    CHECK(t.refused > 0);
    return t;
}

}  // namespace

TEST_CASE("compositions") {
    Tally tally =
        survives([](const std::string& t) { qw::Composition::parse(t); },
                 {"0.40C ", "0.8Mn ", "Cr=1 ", ",", "Fe", "2.5C", "-", "Mo 0.2 ", "x"}, 38101, 3);
    CHECK(tally.read > 0);
}

TEST_CASE("hardness readings") {
    Tally tally =
        survives([](const std::string& t) { qw::hardness::parse(t); },
                 {"45", "HRC", "HV10", "HB", " ", "68.5", "-", "HRB", "1e3", "."}, 38102, 4);
    CHECK(tally.read > 0);
}

TEST_CASE("quantities with their units") {
    survives(
        [](const std::string& t) {
            qw::units::parse(t, qw::units::Kind::temperature);
            qw::units::parse(t, qw::units::Kind::length);
        },
        {"845", "C", "F", "mm", "in", "-", "1e", "nan", ".", "K"}, 38103, 4);
}

TEST_CASE("ini text") {
    Tally tally =
        survives([](const std::string& t) { qw::ini::parse(t); },
                 {"[", "]", "=", "\n", "steel", "grade", ";", "#", "4140", "\r\n"}, 38104, 30);
    CHECK(tally.read > 0);
}

TEST_CASE("job files") {
    survives(
        [](const std::string& t) { qw::read_job(t); },
        {"[steel]\n", "grade = 4140\n", "[part]\n", "size = 30 mm\n", "[austenitize]\n",
         "temperature = 845 C\n", "[quench]\n", "medium = oil\n", "[temper]\n", "time = 2 h\n",
         "[require]\n", "surface = 28-34 HRC\n", "[carburize]\n", "potential = 1\n", "=", "\n"},
        38105, 14);
}

TEST_CASE("comma separated tables") {
    survives(
        [](const std::string& t) {
            qw::csv::Table table = qw::csv::parse(t);
            for (std::size_t r = 0; r < table.size(); ++r) {
                for (std::size_t c = 0; c < table.heading().size(); ++c) {
                    table.number(r, c);
                }
            }
        },
        {"depth", "hv", ",", "\n", "\"", "0.1", "700", "#", "\"\""}, 38106, 20);
}

TEST_CASE("a whole job read from noise either works or is refused") {
    std::mt19937 rng(38107);
    std::vector<std::string> sizes{"5 mm", "30 mm", "0.5 in", "200 mm"};
    std::vector<std::string> grades{"4140", "8620", "1045", "D2", "52100", "135M"};
    std::vector<std::string> media{"oil", "water", "polymer", "fast oil", "brine"};
    for (int i = 0; i < 40; ++i) {
        std::string text = "[steel]\ngrade = " + grades[rng() % grades.size()] +
                           "\n[part]\nsize = " + sizes[rng() % sizes.size()] +
                           "\n[austenitize]\ntemperature = " + std::to_string(780 + rng() % 300) +
                           " C\n[quench]\nmedium = " + media[rng() % media.size()] +
                           "\n[temper]\ntemperature = " + std::to_string(150 + rng() % 550) +
                           " C\n";
        try {
            qw::treat(qw::read_job(text));
        } catch (const qw::InputError&) {
        } catch (const qw::ProcessError&) {
        }
    }
    SUCCEED("forty random jobs worked through or were refused");
}

TEST_CASE("job files with every kind of section") {
    survives([](const std::string& t) { qw::treat(qw::read_job(t)); },
             {"[steel]\ngrade = 4140\n",
              "[steel]\ngrade = 1018\n",
              "[part]\nsize = 20 mm\n",
              "method = kinetics\n",
              "[austenitize]\ntemperature = 845 C\n",
              "[quench]\nmedium = polymer\n",
              "concentration = 20\n",
              "delay = 5 s\n",
              "[temper]\ntemperature = 550 C\n",
              "[carburize]\ntemperature = 925 C\n",
              "time = 4 h\n",
              "potential = 0.9\n",
              "ammonia = 3%\n",
              "[nitride]\n",
              "kn = 2\n",
              "temperature = 520 C\n",
              "[austemper]\n",
              "[induction]\n",
              "frequency = 30 kHz\n",
              "depth = 2 mm\n",
              "[require]\n",
              "grain = 6\n",
              "retained = 20%\n",
              "=",
              "\n"},
             38108, 16);
}

TEST_CASE("comma separated commands fed random tables") {
    std::mt19937 rng(38109);
    std::vector<std::string> cells{"0", "0.5", "845", "850", "700",
                                   "x", "",    "-1",  "1e9", "\"a,b\""};
    std::uniform_int_distribution<std::size_t> pick(0, cells.size() - 1);
    std::string path = "quenchworks-test-noise.csv";
    for (int i = 0; i < 30; ++i) {
        for (const char* head : {"time,a,b\n", "depth,hv\n", "hrc\n", "distance,hrc\n"}) {
            {
                std::ofstream out(path);
                out << head;
                int columns = static_cast<int>(std::count(head, head + std::strlen(head), ',')) + 1;
                for (int r = 0; r < 6; ++r) {
                    for (int c = 0; c < columns; ++c) {
                        out << (c ? "," : "") << cells[pick(rng)];
                    }
                    out << "\n";
                }
            }
            std::vector<std::vector<std::string>> commands{
                {"survey", path, "--setpoint", "845C"},
                {"traverse", path},
                {"stats", path},
                {"jominy", "4140", "--file", path},
                {"calibrate", "--size", "12mm", "--file", path}};
            for (auto words : commands) {
                std::istringstream in;
                std::ostringstream out;
                std::ostringstream err;
                int code = qw::cli::run(words, in, out, err);
                CHECK(code >= 0);
                CHECK(code <= 3);
            }
        }
    }
    // and a good table among them still reads
    {
        std::ofstream out(path);
        out << "depth,hv\n0.1,700\n0.3,650\n0.6,560\n1.0,450\n1.5,400\n2.0,395\n";
    }
    std::istringstream in;
    std::ostringstream out;
    std::ostringstream err;
    CHECK(qw::cli::run({"traverse", path}, in, out, err) == qw::cli::ok);
    std::remove(path.c_str());
}
