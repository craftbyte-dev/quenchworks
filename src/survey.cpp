#include "quenchworks/survey.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include "quenchworks/error.hpp"

namespace qw::survey {
namespace {

constexpr std::array<FurnaceClass, 6> table{{
    {1, 3, 1.1},
    {2, 6, 1.7},
    {3, 8, 2.2},
    {4, 10, 2.2},
    {5, 14, 2.8},
    {6, 28, 5.6},
}};

}  // namespace

std::span<const FurnaceClass> classes() {
    return table;
}

const FurnaceClass& furnace_class(int number) {
    for (const FurnaceClass& c : table) {
        if (c.number == number) {
            return c;
        }
    }
    throw InputError("AMS 2750 has furnace classes 1 to 6, not " + std::to_string(number));
}

Result evaluate(const csv::Table& t, double setpoint, double from) {
    std::size_t time = t.column("time");
    std::vector<std::size_t> columns;
    for (std::size_t i = 0; i < t.heading().size(); ++i) {
        if (i != time) {
            columns.push_back(i);
        }
    }
    if (columns.empty()) {
        throw InputError("a survey has a column for each sensor besides the time");
    }
    Result r{};
    r.setpoint = setpoint;
    for (std::size_t c : columns) {
        r.sensors.push_back({t.heading()[c], std::numeric_limits<double>::infinity(),
                             -std::numeric_limits<double>::infinity()});
    }
    r.cold = std::numeric_limits<double>::infinity();
    r.hot = -std::numeric_limits<double>::infinity();
    for (std::size_t row = 0; row < t.size(); ++row) {
        if (t.number(row, time) < from) {
            continue;
        }
        ++r.readings;
        for (std::size_t i = 0; i < columns.size(); ++i) {
            double v = t.number(row, columns[i]);
            Sensor& s = r.sensors[i];
            s.least = std::min(s.least, v);
            s.most = std::max(s.most, v);
            if (v < r.cold) {
                r.cold = v;
                r.cold_sensor = s.name;
            }
            if (v > r.hot) {
                r.hot = v;
                r.hot_sensor = s.name;
            }
        }
    }
    if (r.readings == 0) {
        throw InputError("no readings fall in the soak");
    }
    double worst = std::max(r.hot - setpoint, setpoint - r.cold);
    for (const FurnaceClass& c : table) {
        if (worst <= c.uniformity + 1e-9) {
            r.achieved = c.number;
            break;
        }
    }
    return r;
}

bool accurate(int number, double control, double test) {
    return std::abs(control - test) <= furnace_class(number).accuracy + 1e-9;
}

int accuracy_class(const Accuracy& a) {
    double off = std::abs(a.difference());
    for (const FurnaceClass& c : table) {
        if (off <= c.accuracy + 1e-9) {
            return c.number;
        }
    }
    return 0;
}

}  // namespace qw::survey
