// Copyright (c) 2026 Jaume Puig. All rights reserved. See LICENSE.
// The message of a failed check, written printf-style as the XCTest messages
// were: Catch2 shows it with INFO or FAIL_CHECK.
#ifndef IABLIB_UNIT_TESTS_SELFCHECK_FORMAT_H
#define IABLIB_UNIT_TESTS_SELFCHECK_FORMAT_H
#include <cstdarg>
#include <cstdio>
#include <string>
#include <vector>
__attribute__((format(printf, 1, 2))) inline std::string
SelfcheckFormat(char const *iFormat, ...) {
  va_list arguments;
  va_start(arguments, iFormat);
  va_list measure;
  va_copy(measure, arguments);
  int const size = std::vsnprintf(nullptr, 0, iFormat, measure);
  va_end(measure);
  std::string text;
  if (size > 0) {
    std::vector<char> buffer(static_cast<std::size_t>(size) + 1);
    std::vsnprintf(buffer.data(), buffer.size(), iFormat, arguments);
    text.assign(buffer.data(), static_cast<std::size_t>(size));
  }
  va_end(arguments);
  return text;
}
#endif // #ifndef IABLIB_UNIT_TESTS_SELFCHECK_FORMAT_H
