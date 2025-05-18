#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace qw::csv {

/// A table read from comma separated text: a heading row and the rows under it, each row
/// remembered with the line it came from.
class Table {
  public:
    /// The column names, trimmed and in lower case.
    const std::vector<std::string>& heading() const { return heading_; }
    std::size_t size() const { return rows_.size(); }

    /// The column a name is in; an InputError naming the columns there are when none.
    std::size_t column(std::string_view name) const;

    /// Whether there is a column of that name.
    bool has(std::string_view name) const;

    /// The text of a cell.
    const std::string& text(std::size_t row, std::size_t column) const;

    /// A cell read as a plain number; an InputError naming its line and column when it is not.
    double number(std::size_t row, std::size_t column) const;

    /// The line a row came from.
    int line(std::size_t row) const { return lines_[row]; }

    friend Table parse(std::string_view text);

  private:
    std::vector<std::string> heading_;
    std::vector<std::vector<std::string>> rows_;
    std::vector<int> lines_;
};

/// Reads comma separated text. Fields may be quoted with double quotes, a doubled quote standing
/// for one; blank lines and lines starting with # are skipped; a byte order mark and Windows line
/// ends are taken in stride. Every row must have as many fields as the heading.
Table parse(std::string_view text);

/// Reads a file of it; an InputError naming the file when it cannot be read or has a mistake.
Table load(const std::string& path);

}  // namespace qw::csv
