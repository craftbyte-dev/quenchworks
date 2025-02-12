#include "args.hpp"

#include <cmath>
#include <string>

#include "quenchworks/error.hpp"
#include "quenchworks/text.hpp"

namespace qw::cli {

std::optional<std::string> Args::option(std::string_view name) {
    std::string key = "--" + std::string(name);
    for (std::size_t i = 0; i < words_.size(); ++i) {
        const std::string& w = words_[i];
        auto at = words_.begin() + static_cast<std::ptrdiff_t>(i);
        if (w == key) {
            if (i + 1 >= words_.size()) {
                throw UsageError(key + " needs a value");
            }
            std::string value = words_[i + 1];
            words_.erase(at, at + 2);
            return value;
        }
        if (w.size() > key.size() && w.compare(0, key.size(), key) == 0 && w[key.size()] == '=') {
            std::string value = w.substr(key.size() + 1);
            words_.erase(at);
            if (value.empty()) {
                throw UsageError(key + " needs a value");
            }
            return value;
        }
    }
    return std::nullopt;
}

std::optional<double> Args::number(std::string_view name) {
    auto value = option(name);
    if (!value) {
        return std::nullopt;
    }
    auto v = text::number(*value);
    if (!v) {
        throw UsageError("--" + std::string(name) + " takes a number, not " + *value);
    }
    return v;
}

std::optional<int> Args::whole(std::string_view name, int least, int most) {
    auto v = number(name);
    if (!v) {
        return std::nullopt;
    }
    if (!(*v >= least && *v <= most) || *v != std::floor(*v)) {
        throw UsageError("--" + std::string(name) + ": a whole number from " +
                         std::to_string(least) + " to " + std::to_string(most));
    }
    return static_cast<int>(*v);
}

std::optional<double> Args::quantity(std::string_view name, units::Kind kind) {
    auto value = option(name);
    if (!value) {
        return std::nullopt;
    }
    try {
        return units::parse(*value, kind);
    } catch (const InputError& e) {
        throw UsageError("--" + std::string(name) + ": " + e.detail());
    }
}

bool Args::flag(std::string_view name) {
    std::string key = "--" + std::string(name);
    for (std::size_t i = 0; i < words_.size(); ++i) {
        if (words_[i] == key) {
            words_.erase(words_.begin() + static_cast<std::ptrdiff_t>(i));
            return true;
        }
    }
    return false;
}

std::vector<std::string> Args::finish(std::size_t least, std::size_t most) {
    for (const auto& w : words_) {
        // a lone "-" is standard input and a negative number is a value
        if (w.size() > 1 && w[0] == '-' && !text::number(w)) {
            throw UsageError("no option " + w);
        }
    }
    if (words_.size() < least) {
        throw UsageError(least == 1 ? "give the file" : "too few words");
    }
    if (words_.size() > most) {
        throw UsageError("too many words: " + words_.back());
    }
    return words_;
}

}  // namespace qw::cli
