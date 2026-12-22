// Copyright 2011 Baptiste Lepilleur and The JsonCpp Authors
// Distributed under MIT license, or public domain if desired and
// recognized in your jurisdiction.
// See file LICENSE for detail or copy at http://jsoncpp.sourceforge.net/LICENSE

#if !defined(JSON_IS_AMALGAMATION)
#include "json_tool.h"
#include <json/writer.h>
#endif // if !defined(JSON_IS_AMALGAMATION)
#include <cassert>
#include <cstring>
#include <iomanip>
#include <memory>
#include <set>
#include <sstream>
#if defined(_CPPRTTI) || defined(__GXX_RTTI)
#include <typeinfo>
#endif
#include <utility>

#if __cplusplus >= 201103L
#include <cmath>
#include <cstdio>

#if !defined(isnan)
#define isnan std::isnan
#endif

#if !defined(isfinite)
#define isfinite std::isfinite
#endif

#else
#include <cmath>
#include <cstdio>

#if defined(_MSC_VER)
#if !defined(isnan)
#include <float.h>
#define isnan _isnan
#endif

#if !defined(isfinite)
#include <float.h>
#define isfinite _finite
#endif

#if !defined(_CRT_SECURE_CPP_OVERLOAD_STANDARD_NAMES)
#define _CRT_SECURE_CPP_OVERLOAD_STANDARD_NAMES 1
#endif //_CRT_SECURE_CPP_OVERLOAD_STANDARD_NAMES

#endif //_MSC_VER

#if defined(__sun) && defined(__SVR4) // Solaris
#if !defined(isfinite)
#include <ieeefp.h>
#define isfinite finite
#endif
#endif

#if defined(__hpux)
#if !defined(isfinite)
#if defined(__ia64) && !defined(finite)
#define isfinite(x)                                                            \
  ((sizeof(x) == sizeof(float) ? _Isfinitef(x) : _IsFinite(x)))
#endif
#endif
#endif

#if !defined(isnan)
// IEEE standard states that NaN values will not compare to themselves
#define isnan(x) ((x) != (x))
#endif

#if !defined(isfinite)
#if defined(__GNUC__) || defined(__clang__)
// builtins: the C99 math macros are hidden under -std=c++98
#define isfinite(x) __builtin_isfinite(x)
#elif !defined(__APPLE__)
#define isfinite finite
#endif
#endif
#endif

#if defined(_MSC_VER)
// Disable warning about strdup being deprecated.
#pragma warning(disable : 4996)
#endif

namespace Json {

namespace {

struct StringSink {
  String& out;
  explicit StringSink(String& s) : out(s) {}
  void push(char c) { out.push_back(c); }
  void append(const char* p, size_t n) { out.append(p, n); }
};

// Written into the stack buffer declared in write()/writeToString(). Kept below
// one 4KB page so the frame avoids the Windows __chkstk probe.
enum { kWriterOutputBufferSize = 3584 };

struct WriterOutput {
  OStream* sout;
  String* strOut;
  char* buf;
  size_t pos;

  WriterOutput()
      : sout(JSONCPP_NULL), strOut(JSONCPP_NULL), buf(JSONCPP_NULL), pos(0) {}
  void attachStream(OStream* s, char* buffer) {
    sout = s;
    strOut = JSONCPP_NULL;
    buf = buffer;
    pos = 0;
  }
  void attachString(String* s, char* buffer) {
    sout = JSONCPP_NULL;
    strOut = s;
    buf = buffer;
    pos = 0;
  }
  void flush() {
    if (pos > 0) {
      if (strOut) {
        strOut->append(buf, pos);
      } else if (sout) {
        sout->write(buf, static_cast<std::streamsize>(pos));
      }
      pos = 0;
    }
  }
  void push(char c) {
    if (pos == kWriterOutputBufferSize)
      flush();
    buf[pos++] = c;
  }
  void append(const char* p, size_t n) {
    if (n == 0)
      return;
    if (n <= kWriterOutputBufferSize - pos) {
      std::memcpy(buf + pos, p, n);
      pos += n;
      return;
    }
    flush();
    if (n >= kWriterOutputBufferSize) {
      if (strOut) {
        strOut->append(p, n);
      } else if (sout) {
        sout->write(p, static_cast<std::streamsize>(n));
      }
    } else {
      std::memcpy(buf, p, n);
      pos = n;
    }
  }
  void append(const String& s) { append(s.data(), s.size()); }
};

struct StreamWriterGuard {
  StreamWriter* writer;
  explicit StreamWriterGuard(StreamWriter* w) : writer(w) {}
  ~StreamWriterGuard() { delete writer; }

private:
  StreamWriterGuard(StreamWriterGuard const&);
  void operator=(StreamWriterGuard const&);
};

template <typename Sink>
static void writeIntToSink(Sink& sink, LargestInt value) {
  UIntToStringBuffer buffer;
  char* end = buffer + sizeof(buffer);
  char* current = end;
  if (value == Value::minLargestInt) {
    uintToString(LargestUInt(Value::maxLargestInt) + 1, current);
    *--current = '-';
  } else if (value < 0) {
    uintToString(LargestUInt(-value), current);
    *--current = '-';
  } else {
    uintToString(LargestUInt(value), current);
  }
  assert(current >= buffer);
  sink.append(current, static_cast<size_t>((end - 1) - current));
}

template <typename Sink>
static void writeUIntToSink(Sink& sink, LargestUInt value) {
  UIntToStringBuffer buffer;
  char* end = buffer + sizeof(buffer);
  char* current = end;
  uintToString(value, current);
  assert(current >= buffer);
  sink.append(current, static_cast<size_t>((end - 1) - current));
}

template <typename Sink>
static void writeDoubleToSink(Sink& sink, double value, bool useSpecialFloats,
                              unsigned int precision,
                              PrecisionType precisionType) {
  // Print into a stack buffer first to avoid heap allocation for common
  // doubles.
  if (!isfinite(value)) {
    static const char* const reps[2][3] = {{"NaN", "-Infinity", "Infinity"},
                                           {"null", "-1e+9999", "1e+9999"}};
    const char* s = reps[useSpecialFloats ? 0 : 1][isnan(value)  ? 0
                                                   : (value < 0) ? 1
                                                                 : 2];
    sink.append(s, std::strlen(s));
    return;
  }

  char stackBuf[64];
  String heapBuf;
  char* buf = stackBuf;
  size_t cap = sizeof(stackBuf);
  const char* const fmt =
      (precisionType == significantDigits) ? "%.*g" : "%.*f";

  size_t len = 0;
  for (;;) {
    int printed = jsoncpp_snprintf(buf, cap, fmt, precision, value);
    assert(printed >= 0);
    size_t wouldPrint = static_cast<size_t>(printed);
    if (wouldPrint < cap) {
      len = wouldPrint;
      break;
    }
    cap = wouldPrint + 3; // room for optional ".0" and NUL
    heapBuf.resize(cap);
    buf = &heapBuf[0];
  }

  // Single pass: normalize locale decimal comma to '.' and detect '.' / 'e'.
  bool hasDotOrExp = false;
  for (size_t i = 0; i < len; ++i) {
    char c = buf[i];
    if (c == ',') {
      buf[i] = '.';
      hasDotOrExp = true;
    } else if (c == '.' || c == 'e' || c == 'E') {
      hasDotOrExp = true;
    }
  }

  // try to ensure we preserve the fact that this was given to us as a double on
  // input
  if (!hasDotOrExp) {
    if (len + 2 >= cap) {
      heapBuf.assign(buf, len);
      heapBuf.append(".0", 2);
      buf = &heapBuf[0];
      len += 2;
    } else {
      buf[len++] = '.';
      buf[len++] = '0';
    }
  }

  // strip the zero padding from the right
  if (precisionType == decimalPlaces) {
    char* newEnd = fixZerosInTheEnd(buf, buf + len, precision);
    len = static_cast<size_t>(newEnd - buf);
  }
  sink.append(buf, len);
}

String valueToString(double value, bool useSpecialFloats,
                     unsigned int precision, PrecisionType precisionType) {
  String result;
  StringSink sink(result);
  writeDoubleToSink(sink, value, useSpecialFloats, precision, precisionType);
  return result;
}

} // namespace

String valueToString(LargestInt value) {
  String result;
  StringSink sink(result);
  writeIntToSink(sink, value);
  return result;
}

String valueToString(LargestUInt value) {
  String result;
  StringSink sink(result);
  writeUIntToSink(sink, value);
  return result;
}

#if defined(JSON_HAS_INT64)

String valueToString(Int value) { return valueToString(LargestInt(value)); }

String valueToString(UInt value) { return valueToString(LargestUInt(value)); }

#endif // # if defined(JSON_HAS_INT64)

String valueToString(double value, unsigned int precision,
                     PrecisionType precisionType) {
  return valueToString(value, false, precision, precisionType);
}

String valueToString(bool value) { return value ? "true" : "false"; }

static inline bool isUtf8Continuation(char ch) {
  return (static_cast<unsigned char>(ch) & 0xC0) == 0x80;
}

static unsigned int utf8ToCodepoint(const char*& s, const char* e) {
  const unsigned int REPLACEMENT_CHARACTER = 0xFFFD;

  unsigned int firstByte = static_cast<unsigned char>(*s);

  if (firstByte < 0x80)
    return firstByte;

  if (firstByte < 0xE0) {
    // 0x80-0xBF is a stray continuation byte, not a lead; report it without
    // swallowing the character that follows (former review-report L2, see
    // UPSTREAM-BACKPORTS.md).
    if (firstByte < 0xC0)
      return REPLACEMENT_CHARACTER;

    if (e - s < 2 || !isUtf8Continuation(s[1]))
      return REPLACEMENT_CHARACTER;

    unsigned int calculated =
        ((firstByte & 0x1F) << 6) | (static_cast<unsigned int>(s[1]) & 0x3F);
    s += 1;
    // oversized encoded characters are invalid
    return calculated < 0x80 ? REPLACEMENT_CHARACTER : calculated;
  }

  if (firstByte < 0xF0) {
    if (e - s < 3 || !isUtf8Continuation(s[1]) || !isUtf8Continuation(s[2]))
      return REPLACEMENT_CHARACTER;

    unsigned int calculated = ((firstByte & 0x0F) << 12) |
                              ((static_cast<unsigned int>(s[1]) & 0x3F) << 6) |
                              (static_cast<unsigned int>(s[2]) & 0x3F);
    s += 2;
    // surrogates aren't valid codepoints itself
    // shouldn't be UTF-8 encoded
    if (calculated >= 0xD800 && calculated <= 0xDFFF)
      return REPLACEMENT_CHARACTER;
    // oversized encoded characters are invalid
    return calculated < 0x800 ? REPLACEMENT_CHARACTER : calculated;
  }

  if (firstByte < 0xF8) {
    if (e - s < 4 || !isUtf8Continuation(s[1]) || !isUtf8Continuation(s[2]) ||
        !isUtf8Continuation(s[3]))
      return REPLACEMENT_CHARACTER;

    unsigned int calculated = ((firstByte & 0x07) << 18) |
                              ((static_cast<unsigned int>(s[1]) & 0x3F) << 12) |
                              ((static_cast<unsigned int>(s[2]) & 0x3F) << 6) |
                              (static_cast<unsigned int>(s[3]) & 0x3F);
    s += 3;
    // oversized encoded characters and values above U+10FFFF are invalid
    return (calculated < 0x10000 || calculated > 0x10FFFF)
               ? REPLACEMENT_CHARACTER
               : calculated;
  }

  return REPLACEMENT_CHARACTER;
}

static const char hex2[] = "000102030405060708090a0b0c0d0e0f"
                           "101112131415161718191a1b1c1d1e1f"
                           "202122232425262728292a2b2c2d2e2f"
                           "303132333435363738393a3b3c3d3e3f"
                           "404142434445464748494a4b4c4d4e4f"
                           "505152535455565758595a5b5c5d5e5f"
                           "606162636465666768696a6b6c6d6e6f"
                           "707172737475767778797a7b7c7d7e7f"
                           "808182838485868788898a8b8c8d8e8f"
                           "909192939495969798999a9b9c9d9e9f"
                           "a0a1a2a3a4a5a6a7a8a9aaabacadaeaf"
                           "b0b1b2b3b4b5b6b7b8b9babbbcbdbebf"
                           "c0c1c2c3c4c5c6c7c8c9cacbcccdcecf"
                           "d0d1d2d3d4d5d6d7d8d9dadbdcdddedf"
                           "e0e1e2e3e4e5e6e7e8e9eaebecedeeef"
                           "f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff";

static inline void writeUnicodeEscape(char* dst, unsigned int x) {
  const unsigned int hi = (x >> 8) & 0xff;
  const unsigned int lo = x & 0xff;
  dst[0] = '\\';
  dst[1] = 'u';
  dst[2] = hex2[2 * hi];
  dst[3] = hex2[2 * hi + 1];
  dst[4] = hex2[2 * lo];
  dst[5] = hex2[2 * lo + 1];
}

template <typename Sink>
static void writeQuotedStringToSink(Sink& sink, const char* value,
                                    size_t length, bool emitUTF8) {
  if (value == JSONCPP_NULL)
    return;

  sink.push('\"');
  char const* const end = value + length;
  char const* chunkStart = value;
  for (const char* c = value; c != end; ++c) {
    unsigned char const uc = static_cast<unsigned char>(*c);
    if (uc >= 0x20 && uc != '\"' && uc != '\\' && (emitUTF8 || uc < 0x80)) {
      continue;
    }
    if (c > chunkStart) {
      sink.append(chunkStart, static_cast<size_t>(c - chunkStart));
    }
    switch (*c) {
    case '\"':
      sink.append("\\\"", 2);
      break;
    case '\\':
      sink.append("\\\\", 2);
      break;
    case '\b':
      sink.append("\\b", 2);
      break;
    case '\f':
      sink.append("\\f", 2);
      break;
    case '\n':
      sink.append("\\n", 2);
      break;
    case '\r':
      sink.append("\\r", 2);
      break;
    case '\t':
      sink.append("\\t", 2);
      break;
    default: {
      if (emitUTF8) {
        // Even in UTF-8 mode, C0 controls (0x00-0x1F) must be escaped:
        // a raw control byte makes the output invalid JSON that jsoncpp
        // itself cannot read back (upstream #1178).
        char esc[6];
        writeUnicodeEscape(esc, uc);
        sink.append(esc, 6);
      } else {
        unsigned int codepoint = utf8ToCodepoint(c, end);
        const unsigned int FIRST_NON_CONTROL_CODEPOINT = 0x20;
        const unsigned int LAST_NON_CONTROL_CODEPOINT = 0x7F;
        const unsigned int FIRST_SURROGATE_PAIR_CODEPOINT = 0x10000;
        if (FIRST_NON_CONTROL_CODEPOINT <= codepoint &&
            codepoint <= LAST_NON_CONTROL_CODEPOINT) {
          sink.push(static_cast<char>(codepoint));
        } else if (codepoint < FIRST_SURROGATE_PAIR_CODEPOINT) {
          char esc[6];
          writeUnicodeEscape(esc, codepoint);
          sink.append(esc, 6);
        } else {
          codepoint -= FIRST_SURROGATE_PAIR_CODEPOINT;
          char esc[12];
          writeUnicodeEscape(esc, ((codepoint >> 10) & 0x3FF) + 0xD800);
          writeUnicodeEscape(esc + 6, (codepoint & 0x3FF) + 0xDC00);
          sink.append(esc, 12);
        }
      }
    } break;
    }
    chunkStart = c + 1;
  }
  if (end > chunkStart) {
    sink.append(chunkStart, static_cast<size_t>(end - chunkStart));
  }
  sink.push('\"');
}

static String valueToQuotedStringN(const char* value, size_t length,
                                   bool emitUTF8 = false) {
  if (value == JSONCPP_NULL)
    return "";
  String result;
  result.reserve(length + 2);
  StringSink sink(result);
  writeQuotedStringToSink(sink, value, length, emitUTF8);
  return result;
}

String valueToQuotedString(const char* value) {
  return valueToQuotedStringN(value, strlen(value));
}

String valueToQuotedString(const char* value, size_t length) {
  return valueToQuotedStringN(value, length);
}

// Class Writer
// //////////////////////////////////////////////////////////////////
Writer::~Writer() {}

// Class FastWriter
// //////////////////////////////////////////////////////////////////

FastWriter::FastWriter()
    : yamlCompatibilityEnabled_(false), dropNullPlaceholders_(false),
      omitEndingLineFeed_(false) {}

void FastWriter::enableYAMLCompatibility() { yamlCompatibilityEnabled_ = true; }

void FastWriter::dropNullPlaceholders() { dropNullPlaceholders_ = true; }

void FastWriter::omitEndingLineFeed() { omitEndingLineFeed_ = true; }

String FastWriter::write(const Value& root) {
  document_.clear();
  writeValue(root);
  if (!omitEndingLineFeed_)
    document_ += '\n';
  return document_;
}

void FastWriter::writeValue(const Value& value) {
  StringSink sink(document_);
  switch (value.type()) {
  case nullValue:
    if (!dropNullPlaceholders_)
      document_.append("null", 4);
    break;
  case intValue:
    writeIntToSink(sink, value.asLargestInt());
    break;
  case uintValue:
    writeUIntToSink(sink, value.asLargestUInt());
    break;
  case realValue:
    writeDoubleToSink(sink, value.asDouble(), false,
                      Value::defaultRealPrecision, significantDigits);
    break;
  case stringValue: {
    // Is NULL possible for value.string_? No.
    char const* str;
    char const* end;
    bool ok = value.getString(&str, &end);
    if (ok)
      writeQuotedStringToSink(sink, str, static_cast<size_t>(end - str), false);
    break;
  }
  case booleanValue:
    if (value.asBool())
      document_.append("true", 4);
    else
      document_.append("false", 5);
    break;
  case arrayValue: {
    document_.push_back('[');
    bool first = true;
    for (Value::const_iterator it = value.begin(), itEnd = value.end();
         it != itEnd; ++it) {
      if (!first)
        document_.push_back(',');
      first = false;
      writeValue(*it);
    }
    document_.push_back(']');
  } break;
  case objectValue: {
    document_.push_back('{');
    bool first = true;
    for (Value::const_iterator it = value.begin(), itEnd = value.end();
         it != itEnd; ++it) {
      if (!first)
        document_.push_back(',');
      first = false;
      char const* end = JSONCPP_NULL;
      char const* name = it.memberName(&end);
      if (name)
        writeQuotedStringToSink(sink, name, static_cast<size_t>(end - name),
                                false);
      if (yamlCompatibilityEnabled_)
        document_.append(": ", 2);
      else
        document_.push_back(':');
      writeValue(*it);
    }
    document_.push_back('}');
  } break;
  }
}

// Class StyledWriter
// //////////////////////////////////////////////////////////////////

StyledWriter::StyledWriter()
    : rightMargin_(74), indentSize_(3), addChildValues_() {}

String StyledWriter::write(const Value& root) {
  document_.clear();
  addChildValues_ = false;
  indentString_.clear();
  writeCommentBeforeValue(root);
  writeValue(root);
  writeCommentAfterValueOnSameLine(root);
  document_ += '\n';
  return document_;
}

void StyledWriter::writeValue(const Value& value) {
  switch (value.type()) {
  case nullValue:
    pushValue("null");
    break;
  case intValue:
    pushValue(valueToString(value.asLargestInt()));
    break;
  case uintValue:
    pushValue(valueToString(value.asLargestUInt()));
    break;
  case realValue:
    pushValue(valueToString(value.asDouble()));
    break;
  case stringValue: {
    // Is NULL possible for value.string_? No.
    char const* str;
    char const* end;
    bool ok = value.getString(&str, &end);
    if (ok)
      pushValue(valueToQuotedStringN(str, static_cast<size_t>(end - str)));
    else
      pushValue("");
    break;
  }
  case booleanValue:
    pushValue(valueToString(value.asBool()));
    break;
  case arrayValue:
    writeArrayValue(value);
    break;
  case objectValue: {
    if (value.empty())
      pushValue("{}");
    else {
      writeWithIndent("{");
      indent();
      Value::const_iterator it = value.begin();
      Value::const_iterator const itEnd = value.end();
      for (;;) {
        char const* nameEnd = JSONCPP_NULL;
        char const* name = it.memberName(&nameEnd);
        const Value& childValue = *it;
        writeCommentBeforeValue(childValue);
        writeIndent();
        if (name) {
          StringSink sink(document_);
          writeQuotedStringToSink(sink, name,
                                  static_cast<size_t>(nameEnd - name), false);
        }
        document_.append(" : ", 3);
        writeValue(childValue);
        if (++it == itEnd) {
          writeCommentAfterValueOnSameLine(childValue);
          break;
        }
        document_.push_back(',');
        writeCommentAfterValueOnSameLine(childValue);
      }
      unindent();
      writeWithIndent("}");
    }
  } break;
  }
}

void StyledWriter::writeArrayValue(const Value& value) {
  unsigned size = value.size();
  if (size == 0)
    pushValue("[]");
  else {
    bool isArrayMultiLine = isMultilineArray(value);
    if (isArrayMultiLine) {
      writeWithIndent("[");
      indent();
      bool hasChildValue = !childValues_.empty();
      unsigned index = 0;
      Value::const_iterator it = value.begin();
      Value::const_iterator const itEnd = value.end();
      for (;;) {
        const Value& childValue = *it;
        writeCommentBeforeValue(childValue);
        if (hasChildValue)
          writeWithIndent(childValues_[index]);
        else {
          writeIndent();
          writeValue(childValue);
        }
        ++index;
        if (++it == itEnd) {
          writeCommentAfterValueOnSameLine(childValue);
          break;
        }
        document_ += ',';
        writeCommentAfterValueOnSameLine(childValue);
      }
      unindent();
      writeWithIndent("]");
    } else // output on a single line
    {
      assert(childValues_.size() == size);
      document_ += "[ ";
      for (unsigned index = 0; index < size; ++index) {
        if (index > 0)
          document_ += ", ";
        document_ += childValues_[index];
      }
      document_ += " ]";
    }
  }
}

bool StyledWriter::isMultilineArray(const Value& value) {
  ArrayIndex const size = value.size();
  bool isMultiLine = size * 3 >= rightMargin_;
  childValues_.clear();
  for (Value::const_iterator it = value.begin(), itEnd = value.end();
       it != itEnd && !isMultiLine; ++it) {
    const Value& childValue = *it;
    isMultiLine = ((childValue.isArray() || childValue.isObject()) &&
                   !childValue.empty());
  }
  if (!isMultiLine) // check if line length > max line length
  {
    childValues_.reserve(size);
    addChildValues_ = true;
    ArrayIndex lineLength = 4 + (size - 1) * 2; // '[ ' + ', '*n + ' ]'
    for (Value::const_iterator it = value.begin(), itEnd = value.end();
         it != itEnd; ++it) {
      const Value& childValue = *it;
      if (hasCommentForValue(childValue)) {
        isMultiLine = true;
      }
      writeValue(childValue);
      lineLength += static_cast<ArrayIndex>(childValues_.back().length());
    }
    addChildValues_ = false;
    isMultiLine = isMultiLine || lineLength >= rightMargin_;
  }
  return isMultiLine;
}

void StyledWriter::pushValue(const String& value) {
  if (addChildValues_)
    childValues_.push_back(value);
  else
    document_ += value;
}

void StyledWriter::writeIndent() {
  if (!document_.empty()) {
    char last = document_[document_.length() - 1];
    if (last == ' ') // already indented
      return;
    if (last != '\n') // Comments may add new-line
      document_ += '\n';
  }
  document_ += indentString_;
}

void StyledWriter::writeWithIndent(const String& value) {
  writeIndent();
  document_ += value;
}

void StyledWriter::indent() { indentString_ += String(indentSize_, ' '); }

void StyledWriter::unindent() {
  assert(indentString_.size() >= indentSize_);
  indentString_.resize(indentString_.size() - indentSize_);
}

void StyledWriter::writeCommentBeforeValue(const Value& root) {
  if (!root.hasComment(commentBefore))
    return;

  document_ += '\n';
  writeIndent();
  const String& comment = root.getComment(commentBefore);
  String::const_iterator iter = comment.begin();
  while (iter != comment.end()) {
    document_ += *iter;
    if (*iter == '\n' && ((iter + 1) != comment.end() && *(iter + 1) == '/'))
      writeIndent();
    ++iter;
  }

  // Comments are stripped of trailing newlines, so add one here
  document_ += '\n';
}

void StyledWriter::writeCommentAfterValueOnSameLine(const Value& root) {
  if (root.hasComment(commentAfterOnSameLine))
    document_ += " " + root.getComment(commentAfterOnSameLine);

  if (root.hasComment(commentAfter)) {
    document_ += '\n';
    document_ += root.getComment(commentAfter);
    document_ += '\n';
  }
}

bool StyledWriter::hasCommentForValue(const Value& value) {
  return value.hasComment(commentBefore) ||
         value.hasComment(commentAfterOnSameLine) ||
         value.hasComment(commentAfter);
}

// Class StyledStreamWriter
// //////////////////////////////////////////////////////////////////

StyledStreamWriter::StyledStreamWriter(String indentation)
    : document_(JSONCPP_NULL), rightMargin_(74),
      indentation_(JSONCPP_MOVE(indentation)), addChildValues_(),
      indented_(false) {}

void StyledStreamWriter::write(OStream& out, const Value& root) {
  document_ = &out;
  addChildValues_ = false;
  indentString_.clear();
  indented_ = true;
  writeCommentBeforeValue(root);
  if (!indented_)
    writeIndent();
  indented_ = true;
  writeValue(root);
  writeCommentAfterValueOnSameLine(root);
  *document_ << "\n";
  document_ = JSONCPP_NULL; // Forget the stream, for safety.
}

void StyledStreamWriter::writeValue(const Value& value) {
  switch (value.type()) {
  case nullValue:
    pushValue("null");
    break;
  case intValue:
    pushValue(valueToString(value.asLargestInt()));
    break;
  case uintValue:
    pushValue(valueToString(value.asLargestUInt()));
    break;
  case realValue:
    pushValue(valueToString(value.asDouble()));
    break;
  case stringValue: {
    // Is NULL possible for value.string_? No.
    char const* str;
    char const* end;
    bool ok = value.getString(&str, &end);
    if (ok)
      pushValue(valueToQuotedStringN(str, static_cast<size_t>(end - str)));
    else
      pushValue("");
    break;
  }
  case booleanValue:
    pushValue(valueToString(value.asBool()));
    break;
  case arrayValue:
    writeArrayValue(value);
    break;
  case objectValue: {
    if (value.empty())
      pushValue("{}");
    else {
      writeWithIndent("{");
      indent();
      Value::const_iterator it = value.begin();
      Value::const_iterator const itEnd = value.end();
      for (;;) {
        char const* nameEnd = JSONCPP_NULL;
        char const* name = it.memberName(&nameEnd);
        const Value& childValue = *it;
        writeCommentBeforeValue(childValue);
        writeWithIndent(name ? valueToQuotedStringN(
                                   name, static_cast<size_t>(nameEnd - name))
                             : String());
        *document_ << " : ";
        writeValue(childValue);
        if (++it == itEnd) {
          writeCommentAfterValueOnSameLine(childValue);
          break;
        }
        *document_ << ",";
        writeCommentAfterValueOnSameLine(childValue);
      }
      unindent();
      writeWithIndent("}");
    }
  } break;
  }
}

void StyledStreamWriter::writeArrayValue(const Value& value) {
  unsigned size = value.size();
  if (size == 0)
    pushValue("[]");
  else {
    bool isArrayMultiLine = isMultilineArray(value);
    if (isArrayMultiLine) {
      writeWithIndent("[");
      indent();
      bool hasChildValue = !childValues_.empty();
      unsigned index = 0;
      Value::const_iterator it = value.begin();
      Value::const_iterator const itEnd = value.end();
      for (;;) {
        const Value& childValue = *it;
        writeCommentBeforeValue(childValue);
        if (hasChildValue)
          writeWithIndent(childValues_[index]);
        else {
          if (!indented_)
            writeIndent();
          indented_ = true;
          writeValue(childValue);
          indented_ = false;
        }
        ++index;
        if (++it == itEnd) {
          writeCommentAfterValueOnSameLine(childValue);
          break;
        }
        *document_ << ",";
        writeCommentAfterValueOnSameLine(childValue);
      }
      unindent();
      writeWithIndent("]");
    } else // output on a single line
    {
      assert(childValues_.size() == size);
      *document_ << "[ ";
      for (unsigned index = 0; index < size; ++index) {
        if (index > 0)
          *document_ << ", ";
        *document_ << childValues_[index];
      }
      *document_ << " ]";
    }
  }
}

bool StyledStreamWriter::isMultilineArray(const Value& value) {
  ArrayIndex const size = value.size();
  bool isMultiLine = size * 3 >= rightMargin_;
  childValues_.clear();
  for (Value::const_iterator it = value.begin(), itEnd = value.end();
       it != itEnd && !isMultiLine; ++it) {
    const Value& childValue = *it;
    isMultiLine = ((childValue.isArray() || childValue.isObject()) &&
                   !childValue.empty());
  }
  if (!isMultiLine) // check if line length > max line length
  {
    childValues_.reserve(size);
    addChildValues_ = true;
    ArrayIndex lineLength = 4 + (size - 1) * 2; // '[ ' + ', '*n + ' ]'
    for (Value::const_iterator it = value.begin(), itEnd = value.end();
         it != itEnd; ++it) {
      const Value& childValue = *it;
      if (hasCommentForValue(childValue)) {
        isMultiLine = true;
      }
      writeValue(childValue);
      lineLength += static_cast<ArrayIndex>(childValues_.back().length());
    }
    addChildValues_ = false;
    isMultiLine = isMultiLine || lineLength >= rightMargin_;
  }
  return isMultiLine;
}

void StyledStreamWriter::pushValue(const String& value) {
  if (addChildValues_)
    childValues_.push_back(value);
  else
    *document_ << value;
}

void StyledStreamWriter::writeIndent() {
  // blep intended this to look at the so-far-written string
  // to determine whether we are already indented, but
  // with a stream we cannot do that. So we rely on some saved state.
  // The caller checks indented_.
  *document_ << '\n' << indentString_;
}

void StyledStreamWriter::writeWithIndent(const String& value) {
  if (!indented_)
    writeIndent();
  *document_ << value;
  indented_ = false;
}

void StyledStreamWriter::indent() { indentString_ += indentation_; }

void StyledStreamWriter::unindent() {
  assert(indentString_.size() >= indentation_.size());
  indentString_.resize(indentString_.size() - indentation_.size());
}

void StyledStreamWriter::writeCommentBeforeValue(const Value& root) {
  if (!root.hasComment(commentBefore))
    return;

  if (!indented_)
    writeIndent();
  const String& comment = root.getComment(commentBefore);
  String::const_iterator iter = comment.begin();
  while (iter != comment.end()) {
    *document_ << *iter;
    if (*iter == '\n' && ((iter + 1) != comment.end() && *(iter + 1) == '/'))
      // writeIndent();  // would include newline
      *document_ << indentString_;
    ++iter;
  }
  indented_ = false;
}

void StyledStreamWriter::writeCommentAfterValueOnSameLine(const Value& root) {
  if (root.hasComment(commentAfterOnSameLine))
    *document_ << ' ' << root.getComment(commentAfterOnSameLine);

  if (root.hasComment(commentAfter)) {
    writeIndent();
    *document_ << root.getComment(commentAfter);
  }
  indented_ = false;
}

bool StyledStreamWriter::hasCommentForValue(const Value& value) {
  return value.hasComment(commentBefore) ||
         value.hasComment(commentAfterOnSameLine) ||
         value.hasComment(commentAfter);
}

//////////////////////////
// BuiltStyledStreamWriter

/// Scoped enums are not available until C++11.
struct CommentStyle {
  /// Decide whether to write comments.
  enum Enum {
    None, ///< Drop all comments.
    Most, ///< Recover odd behavior of previous versions (not implemented yet).
    All   ///< Keep all comments.
  };
};

/// Everything BuiltStyledStreamWriter needs, already translated from the
/// "settings" Value. Having one struct keeps construction in a single place.
struct StreamWriterConfig {
  String indentation;
  CommentStyle::Enum cs;
  String colonSymbol;
  String nullSymbol;
  bool useSpecialFloats;
  bool emitUTF8;
  unsigned int precision;
  PrecisionType precisionType;
};

struct BuiltStyledStreamWriter : public StreamWriter {
  BuiltStyledStreamWriter(String indentation, CommentStyle::Enum cs,
                          String colonSymbol, String nullSymbol,
                          bool useSpecialFloats, bool emitUTF8,
                          unsigned int precision, PrecisionType precisionType);
  /// Builds from an already-translated config, so every construction site
  /// unpacks the same fields in the same order exactly once.
  explicit BuiltStyledStreamWriter(StreamWriterConfig cfg);
  int write(Value const& root, OStream* sout) JSONCPP_OVERRIDE;
  void writeToString(Value const& root, String& out);

private:
  void writeRoot(Value const& root);
  void writeValue(Value const& value);
  void writeArrayValue(Value const& value);
  bool isMultilineArray(Value const& value);
  void pushValue(String const& value);
  void pushValueCStr(const char* value, size_t len);
  void writeIndent();
  void writeWithIndent(String const& value);
  void writeWithIndentCStr(const char* value, size_t len);
  void indent();
  void unindent();
  void writeCommentBeforeValue(Value const& root);
  void writeCommentAfterValueOnSameLine(Value const& root);
  static bool hasCommentForValue(const Value& value);

  typedef std::vector<String> ChildValues;

  ChildValues childValues_;
  String indentString_;
  unsigned int rightMargin_;
  String indentation_;
  CommentStyle::Enum cs_;
  String colonSymbol_;
  String nullSymbol_;
  bool addChildValues_ : 1;
  bool indented_ : 1;
  bool useSpecialFloats_ : 1;
  bool emitUTF8_ : 1;
  unsigned int precision_;
  PrecisionType precisionType_;
  WriterOutput out_;
};
BuiltStyledStreamWriter::BuiltStyledStreamWriter(
    String indentation, CommentStyle::Enum cs, String colonSymbol,
    String nullSymbol, bool useSpecialFloats, bool emitUTF8,
    unsigned int precision, PrecisionType precisionType)
    : rightMargin_(74), indentation_(JSONCPP_MOVE(indentation)), cs_(cs),
      colonSymbol_(JSONCPP_MOVE(colonSymbol)),
      nullSymbol_(JSONCPP_MOVE(nullSymbol)), addChildValues_(false),
      indented_(false), useSpecialFloats_(useSpecialFloats),
      emitUTF8_(emitUTF8), precision_(precision),
      precisionType_(precisionType) {}
BuiltStyledStreamWriter::BuiltStyledStreamWriter(StreamWriterConfig cfg)
    : rightMargin_(74), indentation_(JSONCPP_MOVE(cfg.indentation)),
      cs_(cfg.cs), colonSymbol_(JSONCPP_MOVE(cfg.colonSymbol)),
      nullSymbol_(JSONCPP_MOVE(cfg.nullSymbol)), addChildValues_(false),
      indented_(false), useSpecialFloats_(cfg.useSpecialFloats),
      emitUTF8_(cfg.emitUTF8), precision_(cfg.precision),
      precisionType_(cfg.precisionType) {}
void BuiltStyledStreamWriter::writeRoot(Value const& root) {
  addChildValues_ = false;
  indented_ = true;
  indentString_.clear();
  writeCommentBeforeValue(root);
  if (!indented_)
    writeIndent();
  indented_ = true;
  writeValue(root);
  writeCommentAfterValueOnSameLine(root);
  out_.flush();
}
int BuiltStyledStreamWriter::write(Value const& root, OStream* sout) {
  char buf[kWriterOutputBufferSize];
  sout_ = sout;
  out_.attachStream(sout, buf);
  writeRoot(root);
  out_.attachStream(JSONCPP_NULL, JSONCPP_NULL);
  sout_ = JSONCPP_NULL;
  return 0;
}
void BuiltStyledStreamWriter::writeToString(Value const& root, String& out) {
  char buf[kWriterOutputBufferSize];
  sout_ = JSONCPP_NULL;
  out_.attachString(&out, buf);
  writeRoot(root);
  out_.attachString(JSONCPP_NULL, JSONCPP_NULL);
}
void BuiltStyledStreamWriter::writeValue(Value const& value) {
  switch (value.type()) {
  case nullValue:
    pushValue(nullSymbol_);
    break;
  case intValue:
    if (addChildValues_) {
      childValues_.push_back(valueToString(value.asLargestInt()));
    } else {
      writeIntToSink(out_, value.asLargestInt());
    }
    break;
  case uintValue:
    if (addChildValues_) {
      childValues_.push_back(valueToString(value.asLargestUInt()));
    } else {
      writeUIntToSink(out_, value.asLargestUInt());
    }
    break;
  case realValue:
    if (addChildValues_) {
      childValues_.push_back(valueToString(value.asDouble(), useSpecialFloats_,
                                           precision_, precisionType_));
    } else {
      writeDoubleToSink(out_, value.asDouble(), useSpecialFloats_, precision_,
                        precisionType_);
    }
    break;
  case stringValue: {
    // Is NULL is possible for value.string_? No.
    char const* str;
    char const* end;
    bool ok = value.getString(&str, &end);
    if (ok) {
      if (addChildValues_) {
        childValues_.push_back(valueToQuotedStringN(
            str, static_cast<size_t>(end - str), emitUTF8_));
      } else {
        writeQuotedStringToSink(out_, str, static_cast<size_t>(end - str),
                                emitUTF8_);
      }
    } else if (addChildValues_) {
      childValues_.push_back(String());
    }
    break;
  }
  case booleanValue:
    if (value.asBool())
      pushValueCStr("true", 4);
    else
      pushValueCStr("false", 5);
    break;
  case arrayValue:
    writeArrayValue(value);
    break;
  case objectValue: {
    if (value.empty())
      pushValueCStr("{}", 2);
    else {
      writeWithIndentCStr("{", 1);
      indent();
      Value::const_iterator it = value.begin();
      Value::const_iterator const itEnd = value.end();
      for (;;) {
        char const* nameEnd = JSONCPP_NULL;
        char const* name = it.memberName(&nameEnd);
        Value const& childValue = *it;
        writeCommentBeforeValue(childValue);
        if (!indented_)
          writeIndent();
        if (name) {
          writeQuotedStringToSink(
              out_, name, static_cast<size_t>(nameEnd - name), emitUTF8_);
        }
        indented_ = false;
        out_.append(colonSymbol_);
        writeValue(childValue);
        if (++it == itEnd) {
          writeCommentAfterValueOnSameLine(childValue);
          break;
        }
        out_.push(',');
        writeCommentAfterValueOnSameLine(childValue);
      }
      unindent();
      writeWithIndentCStr("}", 1);
    }
  } break;
  }
}

void BuiltStyledStreamWriter::writeArrayValue(Value const& value) {
  unsigned size = value.size();
  if (size == 0)
    pushValueCStr("[]", 2);
  else if (indentation_.empty() && cs_ == CommentStyle::None &&
           !addChildValues_) {
    // Compact mode: emit elements directly without multiline probing or
    // intermediate childValues_ buffering.
    out_.push('[');
    bool first = true;
    for (Value::const_iterator it = value.begin(), itEnd = value.end();
         it != itEnd; ++it) {
      if (!first)
        out_.push(',');
      first = false;
      writeValue(*it);
    }
    out_.push(']');
  } else {
    bool isMultiLine = (cs_ == CommentStyle::All) || isMultilineArray(value);
    if (isMultiLine) {
      writeWithIndentCStr("[", 1);
      indent();
      bool hasChildValue = !childValues_.empty();
      unsigned index = 0;
      Value::const_iterator it = value.begin();
      Value::const_iterator const itEnd = value.end();
      for (;;) {
        Value const& childValue = *it;
        writeCommentBeforeValue(childValue);
        if (hasChildValue)
          writeWithIndent(childValues_[index]);
        else {
          if (!indented_)
            writeIndent();
          indented_ = true;
          writeValue(childValue);
          indented_ = false;
        }
        ++index;
        if (++it == itEnd) {
          writeCommentAfterValueOnSameLine(childValue);
          break;
        }
        out_.push(',');
        writeCommentAfterValueOnSameLine(childValue);
      }
      unindent();
      writeWithIndentCStr("]", 1);
    } else // output on a single line
    {
      assert(childValues_.size() == size);
      out_.push('[');
      if (!indentation_.empty())
        out_.push(' ');
      for (unsigned index = 0; index < size; ++index) {
        if (index > 0) {
          if (!indentation_.empty())
            out_.append(", ", 2);
          else
            out_.push(',');
        }
        out_.append(childValues_[index]);
      }
      if (!indentation_.empty())
        out_.push(' ');
      out_.push(']');
    }
  }
}

bool BuiltStyledStreamWriter::isMultilineArray(Value const& value) {
  ArrayIndex const size = value.size();
  bool isMultiLine = size * 3 >= rightMargin_;
  childValues_.clear();
  for (Value::const_iterator it = value.begin(), itEnd = value.end();
       it != itEnd && !isMultiLine; ++it) {
    Value const& childValue = *it;
    isMultiLine = ((childValue.isArray() || childValue.isObject()) &&
                   !childValue.empty());
  }
  if (!isMultiLine) // check if line length > max line length
  {
    childValues_.reserve(size);
    addChildValues_ = true;
    ArrayIndex lineLength = 4 + (size - 1) * 2; // '[ ' + ', '*n + ' ]'
    for (Value::const_iterator it = value.begin(), itEnd = value.end();
         it != itEnd; ++it) {
      Value const& childValue = *it;
      if (hasCommentForValue(childValue)) {
        isMultiLine = true;
      }
      writeValue(childValue);
      lineLength += static_cast<ArrayIndex>(childValues_.back().length());
    }
    addChildValues_ = false;
    isMultiLine = isMultiLine || lineLength >= rightMargin_;
  }
  return isMultiLine;
}

void BuiltStyledStreamWriter::pushValue(String const& value) {
  pushValueCStr(value.data(), value.size());
}

void BuiltStyledStreamWriter::pushValueCStr(const char* value, size_t len) {
  if (addChildValues_)
    childValues_.push_back(String(value, len));
  else
    out_.append(value, len);
}

void BuiltStyledStreamWriter::writeIndent() {
  // blep intended this to look at the so-far-written string
  // to determine whether we are already indented, but
  // with a stream we cannot do that. So we rely on some saved state.
  // The caller checks indented_.

  if (!indentation_.empty()) {
    // In this case, drop newlines too.
    out_.push('\n');
    out_.append(indentString_);
  }
}

void BuiltStyledStreamWriter::writeWithIndent(String const& value) {
  writeWithIndentCStr(value.data(), value.size());
}

void BuiltStyledStreamWriter::writeWithIndentCStr(const char* value,
                                                  size_t len) {
  if (!indented_)
    writeIndent();
  out_.append(value, len);
  indented_ = false;
}

void BuiltStyledStreamWriter::indent() { indentString_ += indentation_; }

void BuiltStyledStreamWriter::unindent() {
  assert(indentString_.size() >= indentation_.size());
  indentString_.resize(indentString_.size() - indentation_.size());
}

void BuiltStyledStreamWriter::writeCommentBeforeValue(Value const& root) {
  if (cs_ == CommentStyle::None)
    return;
  if (!root.hasComment(commentBefore))
    return;

  if (!indented_)
    writeIndent();
  const String& comment = root.getComment(commentBefore);
  String::const_iterator iter = comment.begin();
  while (iter != comment.end()) {
    out_.push(*iter);
    if (*iter == '\n' && ((iter + 1) != comment.end() && *(iter + 1) == '/'))
      // writeIndent();  // would write extra newline
      out_.append(indentString_);
    ++iter;
  }
  indented_ = false;
}

void BuiltStyledStreamWriter::writeCommentAfterValueOnSameLine(
    Value const& root) {
  if (cs_ == CommentStyle::None)
    return;
  if (root.hasComment(commentAfterOnSameLine)) {
    out_.push(' ');
    out_.append(root.getComment(commentAfterOnSameLine));
  }

  if (root.hasComment(commentAfter)) {
    writeIndent();
    out_.append(root.getComment(commentAfter));
  }
}

// static
bool BuiltStyledStreamWriter::hasCommentForValue(const Value& value) {
  return value.hasComment(commentBefore) ||
         value.hasComment(commentAfterOnSameLine) ||
         value.hasComment(commentAfter);
}

///////////////
// StreamWriter

namespace {

// Largest precision printf can honor for a double; parseStreamWriterSettings()
// clamps to it and StreamWriterBuilder::validate() reports larger values.
const unsigned int maxRealPrecision = 17;

// Length is derived from the literal, so a rename cannot silently leave a
// stale hand-counted length behind. Array-reference parameter keeps this
// C++03-valid (verified with VS2005 and gcc 4.7).
template <size_t N>
static bool equalsWriterLit(char const* b, char const* e,
                            char const (&lit)[N]) {
  return static_cast<size_t>(e - b) == N - 1 && std::memcmp(b, lit, N - 1) == 0;
}

static void parseStreamWriterSettings(Value const& settings,
                                      StreamWriterConfig& cfg) {
  // Single pass over the settings map avoids 8 separate map lookups + strlen()
  // calls, while evaluating values and throwing in the exact original order.
  if (!settings.isNull() && !settings.isObject()) {
    // Trigger the same type-precondition failure as settings["indentation"].
    (void)settings["indentation"];
  }
  Value const* vIndent = JSONCPP_NULL;
  Value const* vCs = JSONCPP_NULL;
  Value const* vPt = JSONCPP_NULL;
  Value const* vEyc = JSONCPP_NULL;
  Value const* vDnp = JSONCPP_NULL;
  Value const* vUsf = JSONCPP_NULL;
  Value const* vUtf8 = JSONCPP_NULL;
  Value const* vPre = JSONCPP_NULL;
  if (settings.isObject()) {
    for (Value::const_iterator it = settings.begin(), itEnd = settings.end();
         it != itEnd; ++it) {
      char const* nameEnd = JSONCPP_NULL;
      char const* name = it.memberName(&nameEnd);
      if (!name)
        continue;
      size_t const len = static_cast<size_t>(nameEnd - name);
      switch (len) {
      case 8:
        if (std::memcmp(name, "emitUTF8", 8) == 0)
          vUtf8 = &(*it);
        break;
      case 9:
        if (std::memcmp(name, "precision", 9) == 0)
          vPre = &(*it);
        break;
      case 11:
        if (std::memcmp(name, "indentation", 11) == 0)
          vIndent = &(*it);
        break;
      case 12:
        if (std::memcmp(name, "commentStyle", 12) == 0)
          vCs = &(*it);
        break;
      case 13:
        if (std::memcmp(name, "precisionType", 13) == 0)
          vPt = &(*it);
        break;
      case 16:
        if (std::memcmp(name, "useSpecialFloats", 16) == 0)
          vUsf = &(*it);
        break;
      case 20:
        if (std::memcmp(name, "dropNullPlaceholders", 20) == 0)
          vDnp = &(*it);
        break;
      case 23:
        if (std::memcmp(name, "enableYAMLCompatibility", 23) == 0)
          vEyc = &(*it);
        break;
      default:
        break;
      }
    }
  }

  if (vIndent) {
    char const* b = JSONCPP_NULL;
    char const* e = JSONCPP_NULL;
    if (vIndent->getString(&b, &e)) {
      cfg.indentation.assign(b, static_cast<size_t>(e - b));
    } else {
      cfg.indentation = vIndent->asString();
    }
  }

  String csFallback;
  char const* csB = "";
  char const* csE = csB;
  if (vCs) {
    if (!vCs->getString(&csB, &csE)) {
      csFallback = vCs->asString();
      csB = csFallback.data();
      csE = csB + csFallback.size();
    }
  }

  String ptFallback;
  char const* ptB = "";
  char const* ptE = ptB;
  if (vPt) {
    if (!vPt->getString(&ptB, &ptE)) {
      ptFallback = vPt->asString();
      ptB = ptFallback.data();
      ptE = ptB + ptFallback.size();
    }
  }

  const bool eyc = vEyc ? vEyc->asBool() : false;
  const bool dnp = vDnp ? vDnp->asBool() : false;
  cfg.useSpecialFloats = vUsf ? vUsf->asBool() : false;
  cfg.emitUTF8 = vUtf8 ? vUtf8->asBool() : false;
  unsigned int pre = vPre ? vPre->asUInt() : 0U;

  if (equalsWriterLit(csB, csE, "All")) {
    cfg.cs = CommentStyle::All;
  } else if (equalsWriterLit(csB, csE, "None")) {
    cfg.cs = CommentStyle::None;
  } else {
    throwRuntimeError("commentStyle must be 'All' or 'None'");
  }

  if (equalsWriterLit(ptB, ptE, "significant")) {
    cfg.precisionType = significantDigits;
  } else if (equalsWriterLit(ptB, ptE, "decimal")) {
    cfg.precisionType = decimalPlaces;
  } else {
    throwRuntimeError("precisionType must be 'significant' or 'decimal'");
  }

  if (eyc) {
    cfg.colonSymbol.assign(": ", 2);
  } else if (cfg.indentation.empty()) {
    cfg.colonSymbol.assign(":", 1);
  } else {
    cfg.colonSymbol.assign(" : ", 3);
  }

  if (!dnp) {
    cfg.nullSymbol.assign("null", 4);
  }
  if (pre > maxRealPrecision)
    pre = maxRealPrecision;
  cfg.precision = pre;
}

} // namespace

StreamWriter::StreamWriter() : sout_(JSONCPP_NULL) {}
StreamWriter::~StreamWriter() {}
StreamWriter::Factory::~Factory() {}
StreamWriterBuilder::StreamWriterBuilder() { setDefaults(&settings_); }
StreamWriterBuilder::~StreamWriterBuilder() {}
StreamWriter* StreamWriterBuilder::newStreamWriter() const {
  StreamWriterConfig cfg;
  parseStreamWriterSettings(settings_, cfg);
  return new BuiltStyledStreamWriter(cfg);
}
static void getValidWriterKeys(std::set<String>* valid_keys) {
  valid_keys->clear();
  valid_keys->insert("indentation");
  valid_keys->insert("commentStyle");
  valid_keys->insert("enableYAMLCompatibility");
  valid_keys->insert("dropNullPlaceholders");
  valid_keys->insert("useSpecialFloats");
  valid_keys->insert("emitUTF8");
  valid_keys->insert("precision");
  valid_keys->insert("precisionType");
}
bool StreamWriterBuilder::validate(Json::Value* invalid) const {
  Json::Value my_invalid;
  if (!invalid)
    invalid = &my_invalid; // so we do not need to test for NULL
  Json::Value& inv = *invalid;
  std::set<String> valid_keys;
  getValidWriterKeys(&valid_keys);
  Value::Members keys = settings_.getMemberNames();
  size_t n = keys.size();
  for (size_t i = 0; i < n; ++i) {
    String const& key = keys[i];
    if (valid_keys.find(key) == valid_keys.end()) {
      inv[key] = settings_[key];
    }
  }
  // printf treats a precision of 0 as 1, and anything above 17 only adds noise:
  // both silently mangle every real that is written, so report them as invalid.
  // isUInt() rather than isInt64() so that this also compiles under
  // JSON_NO_INT64. It is false for negative and out-of-range values, which
  // asUInt() would otherwise reject by throwing.
  if (settings_.isMember("precision")) {
    const Value& precision = settings_["precision"];
    if (!precision.isUInt() || precision.asUInt() == 0 ||
        precision.asUInt() > maxRealPrecision) {
      inv["precision"] = precision;
    }
  }
  return inv.empty();
}
Value& StreamWriterBuilder::operator[](const String& key) {
  return settings_[key];
}
// static
void StreamWriterBuilder::setDefaults(Json::Value* settings) {
  //! [StreamWriterBuilderDefaults]
  (*settings)[StaticString("commentStyle")] = StaticString("All");
  (*settings)[StaticString("indentation")] = StaticString("\t");
  (*settings)[StaticString("enableYAMLCompatibility")] = false;
  (*settings)[StaticString("dropNullPlaceholders")] = false;
  (*settings)[StaticString("useSpecialFloats")] = false;
  (*settings)[StaticString("emitUTF8")] = false;
  (*settings)[StaticString("precision")] = 17;
  (*settings)[StaticString("precisionType")] = StaticString("significant");
  //! [StreamWriterBuilderDefaults]
}

// Default writer settings, obtained by running the very same translation the
// builder uses, so operator<< cannot drift from StreamWriterBuilder.
static void parseDefaultStreamWriterSettings(StreamWriterConfig& cfg) {
  Value defaults;
  StreamWriterBuilder::setDefaults(&defaults);
  parseStreamWriterSettings(defaults, cfg);
}

String writeString(StreamWriter::Factory const& factory, Value const& root) {
#if defined(_CPPRTTI) || defined(__GXX_RTTI)
  // Exact type match preserves any subclass of StreamWriterBuilder that
  // overrides newStreamWriter(), while keeping standard calls heap-free for
  // the writer object.
  if (typeid(factory) == typeid(StreamWriterBuilder)) {
    StreamWriterBuilder const& sb =
        static_cast<StreamWriterBuilder const&>(factory);
    StreamWriterConfig cfg;
    parseStreamWriterSettings(sb.settings_, cfg);
    BuiltStyledStreamWriter built(cfg);
    String out;
    built.writeToString(root, out);
    return out;
  }
#endif
  // Declared before the guard so the writer is deleted while the stream and
  // string it may still reference are alive (subclasses may write in their
  // destructor).
  OStringStream sout;
  StreamWriterGuard guard(factory.newStreamWriter());
#if defined(_CPPRTTI) || defined(__GXX_RTTI)
  if (BuiltStyledStreamWriter* built =
          dynamic_cast<BuiltStyledStreamWriter*>(guard.writer)) {
    String out;
    built->writeToString(root, out);
    return out;
  }
#endif
  // Any other StreamWriter must see a real stream, matching the previous
  // OStringStream contract (positioning, rdbuf(), destructor-time writes).
  guard.writer->write(root, &sout);
  return sout.str();
}

OStream& operator<<(OStream& sout, Value const& root) {
  StreamWriterConfig cfg;
  parseDefaultStreamWriterSettings(cfg);
  BuiltStyledStreamWriter built(cfg);
  built.write(root, &sout);
  return sout;
}

} // namespace Json
