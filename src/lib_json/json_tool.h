// Copyright 2007-2010 Baptiste Lepilleur and The JsonCpp Authors
// Distributed under MIT license, or public domain if desired and
// recognized in your jurisdiction.
// See file LICENSE for detail or copy at http://jsoncpp.sourceforge.net/LICENSE

#ifndef LIB_JSONCPP_JSON_TOOL_H_INCLUDED
#define LIB_JSONCPP_JSON_TOOL_H_INCLUDED

#if !defined(JSON_IS_AMALGAMATION)
#include <json/config.h>
#endif

// Also support old flag NO_LOCALE_SUPPORT
#ifdef NO_LOCALE_SUPPORT
#define JSONCPP_NO_LOCALE_SUPPORT
#endif

#ifndef JSONCPP_NO_LOCALE_SUPPORT
#include <clocale>
#endif

/* This header provides common string manipulation support, such as UTF-8,
 * portable conversion from/to string...
 *
 * It is an internal header that must not be exposed.
 */

namespace Json {
static inline char getDecimalPoint() {
#ifdef JSONCPP_NO_LOCALE_SUPPORT
  return '\0';
#else
  struct lconv* lc = localeconv();
  return lc ? *(lc->decimal_point) : '\0';
#endif
}

/// Appends a unicode code-point encoded as UTF-8 directly into result.
static inline void appendCodePointToUTF8(String& result, unsigned int cp) {
  char buf[4];
  size_t len = 0;

  // based on description from http://en.wikipedia.org/wiki/UTF-8
  if (cp <= 0x7f) {
    buf[0] = static_cast<char>(cp);
    len = 1;
  } else if (cp <= 0x7FF) {
    buf[1] = static_cast<char>(0x80 | (0x3f & cp));
    buf[0] = static_cast<char>(0xC0 | (0x1f & (cp >> 6)));
    len = 2;
  } else if (cp <= 0xFFFF) {
    buf[2] = static_cast<char>(0x80 | (0x3f & cp));
    buf[1] = static_cast<char>(0x80 | (0x3f & (cp >> 6)));
    buf[0] = static_cast<char>(0xE0 | (0xf & (cp >> 12)));
    len = 3;
  } else if (cp <= 0x10FFFF) {
    buf[3] = static_cast<char>(0x80 | (0x3f & cp));
    buf[2] = static_cast<char>(0x80 | (0x3f & (cp >> 6)));
    buf[1] = static_cast<char>(0x80 | (0x3f & (cp >> 12)));
    buf[0] = static_cast<char>(0xF0 | (0x7 & (cp >> 18)));
    len = 4;
  }
  if (len > 0) {
    result.append(buf, len);
  }
}

enum {
  /// Constant that specify the size of the buffer that must be passed to
  /// uintToString.
  uintToStringBufferSize = 3 * sizeof(LargestUInt) + 1
};

// Defines a char buffer for use with uintToString().
typedef char UIntToStringBuffer[uintToStringBufferSize];

/** Converts an unsigned integer to string using two-digit lookup and 32-bit
 * narrowing to avoid slow 64-bit divisions on 32-bit targets.
 * @param value Unsigned integer to convert to string
 * @param current Input/Output string buffer.
 *        Must have at least uintToStringBufferSize chars free.
 */
static inline void uintToString(LargestUInt value, char*& current) {
  static const char digits200[201] = "0001020304050607080910111213141516171819"
                                     "2021222324252627282930313233343536373839"
                                     "4041424344454647484950515253545556575859"
                                     "6061626364656667686970717273747576777879"
                                     "8081828384858687888990919293949596979899";
  *--current = 0;
#if defined(JSON_HAS_INT64)
  while (value > static_cast<LargestUInt>(0xFFFFFFFFUL)) {
    unsigned int const rem = static_cast<unsigned int>(value % 100U) * 2U;
    value /= 100U;
    *--current = digits200[rem + 1U];
    *--current = digits200[rem];
  }
#endif
  unsigned int v32 = static_cast<unsigned int>(value);
  while (v32 >= 100U) {
    unsigned int const rem = (v32 % 100U) * 2U;
    v32 /= 100U;
    *--current = digits200[rem + 1U];
    *--current = digits200[rem];
  }
  if (v32 < 10U) {
    *--current = static_cast<char>('0' + v32);
  } else {
    unsigned int const rem = v32 * 2U;
    *--current = digits200[rem + 1U];
    *--current = digits200[rem];
  }
}

/** Change '.' to the current locale's decimal point in buffer.
 *
 * Used to feed JSON numbers (which always use '.') to the locale-dependent
 * strtod() when no locale-independent variant is available.
 * @see https://github.com/open-source-parsers/jsoncpp/pull/9
 */
template <typename Iter> void fixNumericLocaleInput(Iter begin, Iter end) {
  char decimalPoint = getDecimalPoint();
  if (decimalPoint == '\0' || decimalPoint == '.') {
    return;
  }
  for (; begin != end; ++begin) {
    if (*begin == '.') {
      *begin = decimalPoint;
    }
  }
}

/**
 * Return iterator that would be the new end of the range [begin,end), if we
 * were to delete zeros in the end of string, but not the last zero before '.'.
 */
template <typename Iter>
Iter fixZerosInTheEnd(Iter begin, Iter end, unsigned int precision) {
  for (; begin != end; --end) {
    if (*(end - 1) != '0') {
      return end;
    }
    // Don't delete the last zero before the decimal point.
    if (begin != (end - 1) && begin != (end - 2) && *(end - 2) == '.') {
      if (precision) {
        return end;
      }
      return end - 2;
    }
  }
  return end;
}

} // namespace Json

#endif // LIB_JSONCPP_JSON_TOOL_H_INCLUDED
