#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace qw::ini {

/// One [section] of a file and its keys, each remembered with the line it was given on.
class Section {
  public:
    Section(std::string name, int line, std::string written = "")
        : name_(std::move(name)),
          written_(written.empty() ? name_ : std::move(written)),
          line_(line) {}

    const std::string& name() const { return name_; }

    /// The name as the file wrote it, in its own case, for showing to people.
    const std::string& written() const { return written_; }
    int line() const { return line_; }

    bool has(const std::string& key) const { return values_.count(key) > 0; }

    /// The value of a key, or `fallback` when it is not given.
    std::string get(const std::string& key, const std::string& fallback = "") const;

    /// The line a key was given on, or the section's when it was not.
    int line(const std::string& key) const;

    /// The keys in the order written.
    const std::vector<std::string>& keys() const { return order_; }

    /// Refuses any key not among those named, saying which ones the section takes.
    void only(const std::vector<std::string>& allowed) const;

    /// Sets a key; a key given twice is refused at its second line.
    void set(const std::string& key, const std::string& value, int line);

  private:
    std::string name_;
    std::string written_;
    int line_;
    std::map<std::string, std::string> values_;
    std::map<std::string, int> lines_;
    std::vector<std::string> order_;
};

/// Reads an ini text: [section] lines, key = value lines, and comments. A comment is a line that
/// starts with ; or #, or the rest of a line after a ; or a "# " that follows a space. A key before
/// any section, a line that is neither, or a key given twice in a section is an InputError naming
/// its line. A byte order mark at the start is skipped. Keys and section names are lower case.
std::vector<Section> parse(std::string_view text);

/// The part of a line before its comment.
std::string uncomment(std::string_view line);

}  // namespace qw::ini
