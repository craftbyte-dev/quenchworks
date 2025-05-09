#include "quenchworks/toolsteel.hpp"

#include <algorithm>
#include <array>

#include "quenchworks/tempering.hpp"

namespace qw::toolsteel {
namespace {

// typical of the curves the makers publish for each grade, two tempers of two hours
constexpr std::array<double, 8> w1_t{150, 200, 260, 315, 370, 425, 480, 540};
constexpr std::array<double, 8> w1_h{64, 62, 60, 57, 53, 49, 45, 41};
constexpr std::array<double, 8> o1_t{150, 200, 260, 315, 370, 425, 480, 540};
constexpr std::array<double, 8> o1_h{63, 61, 59, 56, 53, 50, 46, 42};
constexpr std::array<double, 10> a2_t{150, 200, 260, 315, 370, 425, 480, 540, 595, 650};
constexpr std::array<double, 10> a2_h{62, 61, 59, 58, 57, 57, 56, 55, 50, 42};
constexpr std::array<double, 11> d2_t{150, 200, 260, 315, 370, 425, 480, 510, 540, 595, 650};
constexpr std::array<double, 11> d2_h{62, 61, 60, 58, 57, 57, 57, 58, 55, 48, 40};
constexpr std::array<double, 8> h13_t{425, 480, 510, 540, 565, 595, 620, 650};
constexpr std::array<double, 8> h13_h{53, 54, 55, 52, 50, 46, 42, 37};
constexpr std::array<double, 10> s7_t{150, 200, 260, 315, 370, 425, 480, 540, 595, 650};
constexpr std::array<double, 10> s7_h{59, 57, 56, 55, 54, 53, 52, 50, 46, 40};
constexpr std::array<double, 9> c440_t{150, 200, 260, 315, 370, 425, 480, 540, 595};
constexpr std::array<double, 9> c440_h{59, 58, 57, 56, 56, 56, 55, 52, 40};

constexpr std::array<Data, 7> table{{
    {"W1", 760, 815, "brine or water", 66, w1_t, w1_h},
    {"O1", 790, 815, "oil", 64, o1_t, o1_h},
    {"A2", 925, 980, "air", 63, a2_t, a2_h},
    {"D2", 980, 1025, "air", 63, d2_t, d2_h},
    {"H13", 995, 1040, "air or oil", 53, h13_t, h13_h},
    {"S7", 925, 955, "air or oil", 60, s7_t, s7_h},
    {"440C", 1010, 1065, "oil or air", 59, c440_t, c440_h},
}};

}  // namespace

std::span<const Data> all() {
    return table;
}

std::optional<Data> find(std::string_view grade) {
    for (const Data& d : table) {
        if (d.grade == grade) {
            return d;
        }
    }
    return std::nullopt;
}

std::optional<double> temperature_for(const Data& d, double hrc) {
    std::optional<double> best;
    for (double c = d.temperatures.front(); c <= d.temperatures.back() + 1e-9; c += 1) {
        if (tempered(d, curve_parameter(c)) >= hrc - 1e-9) {
            best = c;
        }
    }
    return best;
}

double curve_parameter(double celsius) {
    return tempering::combined({{celsius, 7200}, {celsius, 7200}});
}

double tempered(const Data& d, double parameter) {
    // the temperature that gives this parameter in the curve's own temper
    double celsius = tempering::temperature_for(parameter, 14400);
    std::span<const double> t = d.temperatures;
    std::span<const double> h = d.hardness;
    if (celsius <= t.front()) {
        return std::min(h.front(), d.quenched);
    }
    for (std::size_t i = 1; i < t.size(); ++i) {
        if (celsius <= t[i]) {
            double f = (celsius - t[i - 1]) / (t[i] - t[i - 1]);
            return h[i - 1] + f * (h[i] - h[i - 1]);
        }
    }
    return h.back();
}

}  // namespace qw::toolsteel
