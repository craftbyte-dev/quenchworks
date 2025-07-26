#include "quenchworks/text.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "quenchworks/error.hpp"

namespace qw::text {

std::string_view trim(std::string_view s) {
    std::size_t a = 0;
    std::size_t b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) {
        ++a;
    }
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) {
        --b;
    }
    return s.substr(a, b - a);
}

std::vector<std::string> split(std::string_view s, char separator) {
    std::vector<std::string> out;
    if (trim(s).empty()) {
        return out;
    }
    std::size_t start = 0;
    while (true) {
        std::size_t at = s.find(separator, start);
        out.emplace_back(trim(s.substr(start, at == std::string_view::npos ? s.npos : at - start)));
        if (at == std::string_view::npos) {
            break;
        }
        start = at + 1;
    }
    return out;
}

std::string lower(std::string_view s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

std::optional<double> number(std::string_view s) {
    std::string_view t = trim(s);
    // a sign, digits with at most one point among them, then perhaps an exponent
    std::size_t i = 0;
    if (i < t.size() && (t[i] == '+' || t[i] == '-')) {
        ++i;
    }
    std::size_t digits = 0;
    bool point = false;
    for (; i < t.size(); ++i) {
        if (std::isdigit(static_cast<unsigned char>(t[i]))) {
            ++digits;
        } else if (t[i] == '.' && !point) {
            point = true;
        } else {
            break;
        }
    }
    if (digits == 0) {
        return std::nullopt;
    }
    if (i < t.size() && (t[i] == 'e' || t[i] == 'E')) {
        std::size_t j = i + 1;
        if (j < t.size() && (t[j] == '+' || t[j] == '-')) {
            ++j;
        }
        std::size_t exp = 0;
        while (j < t.size() && std::isdigit(static_cast<unsigned char>(t[j]))) {
            ++j;
            ++exp;
        }
        if (exp == 0) {
            return std::nullopt;
        }
        i = j;
    }
    if (i != t.size()) {
        return std::nullopt;
    }
    std::string copy(t);
    double v = std::strtod(copy.c_str(), nullptr);
    if (!std::isfinite(v)) {
        return std::nullopt;
    }
    return v;
}

std::size_t edit_distance(std::string_view a, std::string_view b) {
    // Levenshtein's distance, a row at a time
    std::vector<std::size_t> row(b.size() + 1);
    for (std::size_t j = 0; j <= b.size(); ++j) {
        row[j] = j;
    }
    for (std::size_t i = 1; i <= a.size(); ++i) {
        std::size_t diagonal = row[0];
        row[0] = i;
        for (std::size_t j = 1; j <= b.size(); ++j) {
            std::size_t above = row[j];
            row[j] =
                std::min({row[j] + 1, row[j - 1] + 1, diagonal + (a[i - 1] == b[j - 1] ? 0 : 1)});
            diagonal = above;
        }
    }
    return row[b.size()];
}

std::optional<std::string> nearest(std::string_view word,
                                   const std::vector<std::string>& candidates) {
    std::string lowered = lower(word);
    // near enough is a third of the word's letters and one more, so a swapped pair is caught
    std::size_t best = word.size() / 3 + 2;
    std::optional<std::string> found;
    bool tied = false;
    for (const std::string& c : candidates) {
        std::size_t d = text::edit_distance(lowered, lower(c));
        if (d < best) {
            best = d;
            found = c;
            tied = false;
        } else if (d == best && found) {
            tied = true;
        }
    }
    if (tied || (found && text::edit_distance(lowered, lower(*found)) == 0)) {
        return std::nullopt;
    }
    return found;
}

std::string fixed(double value, int places) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.*f", places, value);
    std::string s = buf;
    // a value that rounds to nothing is shown without its sign
    if (s[0] == '-' && s.find_first_not_of("-0.") == std::string::npos) {
        s.erase(0, 1);
    }
    return s;
}

std::string Table::csv() const {
    std::string out;
    for (const auto& row : rows_) {
        for (std::size_t c = 0; c < row.size(); ++c) {
            const std::string& cell = row[c];
            if (cell.find_first_of(",\"") != std::string::npos) {
                std::string quoted = "\"";
                for (char ch : cell) {
                    quoted += ch == '"' ? std::string("\"\"") : std::string(1, ch);
                }
                out += quoted + "\"";
            } else {
                out += cell;
            }
            out += c + 1 < row.size() ? "," : "\n";
        }
    }
    return out;
}

Table::Table(std::vector<std::string> heading) {
    rows_.push_back(std::move(heading));
}

void Table::row(std::vector<std::string> cells) {
    if (cells.size() != rows_.front().size()) {
        throw InputError("a table's row has as many cells as its heading");
    }
    rows_.push_back(std::move(cells));
}

std::string Table::str() const {
    std::size_t n = rows_.front().size();
    std::vector<std::size_t> width(n, 0);
    std::vector<bool> numeric(n, true);
    for (std::size_t r = 0; r < rows_.size(); ++r) {
        for (std::size_t c = 0; c < n; ++c) {
            width[c] = std::max(width[c], rows_[r][c].size());
            if (r > 0 && !rows_[r][c].empty() && !number(rows_[r][c])) {
                numeric[c] = false;
            }
        }
    }
    std::string out;
    for (const auto& row : rows_) {
        std::string line;
        for (std::size_t c = 0; c < n; ++c) {
            std::string pad(width[c] - row[c].size(), ' ');
            line += (c ? "  " : "") + (numeric[c] ? pad + row[c] : row[c] + pad);
        }
        while (!line.empty() && line.back() == ' ') {
            line.pop_back();
        }
        out += line + "\n";
    }
    return out;
}

}  // namespace qw::text
