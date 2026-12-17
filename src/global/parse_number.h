// -----------------------------------------------------------------------------
//  Football Management Project
//  Copyright (c) 2025 - 2026 Flavio Milinanni. All Rights Reserved.
//
//  This file is part of the Football Management Project.
//  See the LICENSE file in the project root.
// -----------------------------------------------------------------------------

#pragma once

#include <charconv>

#ifdef FM_IOS
#include <cerrno>
#include <cstdlib>
#include <string>
#endif

/**
 * std::from_chars for float and double. Apple's C++ library for iOS has no
 * floating-point overloads, so that build goes through strtod (the game never
 * changes the C locale, so the decimal separator stays a point).
 */
template <class T>
std::from_chars_result parseFloating(const char* first, const char* last,
                                     T& value)
{
#ifdef FM_IOS
  // strtod accepts a leading space or plus sign; from_chars does not.
  if (first == last || *first == '+' || *first == ' ' || *first == '\t' ||
      *first == '\n' || *first == '\r')
  {
    return {first, std::errc::invalid_argument};
  }
  const std::string text(first, last);
  char* end = nullptr;
  errno = 0;
  const double parsed = std::strtod(text.c_str(), &end);
  if (end == text.c_str()) return {first, std::errc::invalid_argument};
  const char* stop = first + (end - text.c_str());
  if (errno == ERANGE) return {stop, std::errc::result_out_of_range};
  value = static_cast<T>(parsed);
  return {stop, std::errc{}};
#else
  return std::from_chars(first, last, value);
#endif
}
