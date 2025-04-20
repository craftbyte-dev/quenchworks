#pragma once

#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace qw::svg {

/// A line drawn on a chart.
struct Series {
    std::string name;
    std::vector<double> x;
    std::vector<double> y;
    /// A colour SVG knows, as "#1f6f8b".
    std::string colour = "#1f6f8b";
    bool dashed = false;
};

/// A level marked across a chart, as the hardness of half martensite.
struct Level {
    double y;
    std::string name;
};

/// An x-y chart drawn as SVG, 720 by 480, with ticks at round numbers, a log axis for x when
/// asked, and a legend. A limit left as NaN is taken from the data.
struct Chart {
    std::string title;
    std::string x_label;
    std::string y_label;
    bool log_x = false;
    double x_min = std::numeric_limits<double>::quiet_NaN();
    double x_max = std::numeric_limits<double>::quiet_NaN();
    double y_min = std::numeric_limits<double>::quiet_NaN();
    double y_max = std::numeric_limits<double>::quiet_NaN();
    std::vector<Series> series;
    std::vector<Level> levels;

    /// The chart as a whole SVG document. Throws InputError when there is nothing to draw, or a
    /// log axis would take a value of nothing or less.
    std::string str() const;
};

/// Round numbers from `low` to `high` to put ticks at: steps of 1, 2 or 5 times a power of ten,
/// about `wanted` of them.
std::vector<double> ticks(double low, double high, int wanted = 6);

/// Text made safe to put in SVG.
std::string escape(const std::string& text);

}  // namespace qw::svg
