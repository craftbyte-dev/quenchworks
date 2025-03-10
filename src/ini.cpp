#include "quenchworks/ini.hpp"

#include <string>

#include "quenchworks/error.hpp"
#include "quenchworks/text.hpp"

namespace qw::ini {

std::string Section::get(const std::string& key, const std::string& fallback) const {
    auto it = values_.find(key);
    return it == values_.end() ? fallback : it->second;
}

int Section::line(const std::string& key) const {
    auto it = lines_.find(key);
    return it == lines_.end() ? line_ : it->second;
}

void Section::only(const std::vector<std::string>& allowed) const {
    for (const std::string& k : order_) {
        bool known = false;
        for (const std::string& a : allowed) {
            known = known || a == k;
        }
        if (!known) {
            std::string list;
            for (const std::string& a : allowed) {
                list += (list.empty() ? "" : ", ") + a;
            }
            auto near = text::nearest(k, allowed);
            throw InputError("[" + name_ + "] has no key " + k +
                                 (near ? "; did you mean " + *near + "?" : "; it takes " + list),
                             line(k));
        }
    }
}

void Section::set(const std::string& key, const std::string& value, int at) {
    if (has(key)) {
        throw InputError(key + " is given twice in [" + name_ + "]", at);
    }
    values_[key] = value;
    lines_[key] = at;
    order_.push_back(key);
}

std::string uncomment(std::string_view line) {
    for (std::size_t i = 1; i < line.size(); ++i) {
        char before = line[i - 1];
        if (before != ' ' && before != '\t') {
            continue;
        }
        bool hash = line[i] == '#' && (i + 1 == line.size() || line[i + 1] == ' ');
        if (line[i] == ';' || hash) {
            return std::string(line.substr(0, i));
        }
    }
    return std::string(line);
}

std::vector<Section> parse(std::string_view text) {
    if (text.substr(0, 3) == "\xEF\xBB\xBF") {
        text.remove_prefix(3);
    }
    std::vector<Section> out;
    int at = 0;
    std::size_t start = 0;
    while (start <= text.size()) {
        std::size_t end = text.find('\n', start);
        std::string_view raw = text.substr(start, end == text.npos ? text.npos : end - start);
        start = end == text.npos ? text.size() + 1 : end + 1;
        ++at;
        std::string_view row = text::trim(raw);
        if (row.empty() || row[0] == ';' || row[0] == '#') {
            continue;
        }
        std::string line(text::trim(uncomment(row)));
        if (line.front() == '[') {
            if (line.back() != ']' || line.size() < 3) {
                throw InputError("a section is written [name], not " + line, at);
            }
            std::string name(text::trim(line.substr(1, line.size() - 2)));
            out.emplace_back(text::lower(name), at, name);
            continue;
        }
        std::size_t eq = line.find('=');
        if (eq == std::string::npos || eq == 0) {
            throw InputError("a line is written key = value, not " + line, at);
        }
        if (out.empty()) {
            throw InputError("a key before any [section]", at);
        }
        out.back().set(text::lower(text::trim(line.substr(0, eq))),
                       std::string(text::trim(line.substr(eq + 1))), at);
    }
    return out;
}

}  // namespace qw::ini
