#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace qw::text {

/// Without spaces and tabs at either end.
std::string_view trim(std::string_view s);

/// The pieces between separators, each trimmed; an empty text gives no pieces.
std::vector<std::string> split(std::string_view s, char separator);

/// In lower case, for names compared without regard to it.
std::string lower(std::string_view s);

/// A number written plainly, digits with a point, a sign and an exponent, and nothing else
/// around it but spaces: no NaN, no infinity, no hexadecimal. Empty when it is not one.
std::optional<double> number(std::string_view s);

/// How many single letters must be added, taken away or changed to turn one word into another.
std::size_t edit_distance(std::string_view a, std::string_view b);

/// The candidate nearest a word that is not one of them, if one is near enough to be what was
/// meant: within a third of the word's letters and one more, and nearer than any other.
std::optional<std::string> nearest(std::string_view word,
                                   const std::vector<std::string>& candidates);

/// A number to so many places with no negative zero.
std::string fixed(double value, int places);

/// A table of rows printed in columns, the first row a heading: numbers are lined up on the right,
/// words on the left.
class Table {
  public:
    explicit Table(std::vector<std::string> heading);
    void row(std::vector<std::string> cells);
    std::string str() const;

    /// The table as comma separated values for a spreadsheet, the heading first; a cell holding a
    /// comma or a quote is quoted, its quotes doubled.
    std::string csv() const;

  private:
    std::vector<std::vector<std::string>> rows_;
};

}  // namespace qw::text
