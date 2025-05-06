#include "quenchworks/distortion.hpp"

#include <algorithm>
#include <array>

#include "quenchworks/error.hpp"
#include "quenchworks/text.hpp"

namespace qw::distortion {

std::string_view label(Risk r) {
    constexpr std::array<std::string_view, 3> words{"low", "moderate", "high"};
    return words[static_cast<std::size_t>(r)];
}

Cracking cracking(const Composition& k, double severity, double ms, double di, double size) {
    if (!(size > 0)) {
        throw InputError("a part has some size");
    }
    double c = k.carbon();
    bool water = severity >= 0.9;
    if (c >= 0.30 && water && di >= 1.5 * size) {
        return {Risk::high, "a water quench of a steel that hardens through in oil"};
    }
    if (c >= 0.55 && water) {
        return {Risk::high, "a water quench of " + text::fixed(c, 2) + "% carbon"};
    }
    if (c >= 0.35 && severity >= 0.6 && di >= size) {
        return {Risk::moderate, "a brisk quench of a steel that hardens the section through"};
    }
    if (ms < 200 && severity >= 0.4) {
        return {Risk::moderate, "martensite that starts late, at " + text::fixed(ms, 0) + " C"};
    }
    return {Risk::low, ""};
}

double austenite_volume(double carbon) {
    return 0.12282 + 0.00255 * carbon;
}

double martensite_volume(double carbon) {
    return 0.12708 + 0.00265 * carbon;
}

double annealed_volume(double carbon) {
    return 0.12708 + 0.00087 * carbon;
}

double growth(double carbon, double martensite, double austenite, double p) {
    if (!(martensite >= 0 && austenite >= 0 && martensite + austenite <= 1 + 1e-9)) {
        throw InputError(
            "the shares of martensite and austenite are each no less than nothing "
            "and no more than all of it together");
    }
    double before = annealed_volume(carbon);
    double tempered = std::clamp((p - 8000) / 10000, 0.0, 1.0);
    double m = martensite_volume(carbon) - (martensite_volume(carbon) - before) * tempered;
    double after = martensite * m + austenite * austenite_volume(carbon) +
                   (1 - martensite - austenite) * before;
    return (after - before) / before / 3;
}

}  // namespace qw::distortion
