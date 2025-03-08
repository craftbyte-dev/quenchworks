#include "quenchworks/json.hpp"

#include <cmath>
#include <cstdio>
#include <string_view>

#include "quenchworks/error.hpp"

namespace qw::json {

Value Value::object() {
    Value v;
    v.kind_ = Kind::object;
    return v;
}

Value Value::array() {
    Value v;
    v.kind_ = Kind::array;
    return v;
}

Value::Value(double number) : kind_(Kind::number), number_(number) {}
Value::Value(int number) : kind_(Kind::integer), number_(number) {}
Value::Value(bool flag) : kind_(Kind::flag), flag_(flag) {}
Value::Value(std::string text) : kind_(Kind::text), text_(std::move(text)) {}
Value::Value(const char* text) : kind_(Kind::text), text_(text) {}

Value& Value::put(const std::string& key, Value v) {
    if (kind_ != Kind::object) {
        throw InputError("only an object has keys");
    }
    if (members_.find(key) == members_.end()) {
        keys_.push_back(key);
    }
    members_.insert_or_assign(key, std::move(v));
    return *this;
}

Value& Value::add(Value v) {
    if (kind_ != Kind::array) {
        throw InputError("only an array is added to");
    }
    items_.push_back(std::move(v));
    return *this;
}

std::string quote(std::string_view s) {
    std::string out = "\"";
    for (char c : s) {
        switch (c) {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\t':
                out += "\\t";
                break;
            case '\r':
                out += "\\r";
                break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\u%04x", static_cast<unsigned>(c));
                    out += buf;
                } else {
                    out += c;
                }
        }
    }
    return out + "\"";
}

void Value::write(std::string& out, int depth) const {
    std::string pad(static_cast<std::size_t>(depth + 1) * 2, ' ');
    std::string close(static_cast<std::size_t>(depth) * 2, ' ');
    switch (kind_) {
        case Kind::null:
            out += "null";
            return;
        case Kind::flag:
            out += flag_ ? "true" : "false";
            return;
        case Kind::text:
            out += quote(text_);
            return;
        case Kind::integer: {
            out += std::to_string(static_cast<long long>(number_));
            return;
        }
        case Kind::number: {
            if (!std::isfinite(number_)) {
                out += "null";
                return;
            }
            char buf[40];
            if (number_ == std::floor(number_) && std::abs(number_) < 1e15) {
                std::snprintf(buf, sizeof buf, "%.1f", number_);
            } else {
                std::snprintf(buf, sizeof buf, "%.10g", number_);
            }
            out += buf;
            // a double that rounds to a whole number at ten figures still reads as a double
            if (std::string_view(buf).find_first_of(".e") == std::string_view::npos) {
                out += ".0";
            }
            return;
        }
        case Kind::object:
            if (keys_.empty()) {
                out += "{}";
                return;
            }
            out += "{\n";
            for (std::size_t i = 0; i < keys_.size(); ++i) {
                out += pad + quote(keys_[i]) + ": ";
                members_.at(keys_[i]).write(out, depth + 1);
                out += i + 1 < keys_.size() ? ",\n" : "\n";
            }
            out += close + "}";
            return;
        case Kind::array:
            if (items_.empty()) {
                out += "[]";
                return;
            }
            out += "[\n";
            for (std::size_t i = 0; i < items_.size(); ++i) {
                out += pad;
                items_[i].write(out, depth + 1);
                out += i + 1 < items_.size() ? ",\n" : "\n";
            }
            out += close + "]";
            return;
    }
}

std::string Value::str() const {
    std::string out;
    write(out, 0);
    return out + "\n";
}

}  // namespace qw::json
