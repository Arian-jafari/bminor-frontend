#include "common/diagnostics.hpp"

#include <utility>

namespace bminor {

const char* to_string(Severity severity) {
  switch (severity) {
    case Severity::Note:
      return "note";
    case Severity::Info:
      return "info";
    case Severity::Warning:
      return "warning";
    case Severity::Error:
      return "error";
  }
  return "error";
}

void Diagnostics::error(Location location, std::string message) {
  add(Diagnostic{Severity::Error, std::move(location), std::move(message)});
}

void Diagnostics::warning(Location location, std::string message) {
  add(Diagnostic{Severity::Warning, std::move(location), std::move(message)});
}

void Diagnostics::note(Location location, std::string message) {
  add(Diagnostic{Severity::Note, std::move(location), std::move(message)});
}

void Diagnostics::add(Diagnostic diagnostic) {
  items_.push_back(std::move(diagnostic));
}

bool Diagnostics::has_errors() const {
  for (const auto& d : items_) {
    if (d.severity == Severity::Error) {
      return true;
    }
  }
  return false;
}

std::size_t Diagnostics::error_count() const {
  std::size_t n = 0;
  for (const auto& d : items_) {
    if (d.severity == Severity::Error) {
      ++n;
    }
  }
  return n;
}

void Diagnostics::clear() { items_.clear(); }

void Diagnostics::print(std::ostream& out) const {
  for (const auto& d : items_) {
    out << d.location << ": " << to_string(d.severity) << ": " << d.message << '\n';
  }
}

std::string json_string(const std::string& value) {
  const char* hex = "0123456789abcdef";
  std::string result = "\"";
  for (unsigned char c : value) {
    if (c == '"' || c == '\\') result += '\\';
    if (c < 32) {
      result += "\\u00";
      result += hex[c >> 4];
      result += hex[c & 15];
    } else {
      result += c;
    }
  }
  return result + '"';
}

void Diagnostics::print_json(std::ostream& out) const {
  out << '[';
  for (std::size_t i = 0; i < items_.size(); ++i) {
    const auto& d = items_[i];
    if (i) out << ',';
    out << "{\"severity\":" << json_string(to_string(d.severity))
        << ",\"message\":" << json_string(d.message)
        << ",\"file\":" << json_string(d.location.file)
        << ",\"line\":" << d.location.line << ",\"column\":" << d.location.column
        << ",\"length\":" << d.location.length << '}';
  }
  out << "]\n";
}

}  // namespace bminor
