#pragma once

#include "quenchworks/composition.hpp"

namespace qw::relief {

/// Larson and Miller's parameter, T (20 + log10 t) with T in kelvin and t in hours: stress relief
/// and creep, like tempering, trade time against temperature this way.
double larson_miller(double celsius, double seconds);

/// The share of the residual stress a relief of a Larson Miller parameter leaves, on the logistic
/// curve through the published relief data for carbon and low alloy steels: about half gone at
/// 16800, nearly all by 19000.
double remaining(double parameter);

/// The temperature range a steel is stress relieved in after welding or machining, degrees
/// Celsius: 595 to 650 C for carbon and carbon manganese steels, 650 to 705 C with chromium
/// and molybdenum, 675 to 760 C with 2% chromium or more.
struct Range {
    double low;
    double high;
};

Range range(const Composition& k);

/// The hold at temperature for a thickness, seconds, by the codes' hour for every 25 mm and
/// never less than an hour.
double hold(double thickness);

/// The fastest the part may be heated and cooled above 425 C, kelvin a second: 222 C an hour
/// times 25 mm over the thickness, no faster than 222 C an hour and no slower than needed, 55 C
/// an hour.
double rate_limit(double thickness);

}  // namespace qw::relief
