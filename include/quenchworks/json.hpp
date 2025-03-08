#pragma once

#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace qw::json {

/// A JSON value built up in memory and written out with two space indents. Objects keep their
/// keys in the order they were put. A number that is not finite is written as null. A double is
/// always written with a point, as 19.0, and an int never is, so a count reads as a count.
class Value {
  public:
    static Value object();
    static Value array();
    Value(double number);
    Value(int number);
    Value(bool flag);
    Value(std::string text);
    Value(const char* text);

    /// Sets a key of an object; the key's place is where it was first put.
    Value& put(const std::string& key, Value v);
    /// Adds to an array.
    Value& add(Value v);

    std::string str() const;

  private:
    enum class Kind { null, number, integer, flag, text, object, array };
    Value() = default;
    void write(std::string& out, int depth) const;

    Kind kind_ = Kind::null;
    double number_ = 0;
    bool flag_ = false;
    std::string text_;
    std::vector<std::string> keys_;
    std::map<std::string, Value> members_;
    std::vector<Value> items_;
};

/// A string written as JSON, quoted and escaped.
std::string quote(std::string_view s);

}  // namespace qw::json
