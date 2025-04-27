#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "quenchworks/composition.hpp"

namespace qw {

/// What a grade is bought for, which decides how it is treated.
enum class Use { through, carburizing, nitriding, spring, bearing, tool, stainless };

/// The word for a use, as "carburizing".
std::string_view label(Use use);

/// A steel as its standard specifies it: the least and the most of each element a heat may hold.
struct Grade {
    std::string_view name;
    std::string_view description;
    Use use;
    /// The least of each element, as an analysis.
    std::string_view low;
    /// The most of each element, as an analysis; an element missing here is held to nothing.
    std::string_view high;
    /// The ASTM grain size a fine grained heat of it is made to.
    double grain;
    /// What bar of it costs against plain 1018, from mill price lists.
    double price;

    Composition minimum() const;
    Composition maximum() const;

    /// The middle of the range, which is what a heat of it is taken to hold unless its
    /// certificate is given.
    Composition nominal() const;
};

/// Every grade the program knows, carbon steels first, then alloy, carburizing, nitriding,
/// spring, bearing, tool and stainless.
std::span<const Grade> grades();

/// The grade a name means, ignoring case, spaces, and an AISI or SAE in front of it; null when
/// there is none.
const Grade* find_grade(std::string_view name);

/// The grade a name means, or an InputError suggesting the nearest one.
const Grade& grade(std::string_view name);

/// The names of every grade, in the order of grades().
std::vector<std::string> grade_names();

}  // namespace qw
