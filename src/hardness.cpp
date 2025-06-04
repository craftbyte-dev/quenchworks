#include "quenchworks/hardness.hpp"

#include <array>
#include <cctype>
#include <cmath>
#include <span>

#include "quenchworks/error.hpp"
#include "quenchworks/text.hpp"

namespace qw::hardness {
namespace {

struct Row {
    double scale;
    double hv;
};

// ASTM E140 table 1, Rockwell C against Vickers, a row each whole number from 20 to 68
constexpr std::array<Row, 49> hrc_rows{{
    {20, 238}, {21, 243}, {22, 248}, {23, 254}, {24, 260}, {25, 266}, {26, 272},
    {27, 279}, {28, 286}, {29, 294}, {30, 302}, {31, 310}, {32, 318}, {33, 327},
    {34, 336}, {35, 345}, {36, 354}, {37, 363}, {38, 372}, {39, 382}, {40, 392},
    {41, 402}, {42, 412}, {43, 423}, {44, 434}, {45, 446}, {46, 458}, {47, 471},
    {48, 484}, {49, 498}, {50, 513}, {51, 528}, {52, 544}, {53, 560}, {54, 577},
    {55, 595}, {56, 613}, {57, 633}, {58, 653}, {59, 674}, {60, 697}, {61, 720},
    {62, 746}, {63, 772}, {64, 800}, {65, 832}, {66, 865}, {67, 900}, {68, 940},
}};

// Brinell with a carbide ball against Vickers, from the same tables, from HB 93 at 55 HRB to HB 739
// at 65 HRC
constexpr std::array<Row, 60> hb_rows{{
    {93, 98},   {100, 105}, {110, 116}, {119, 125}, {128, 135}, {137, 144}, {143, 150}, {154, 162},
    {167, 176}, {176, 185}, {185, 195}, {195, 205}, {205, 216}, {216, 228}, {226, 238}, {231, 243},
    {237, 248}, {243, 254}, {247, 260}, {253, 266}, {258, 272}, {264, 279}, {271, 286}, {279, 294},
    {286, 302}, {294, 310}, {301, 318}, {311, 327}, {319, 336}, {327, 345}, {336, 354}, {344, 363},
    {353, 372}, {362, 382}, {371, 392}, {381, 402}, {390, 412}, {400, 423}, {409, 434}, {421, 446},
    {432, 458}, {442, 471}, {455, 484}, {469, 498}, {481, 513}, {496, 528}, {512, 544}, {525, 560},
    {543, 577}, {560, 595}, {577, 613}, {595, 633}, {615, 653}, {634, 674}, {654, 697}, {670, 720},
    {688, 746}, {705, 772}, {722, 800}, {739, 832},
}};

// Rockwell A against Vickers, every ten HRC
constexpr std::array<Row, 6> hra_rows{{
    {60.5, 238},
    {65.3, 302},
    {70.4, 392},
    {75.9, 513},
    {81.2, 697},
    {85.6, 940},
}};

// ASTM E140 table 2, Rockwell B against Vickers for softer steel
constexpr std::array<Row, 19> hrb_rows{{
    {55, 98},  {60, 105}, {65, 116}, {70, 125}, {72, 130},  {74, 135}, {76, 139},
    {78, 144}, {80, 150}, {82, 156}, {84, 162}, {86, 169},  {88, 176}, {90, 185},
    {92, 195}, {94, 205}, {96, 216}, {98, 228}, {100, 240},
}};

std::span<const Row> rows(Scale s) {
    switch (s) {
        case Scale::hrc:
            return hrc_rows;
        case Scale::hb:
            return hb_rows;
        case Scale::hra:
            return hra_rows;
        case Scale::hrb:
            return hrb_rows;
        case Scale::hv:
            break;
    }
    return {};
}

double interpolate(std::span<const Row> t, double x, bool by_scale) {
    auto key = [&](const Row& r) { return by_scale ? r.scale : r.hv; };
    auto value = [&](const Row& r) { return by_scale ? r.hv : r.scale; };
    for (std::size_t i = 1; i < t.size(); ++i) {
        if (x <= key(t[i])) {
            double f = (x - key(t[i - 1])) / (key(t[i]) - key(t[i - 1]));
            return value(t[i - 1]) + f * (value(t[i]) - value(t[i - 1]));
        }
    }
    return value(t.back());
}

}  // namespace

std::string_view name(Scale s) {
    constexpr std::array<std::string_view, 5> names{"HRC", "HV", "HB", "HRA", "HRB"};
    return names[static_cast<std::size_t>(s)];
}

std::optional<Scale> scale(std::string_view n) {
    std::string w = text::lower(text::trim(n));
    // a Vickers load, as HV10 or HV30, says how the reading was made, not what it is
    if (w.size() > 2 && w.compare(0, 2, "hv") == 0 &&
        w.find_first_not_of("0123456789.", 2) == std::string::npos) {
        return Scale::hv;
    }
    if (w == "hrc")
        return Scale::hrc;
    if (w == "hv")
        return Scale::hv;
    if (w == "hb" || w == "hbw" || w == "bhn")
        return Scale::hb;
    if (w == "hra")
        return Scale::hra;
    if (w == "hrb" || w == "hrbw")
        return Scale::hrb;
    return std::nullopt;
}

double least(Scale s) {
    return s == Scale::hv ? 85 : rows(s).front().scale;
}

double most(Scale s) {
    return s == Scale::hv ? 940 : rows(s).back().scale;
}

Reading parse(std::string_view input) {
    std::string t(text::trim(input));
    std::size_t first_letter = 0;
    while (first_letter < t.size() && !std::isalpha(static_cast<unsigned char>(t[first_letter]))) {
        ++first_letter;
    }
    std::string number_part;
    std::string scale_part;
    if (first_letter == 0) {
        // the scale first, as "HRC 45"
        std::size_t space = t.find(' ');
        if (space == std::string::npos) {
            throw InputError("a hardness is a number and its scale, as 45 HRC, not " + t);
        }
        scale_part = t.substr(0, space);
        number_part = t.substr(space + 1);
    } else {
        number_part = t.substr(0, first_letter);
        scale_part = t.substr(first_letter);
    }
    auto v = text::number(number_part);
    auto s = scale(scale_part);
    if (!v || !s) {
        throw InputError("a hardness is a number and its scale, as 45 HRC, not " + t);
    }
    if (*v < least(*s) || *v > most(*s)) {
        throw InputError(text::fixed(*v, 1) + " " + std::string(name(*s)) +
                         " is off the scale, which E140 reads from " + text::fixed(least(*s), 0) +
                         " to " + text::fixed(most(*s), 0));
    }
    return {*v, *s};
}

double to_vickers(const Reading& r) {
    if (r.value < least(r.scale) || r.value > most(r.scale) || std::isnan(r.value)) {
        throw InputError(str(r.value, r.scale) + " is off its scale");
    }
    if (r.scale == Scale::hv) {
        return r.value;
    }
    return interpolate(rows(r.scale), r.value, true);
}

std::optional<double> from_vickers(double hv, Scale s) {
    if (s == Scale::hv) {
        return hv;
    }
    std::span<const Row> t = rows(s);
    if (!(hv >= t.front().hv && hv <= t.back().hv)) {
        return std::nullopt;
    }
    return interpolate(t, hv, false);
}

std::optional<double> convert(const Reading& r, Scale to) {
    return from_vickers(to_vickers(r), to);
}

double tensile(double hv) {
    return 3.3 * hv * 1e6;
}

std::string hrc_text(double hv, std::string_view below) {
    auto v = from_vickers(hv, Scale::hrc);
    return v ? text::fixed(*v, 1) : std::string(below);
}

std::string str(double value, Scale s) {
    int places = s == Scale::hv || s == Scale::hb ? 0 : 1;
    return text::fixed(value, places) + " " + std::string(name(s));
}

double rockwell_depth(const Reading& r) {
    switch (r.scale) {
        case Scale::hrc:
        case Scale::hra:
            return (100 - r.value) * 2e-6;
        case Scale::hrb:
            return (130 - r.value) * 2e-6;
        default:
            throw InputError("only a Rockwell reading has a Rockwell depth");
    }
}

double vickers_diagonal(double hv, double load_kgf) {
    if (!(hv > 0) || !(load_kgf > 0)) {
        throw InputError("a Vickers reading has some hardness under some load");
    }
    return std::sqrt(1.8544 * load_kgf / hv) / 1000;
}

double least_thickness(const Reading& r, double load_kgf) {
    if (r.scale == Scale::hv) {
        return 1.5 * vickers_diagonal(r.value, load_kgf);
    }
    if (r.scale == Scale::hb) {
        throw InputError("a Brinell reading's piece is judged by its ball and load, not here");
    }
    return 10 * rockwell_depth(r);
}

double cylinder_correction(const Reading& r, double diameter) {
    if (r.scale != Scale::hrc && r.scale != Scale::hra) {
        throw InputError("the cylinder correction is given for Rockwell C and A");
    }
    if (!(diameter > 0)) {
        throw InputError("a cylinder has some diameter");
    }
    double mm = diameter * 1000;
    return 0.006 * (100 - r.value) * (100 - r.value) / mm;
}

}  // namespace qw::hardness
