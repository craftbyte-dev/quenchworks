#include "quenchworks/composition.hpp"

#include <cctype>
#include <cmath>
#include <vector>

#include "quenchworks/error.hpp"
#include "quenchworks/text.hpp"

namespace qw {
namespace {

constexpr std::array<std::string_view, element_count> symbols{
    "C", "Mn", "Si", "Ni", "Cr", "Mo", "V", "Cu", "W", "Co", "Al", "Ti", "Nb", "B", "P", "S", "N"};

// the most of each a steel holds, in the order of Element
constexpr std::array<double, element_count> limits{2.1, 20, 5,   40,  30,  10,  6,   5,  20,
                                                   15,  2,  1.5, 1.5, 0.1, 0.5, 0.5, 0.5};

bool letters(std::string_view s) {
    if (s.empty()) {
        return false;
    }
    for (char ch : s) {
        if (!std::isalpha(static_cast<unsigned char>(ch))) {
            return false;
        }
    }
    return true;
}

// splits "0.40C" or "C0.40" into its symbol and number; empty when the word is neither
std::optional<std::pair<std::string, std::string>> joined(std::string_view w) {
    std::size_t i = 0;
    while (i < w.size() && std::isalpha(static_cast<unsigned char>(w[i]))) {
        ++i;
    }
    if (i > 0 && i < w.size()) {
        return std::make_pair(std::string(w.substr(0, i)), std::string(w.substr(i)));
    }
    std::size_t j = w.size();
    while (j > 0 && std::isalpha(static_cast<unsigned char>(w[j - 1]))) {
        --j;
    }
    if (j > 0 && j < w.size()) {
        return std::make_pair(std::string(w.substr(j)), std::string(w.substr(0, j)));
    }
    return std::nullopt;
}

}  // namespace

std::string_view symbol(Element e) {
    return symbols[static_cast<std::size_t>(e)];
}

std::optional<Element> element(std::string_view s) {
    std::string lowered = text::lower(text::trim(s));
    for (std::size_t i = 0; i < element_count; ++i) {
        if (text::lower(symbols[i]) == lowered) {
            return static_cast<Element>(i);
        }
    }
    return std::nullopt;
}

double most(Element e) {
    return limits[static_cast<std::size_t>(e)];
}

void Composition::set(Element e, double percent) {
    if (!(percent >= 0)) {
        throw InputError(std::string(symbol(e)) + " cannot be less than nothing");
    }
    if (percent > most(e)) {
        throw InputError(std::string(symbol(e)) + " at " + text::fixed(percent, 2) +
                         "% is more than a steel holds; the most is " + text::fixed(most(e), 1) +
                         "%");
    }
    pct_[static_cast<std::size_t>(e)] = percent;
}

double Composition::iron() const {
    double sum = 0;
    for (double p : pct_) {
        sum += p;
    }
    return 100 - sum;
}

double Composition::carbon_equivalent() const {
    const Composition& k = *this;
    return k[Element::C] + k[Element::Mn] / 6 +
           (k[Element::Cr] + k[Element::Mo] + k[Element::V]) / 5 +
           (k[Element::Ni] + k[Element::Cu]) / 15;
}

std::string Composition::str() const {
    std::string out;
    for (std::size_t i = 0; i < element_count; ++i) {
        double p = pct_[i];
        if (p == 0 && i != 0) {
            continue;
        }
        out += (out.empty() ? "" : " ") + text::fixed(p, p < 0.1 && p > 0 ? 3 : 2) +
               std::string(symbols[i]);
    }
    return out;
}

Composition Composition::parse(std::string_view input) {
    std::vector<std::string> words;
    std::string word;
    for (char ch : input) {
        if (ch == ' ' || ch == ',' || ch == '\t' || ch == '=') {
            if (!word.empty()) {
                words.push_back(word);
            }
            word.clear();
        } else {
            word += ch;
        }
    }
    if (!word.empty()) {
        words.push_back(word);
    }
    if (words.empty()) {
        throw InputError("an analysis needs at least its carbon, as 0.40C");
    }
    Composition k;
    std::array<bool, element_count> seen{};
    auto take = [&](const std::string& sym, const std::string& amount) {
        auto e = element(sym);
        if (!e) {
            std::vector<std::string> known(symbols.begin(), symbols.end());
            auto near = text::nearest(sym, known);
            throw InputError("no element " + sym + (near ? "; did you mean " + *near + "?" : ""));
        }
        auto v = text::number(amount);
        if (!v) {
            throw InputError(std::string(symbol(*e)) + " needs an amount in percent, not " +
                             amount);
        }
        std::size_t at = static_cast<std::size_t>(*e);
        if (seen[at]) {
            throw InputError(std::string(symbol(*e)) + " is given twice");
        }
        seen[at] = true;
        k.set(*e, *v);
    };
    for (std::size_t i = 0; i < words.size(); ++i) {
        const std::string& w = words[i];
        if (letters(w)) {
            // a symbol on its own takes the number after it
            if (i + 1 >= words.size() || letters(words[i + 1])) {
                throw InputError(w + " needs an amount in percent after it");
            }
            take(w, words[i + 1]);
            ++i;
        } else if (auto pair = joined(w)) {
            take(pair->first, pair->second);
        } else {
            throw InputError("cannot read " + w + " as an element and its amount");
        }
    }
    if (k.iron() < 50) {
        throw InputError("the elements add up to " + text::fixed(100 - k.iron(), 1) +
                         "%, too much for a steel");
    }
    return k;
}

}  // namespace qw
