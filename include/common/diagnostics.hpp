#pragma once

#include "common/location.hpp"

#include <ostream>
#include <string>
#include <vector>

namespace bminor {

enum class Severity {
  Note,
  Info,
  Warning,
  Error,
};

struct Diagnostic {
  Severity severity = Severity::Error;
  Location location;
  std::string message;
};

// Collect errors without stopping the analysis.
class Diagnostics {
 public:
  void error(Location location, std::string message);
  void warning(Location location, std::string message);
  void note(Location location, std::string message);

  void add(Diagnostic diagnostic);

  bool has_errors() const;
  std::size_t error_count() const;
  const std::vector<Diagnostic>& all() const { return items_; }

  void clear();

  // Prints: file:line:col: error: message
  void print(std::ostream& out) const;
  void print_json(std::ostream& out) const;

 private:
  std::vector<Diagnostic> items_;
};

const char* to_string(Severity severity);
std::string json_string(const std::string& value);

}  // namespace bminor
