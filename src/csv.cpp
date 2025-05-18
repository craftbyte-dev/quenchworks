#include "quenchworks/csv.hpp"

#include <fstream>
#include <sstream>

#include "quenchworks/error.hpp"
#include "quenchworks/text.hpp"

namespace qw::csv {
namespace {

std::vector<std::string> fields(std::string_view line, int at) {
    std::vector<std::string> out;
    std::string field;
    bool quoted = false;
    bool was_quoted = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (quoted) {
            if (c == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') {
                    field += '"';
                    ++i;
                } else {
                    quoted = false;
                }
            } else {
                field += c;
            }
        } else if (c == '"') {
            quoted = true;
            was_quoted = true;
        } else if (c == ',') {
            out.push_back(was_quoted ? field : std::string(text::trim(field)));
            field.clear();
            was_quoted = false;
        } else {
            field += c;
        }
    }
    if (quoted) {
        throw InputError("a quote is opened and not closed", at);
    }
    out.push_back(was_quoted ? field : std::string(text::trim(field)));
    return out;
}

}  // namespace

std::size_t Table::column(std::string_view name) const {
    std::string want = text::lower(name);
    for (std::size_t i = 0; i < heading_.size(); ++i) {
        if (heading_[i] == want) {
            return i;
        }
    }
    std::string list;
    for (const std::string& h : heading_) {
        list += (list.empty() ? "" : ", ") + h;
    }
    throw InputError("no column " + std::string(name) + "; the columns are " + list);
}

bool Table::has(std::string_view name) const {
    std::string want = text::lower(name);
    for (const std::string& h : heading_) {
        if (h == want) {
            return true;
        }
    }
    return false;
}

const std::string& Table::text(std::size_t row, std::size_t col) const {
    return rows_.at(row).at(col);
}

double Table::number(std::size_t row, std::size_t col) const {
    auto v = text::number(text(row, col));
    if (!v) {
        throw InputError(heading_.at(col) + " is a number, not " +
                             (text(row, col).empty() ? std::string("nothing") : text(row, col)),
                         lines_.at(row));
    }
    return *v;
}

Table parse(std::string_view input) {
    if (input.substr(0, 3) == "\xEF\xBB\xBF") {
        input.remove_prefix(3);
    }
    Table t;
    int at = 0;
    std::size_t start = 0;
    while (start <= input.size()) {
        std::size_t end = input.find('\n', start);
        std::string_view raw = input.substr(start, end == input.npos ? input.npos : end - start);
        start = end == input.npos ? input.size() + 1 : end + 1;
        ++at;
        std::string_view line = text::trim(raw);
        if (line.empty() || line[0] == '#') {
            continue;
        }
        std::vector<std::string> f = fields(line, at);
        if (t.heading_.empty()) {
            for (std::string& h : f) {
                h = text::lower(h);
            }
            t.heading_ = std::move(f);
            continue;
        }
        if (f.size() != t.heading_.size()) {
            throw InputError("a row has " + std::to_string(f.size()) +
                                 " fields where the heading has " +
                                 std::to_string(t.heading_.size()),
                             at);
        }
        t.rows_.push_back(std::move(f));
        t.lines_.push_back(at);
    }
    if (t.heading_.empty()) {
        throw InputError("a table needs a heading row");
    }
    return t;
}

Table load(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw InputError("cannot read " + path);
    }
    std::ostringstream text;
    text << in.rdbuf();
    try {
        return parse(text.str());
    } catch (const InputError& e) {
        throw e.from(path);
    }
}

}  // namespace qw::csv
