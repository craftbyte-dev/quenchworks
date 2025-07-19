#include "quenchworks/purge.hpp"

#include <cmath>

#include "quenchworks/error.hpp"

namespace qw::purge {

double time_to(double volume, double flow, double from, double to) {
    if (!(volume > 0) || !(flow > 0)) {
        throw InputError("a chamber holds something and a purge flows");
    }
    if (!(from > to && to > 0 && from <= 1)) {
        throw InputError("a purge takes a share down from where it is to something less");
    }
    return volume / flow * std::log(from / to);
}

double volume_changes(double volume, double flow, double seconds) {
    if (!(volume > 0)) {
        throw InputError("a chamber holds something");
    }
    return flow * seconds / volume;
}

}  // namespace qw::purge
