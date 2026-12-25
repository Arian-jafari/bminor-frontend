#pragma once

#include <cstddef>
#include <ostream>
#include <string>

namespace bminor {

// line/column are 1-based. offset/length are into the source string.
struct Location {
  std::string file;
  int line = 1;
  int column = 1;
  std::size_t offset = 0;
  std::size_t length = 0;
};

inline std::ostream& operator<<(std::ostream& os, const Location& loc) {
  os << loc.file << ':' << loc.line << ':' << loc.column;
  return os;
}

}  // namespace bminor
