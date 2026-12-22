// Copyright 2007-2011 Baptiste Lepilleur and The JsonCpp Authors
// Copyright (C) 2016 InfoTeCS JSC. All rights reserved.
// Distributed under MIT license, or public domain if desired and
// recognized in your jurisdiction.
// See file LICENSE for detail or copy at http://jsoncpp.sourceforge.net/LICENSE

#if !defined(JSON_IS_AMALGAMATION)
#include "json_tool.h"
#include <json/assertions.h>
#include <json/reader.h>
#include <json/value.h>
#endif // if !defined(JSON_IS_AMALGAMATION)
#include <cassert>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <istream>
#include <iterator>
#include <limits>
#include <memory>
#include <set>
#if defined(_CPPRTTI) || defined(__GXX_RTTI)
#include <typeinfo>
#endif
#include <utility>
#include <vector>

#include <cstdio>
#if __cplusplus >= 201103L

#if !defined(sscanf)
#define sscanf std::sscanf
#endif

#endif //__cplusplus

#if defined(_MSC_VER)
#if !defined(_CRT_SECURE_CPP_OVERLOAD_STANDARD_NAMES)
#define _CRT_SECURE_CPP_OVERLOAD_STANDARD_NAMES 1
#endif //_CRT_SECURE_CPP_OVERLOAD_STANDARD_NAMES
#endif //_MSC_VER

#if defined(_MSC_VER)
// Disable warning about strdup being deprecated.
#pragma warning(disable : 4996)
#endif

// Define JSONCPP_DEPRECATED_STACK_LIMIT as an appropriate integer at compile
// time to change the stack limit
#if !defined(JSONCPP_DEPRECATED_STACK_LIMIT)
#define JSONCPP_DEPRECATED_STACK_LIMIT 256
#endif

static size_t const stackLimit_g =
    JSONCPP_DEPRECATED_STACK_LIMIT; // see readValue()

namespace Json {

// Implementation of class Features
// ////////////////////////////////

Features::Features()
    : allowComments_(true), strictRoot_(false),
      allowDroppedNullPlaceholders_(false), allowNumericKeys_(false) {}
Features Features::all() { return Features(); }

Features Features::strictMode() {
  Features features;
  features.allowComments_ = false;
  features.strictRoot_ = true;
  features.allowDroppedNullPlaceholders_ = false;
  features.allowNumericKeys_ = false;
  return features;
}

// Implementation of class Reader
// ////////////////////////////////

// Counts the bytes every containsNewLine() call walks, so a test can assert
// that comment handling stays linear without wall-clock timing
// (CharReaderTest/parseCommentsAfterValueScansLinearly). A plain static rather
// than upstream's thread_local: MinGW gcc 4.7/4.8 need emutls for that, and the
// hook is only ever touched by the single-threaded unit tests. Exported so the
// test executable can reach it in a DLL build. Not part of the supported
// public API.
JSON_API size_t& newlineScanByteCountForTesting();

bool Reader::containsNewLine(Reader::Location begin, Reader::Location end) {
  newlineScanByteCountForTesting() += static_cast<size_t>(end - begin);
  for (; begin < end; ++begin)
    if (*begin == '\n' || *begin == '\r')
      return true;
  return false;
}

size_t& newlineScanByteCountForTesting() {
  static size_t count = 0;
  return count;
}

/** True if [begin, end) contains no byte that the string decoder must
 * transform: no backslash, no quote, and no C0 control byte. Such a raw span
 * can be copied straight into a Value without building a temporary String.
 */
static bool isPlainJsonString(const char* begin, const char* end) {
  for (const char* p = begin; p != end; ++p) {
    unsigned char const uc = static_cast<unsigned char>(*p);
    if (uc == '\\' || uc == '"' || uc < 0x20)
      return false;
  }
  return true;
}

// Class Reader
// //////////////////////////////////////////////////////////////////

Reader::Reader()
    : errors_(), document_(), begin_(), end_(), current_(), lastValueEnd_(),
      lastValue_(), commentsBefore_(), features_(Features::all()),
      collectComments_() {}

Reader::Reader(const Features& features)
    : errors_(), document_(), begin_(), end_(), current_(), lastValueEnd_(),
      lastValue_(), commentsBefore_(), features_(features), collectComments_() {
}

bool Reader::parse(const std::string& document, Value& root,
                   bool collectComments) {
  document_.assign(document.begin(), document.end());
  const char* begin = document_.c_str();
  const char* end = begin + document_.length();
  return parse(begin, end, root, collectComments);
}

bool Reader::parse(std::istream& is, Value& root, bool collectComments) {
  // Read the whole stream into the reader's own document_ (upstream #1665):
  // parse(const char*, const char*) keeps begin_/end_ pointing into the
  // buffer, and the error-message methods walk them after parse() returns.
  // A local String would leave those pointers dangling (use-after-free).
  // istreambuf_iterator instead of getline(is, doc, (char)EOF) also fixes
  // upstream #1288: 0xFF used to act as a delimiter and silently truncate
  // the document.
  document_.assign(std::istreambuf_iterator<char>(is),
                   std::istreambuf_iterator<char>());
  return parse(document_.data(), document_.data() + document_.size(), root,
               collectComments);
}

bool Reader::parse(const char* beginDoc, const char* endDoc, Value& root,
                   bool collectComments) {
  if (!features_.allowComments_) {
    collectComments = false;
  }

  begin_ = beginDoc;
  end_ = endDoc;
  collectComments_ = collectComments;
  current_ = begin_;
  lastValueEnd_ = JSONCPP_NULL;
  lastValue_ = JSONCPP_NULL;
  commentsBefore_.clear();
  errors_.clear();
  while (!nodes_.empty())
    nodes_.pop();
  nodes_.push(&root);

  bool successful = readValue();
  Token token;
  readTokenSkippingComments(token);
  if (collectComments_ && !commentsBefore_.empty())
    root.setComment(commentsBefore_, commentAfter);
  if (features_.strictRoot_) {
    if (!root.isArray() && !root.isObject()) {
      // Set error location to start of doc, ideally should be first token found
      // in doc
      token.type_ = tokenError;
      token.start_ = beginDoc;
      token.end_ = endDoc;
      addError(
          "A valid JSON document must be either an array or an object value.",
          token);
      return false;
    }
  }
  return successful;
}

bool Reader::readValue() {
  // readValue() may call itself only if it calls readObject() or ReadArray().
  // These methods execute nodes_.push() just before and nodes_.pop)() just
  // after calling readValue(). parse() executes one nodes_.push(), so > instead
  // of >=.
  if (nodes_.size() > stackLimit_g) {
#if JSON_USE_EXCEPTION
    throwRuntimeError("Exceeded stackLimit in readValue().");
#else
    // throwRuntimeError aborts; report the error instead (upstream #1619).
    Token bad = {tokenError, current_, current_};
    return addError("Exceeded stackLimit in readValue().", bad);
#endif
  }
  Token token;

  readTokenSkippingComments(token);
  bool successful = true;

  if (collectComments_ && !commentsBefore_.empty()) {
    currentValue().setComment(commentsBefore_, commentBefore);
    commentsBefore_.clear();
  }

  switch (token.type_) {
  case tokenObjectBegin:
    successful = readObject(token);
    currentValue().setOffsetLimit(current_ - begin_);
    break;
  case tokenArrayBegin:
    successful = readArray(token);
    currentValue().setOffsetLimit(current_ - begin_);
    break;
  case tokenNumber:
    successful = decodeNumber(token);
    break;
  case tokenString:
    successful = decodeString(token);
    break;
  case tokenTrue: {
    Value& cur = currentValue();
    cur.setPayloadBool(true);
    cur.setOffsetStart(token.start_ - begin_);
    cur.setOffsetLimit(token.end_ - begin_);
  } break;
  case tokenFalse: {
    Value& cur = currentValue();
    cur.setPayloadBool(false);
    cur.setOffsetStart(token.start_ - begin_);
    cur.setOffsetLimit(token.end_ - begin_);
  } break;
  case tokenNull: {
    Value& cur = currentValue();
    cur.setPayloadNull();
    cur.setOffsetStart(token.start_ - begin_);
    cur.setOffsetLimit(token.end_ - begin_);
  } break;
  case tokenArraySeparator:
  case tokenObjectEnd:
  case tokenArrayEnd:
    if (features_.allowDroppedNullPlaceholders_) {
      // "Un-read" the current token and mark the current value as a null
      // token.
      current_--;
      Value& cur = currentValue();
      cur.setPayloadNull();
      cur.setOffsetStart(current_ - begin_ - 1);
      cur.setOffsetLimit(current_ - begin_);
      break;
    } // Else, fall through...
  default:
    currentValue().setOffsetStart(token.start_ - begin_);
    currentValue().setOffsetLimit(token.end_ - begin_);
    return addError("Syntax error: value, object or array expected.", token);
  }

  if (collectComments_) {
    lastValueEnd_ = current_;
    lastValue_ = &currentValue();
  }

  return successful;
}

// Reads the next token; when comments are allowed, keeps reading past
// tokenComment until a significant token (or an error) is found. Every place
// that used to hand-roll "readToken + while comment" now goes through here.
// This is what makes allowComments == false actually reject comments
// (upstream #1502): readToken() yields tokenComment regardless of the flag,
// so in strict mode this function hands the comment token straight back and
// every caller rejects it (bad-token-type errors in readObject/readArray,
// the switch default in readValue).
bool Reader::readTokenSkippingComments(Token& token) {
  bool success = readToken(token);
  if (features_.allowComments_) {
    while (success && token.type_ == tokenComment) {
      success = readToken(token);
    }
  }
  return success;
}

bool Reader::readToken(Token& token) {
  skipSpaces();
  token.start_ = current_;
  Char c = getNextChar();
  bool ok = true;
  switch (c) {
  case '{':
    token.type_ = tokenObjectBegin;
    break;
  case '}':
    token.type_ = tokenObjectEnd;
    break;
  case '[':
    token.type_ = tokenArrayBegin;
    break;
  case ']':
    token.type_ = tokenArrayEnd;
    break;
  case '"':
    token.type_ = tokenString;
    ok = readString();
    break;
  case '/':
    token.type_ = tokenComment;
    ok = readComment();
    break;
  case '0':
  case '1':
  case '2':
  case '3':
  case '4':
  case '5':
  case '6':
  case '7':
  case '8':
  case '9':
  case '-':
    token.type_ = tokenNumber;
    readNumber();
    break;
  case 't':
    token.type_ = tokenTrue;
    ok = match("rue", 3);
    break;
  case 'f':
    token.type_ = tokenFalse;
    ok = match("alse", 4);
    break;
  case 'n':
    token.type_ = tokenNull;
    ok = match("ull", 3);
    break;
  case ',':
    token.type_ = tokenArraySeparator;
    break;
  case ':':
    token.type_ = tokenMemberSeparator;
    break;
  case 0:
    // getNextChar() returns 0 both at the end of the document and for an
    // embedded NUL byte. Only the former is end-of-stream; a NUL inside the
    // buffer is a syntax error, otherwise it hides everything after it from
    // failIfExtra (former review-report II.5, see UPSTREAM-BACKPORTS.md).
    // token.start_ still holds the position
    // from before that byte was consumed, so it tells the two cases apart.
    {
      bool const atEnd = (token.start_ == end_);
      token.type_ = atEnd ? tokenEndOfStream : tokenError;
      ok = atEnd;
    }
    break;
  default:
    ok = false;
    break;
  }
  if (!ok)
    token.type_ = tokenError;
  token.end_ = current_;
  return ok;
}

void Reader::skipSpaces() {
  Location p = current_;
  Location const end = end_;
  while (p != end) {
    Char c = *p;
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
      ++p;
    else
      break;
  }
  current_ = p;
}

bool Reader::match(const Char* pattern, int patternLength) {
  if (end_ - current_ < patternLength)
    return false;
  int index = patternLength;
  while (index--)
    if (current_[index] != pattern[index])
      return false;
  current_ += patternLength;
  return true;
}

bool Reader::readComment() {
  Location commentBegin = current_ - 1;
  Char c = getNextChar();
  bool successful = false;
  if (c == '*')
    successful = readCStyleComment();
  else if (c == '/')
    successful = readCppStyleComment();
  if (!successful)
    return false;

  if (collectComments_) {
    CommentPlacement placement = commentBefore;
    if (lastValueEnd_ && !containsNewLine(lastValueEnd_, commentBegin)) {
      if (c != '*' || !containsNewLine(commentBegin, current_)) {
        placement = commentAfterOnSameLine;
        // No newline between the last value and this comment, and none inside
        // it: the next comment can start its own scan here instead of
        // rescanning the same ever-growing prefix (quadratic time on input
        // with many same-line comments; OurReader tracks the same fact in
        // lastValueHasAComment_). lastValueEnd_ is only read by this
        // function.
        lastValueEnd_ = commentBegin;
      }
    }

    addComment(commentBegin, current_, placement);
  }
  return true;
}

String Reader::normalizeEOL(Reader::Location begin, Reader::Location end) {
  String normalized;
  normalized.reserve(static_cast<size_t>(end - begin));
  Reader::Location current = begin;
  while (current != end) {
    char c = *current++;
    if (c == '\r') {
      if (current != end && *current == '\n')
        // convert dos EOL
        ++current;
      // convert Mac EOL
      normalized += '\n';
    } else {
      normalized += c;
    }
  }
  return normalized;
}

void Reader::addComment(Location begin, Location end,
                        CommentPlacement placement) {
  assert(collectComments_);
  const String& normalized = normalizeEOL(begin, end);
  if (placement == commentAfterOnSameLine) {
    assert(lastValue_ != JSONCPP_NULL);
    lastValue_->setComment(normalized, placement);
  } else {
    commentsBefore_ += normalized;
  }
}

// A comment ends at the first "*/" whose '/' lies inside the document, so a
// trailing "/*/" is an unterminated comment rather than "/*" + "/".
bool Reader::readCStyleComment() {
  while (current_ != end_) {
    Char c = getNextChar();
    if (c == '*' && current_ != end_ && *current_ == '/')
      break;
  }
  return current_ != end_ && getNextChar() == '/';
}

bool Reader::readCppStyleComment() {
  while (current_ != end_) {
    Char c = getNextChar();
    if (c == '\n')
      break;
    if (c == '\r') {
      // Consume DOS EOL. It will be normalized in addComment.
      if (current_ != end_ && *current_ == '\n')
        getNextChar();
      // Break on Moc OS 9 EOL.
      break;
    }
  }
  return true;
}

void Reader::readNumber() {
  Location p = current_;
  Location const end = end_;
  Location cur = p;
  char c = '0'; // stopgap for already consumed character
  // integral part
  while (c >= '0' && c <= '9')
    c = (cur = p) < end ? *p++ : '\0';
  // fractional part
  if (c == '.') {
    c = (cur = p) < end ? *p++ : '\0';
    while (c >= '0' && c <= '9')
      c = (cur = p) < end ? *p++ : '\0';
  }
  // exponential part
  if (c == 'e' || c == 'E') {
    c = (cur = p) < end ? *p++ : '\0';
    if (c == '+' || c == '-')
      c = (cur = p) < end ? *p++ : '\0';
    while (c >= '0' && c <= '9')
      c = (cur = p) < end ? *p++ : '\0';
  }
  current_ = cur;
}

bool Reader::readString() {
  Location p = current_;
  Location const end = end_;
  Char c = '\0';
  while (p != end) {
    c = *p++;
    if (c == '\\') {
      if (p != end)
        ++p;
    } else if (c == '"') {
      break;
    }
  }
  current_ = p;
  return c == '"';
}

bool Reader::readObject(Token& token) {
  Token tokenName;
  String name;
  bool firstMember = true;
  Value& obj = currentValue();
  obj.setPayloadObject();
  obj.setOffsetStart(token.start_ - begin_);
  while (readTokenSkippingComments(tokenName)) {
    if (tokenName.type_ == tokenObjectEnd && firstMember) // empty object
      return true;
    firstMember = false;
    Location keyBegin = JSONCPP_NULL;
    Location keyEnd = JSONCPP_NULL;
    if (tokenName.type_ == tokenString) {
      // Fast path when key contains no escapes, quotes, or control chars.
      Location const rawBegin = tokenName.start_ + 1;
      Location const rawEnd = tokenName.end_ - 1;
      if (isPlainJsonString(rawBegin, rawEnd)) {
        keyBegin = rawBegin;
        keyEnd = rawEnd;
      } else {
        name.clear();
        if (!decodeString(tokenName, name))
          return recoverFromError(tokenObjectEnd);
        keyBegin = name.data();
        keyEnd = keyBegin + name.size();
      }
    } else if (tokenName.type_ == tokenNumber && features_.allowNumericKeys_) {
      Value numberName;
      if (!decodeNumber(tokenName, numberName))
        return recoverFromError(tokenObjectEnd);
      name = numberName.asString();
      keyBegin = name.data();
      keyEnd = keyBegin + name.size();
    } else {
      break;
    }

    Token colon;
    if (!readToken(colon) || colon.type_ != tokenMemberSeparator) {
      return addErrorAndRecover("Missing ':' after object member name", colon,
                                tokenObjectEnd);
    }
    Value* value = obj.demandObjectMember(keyBegin, keyEnd, false);
    nodes_.push(value);
    bool ok = readValue();
    nodes_.pop();
    if (!ok) // error already set
      return recoverFromError(tokenObjectEnd);

    Token comma;
    if (!readTokenSkippingComments(comma) ||
        (comma.type_ != tokenObjectEnd && comma.type_ != tokenArraySeparator)) {
      return addErrorAndRecover("Missing ',' or '}' in object declaration",
                                comma, tokenObjectEnd);
    }
    if (comma.type_ == tokenObjectEnd)
      return true;
  }
  return addErrorAndRecover("Missing '}' or object member name", tokenName,
                            tokenObjectEnd);
}

bool Reader::readArray(Token& token) {
  Value& arr = currentValue();
  arr.setPayloadArray();
  arr.setOffsetStart(token.start_ - begin_);
  skipSpaces();
  if (current_ != end_ && *current_ == ']') // empty array
  {
    Token endArray;
    readToken(endArray);
    return true;
  }
  ArrayIndex index = 0;
  for (;;) {
    Value& value = arr.appendArrayElement(index++);
    nodes_.push(&value);
    bool ok = readValue();
    nodes_.pop();
    if (!ok) // error already set
      return recoverFromError(tokenArrayEnd);

    Token currentToken;
    // Accept Comment after last item in the array.
    ok = readTokenSkippingComments(currentToken);
    bool badTokenType = (currentToken.type_ != tokenArraySeparator &&
                         currentToken.type_ != tokenArrayEnd);
    if (!ok || badTokenType) {
      return addErrorAndRecover("Missing ',' or ']' in array declaration",
                                currentToken, tokenArrayEnd);
    }
    if (currentToken.type_ == tokenArrayEnd)
      break;
  }
  return true;
}

bool Reader::decodeNumber(Token& token) {
  Value& cur = currentValue();
  if (!decodeNumber(token, cur))
    return false;
  cur.setOffsetStart(token.start_ - begin_);
  cur.setOffsetLimit(token.end_ - begin_);
  return true;
}

// RFC 8259 number grammar: -? int frac? exp?, where int is at least one
// digit and frac/exp must contain at least one digit when present. Applied
// before any numeric conversion because iostream/strtod accept non-JSON forms
// like "+5", "-.5", "1." and "1e", and the integer path used to turn a bare
// "-" into 0. Leading zeros ("01") are still tolerated, as they always were.
static const char* skipDigits(const char* p, const char* end) {
  while (p != end && *p >= '0' && *p <= '9')
    ++p;
  return p;
}

static bool isValidJsonNumber(const char* begin, const char* end) {
  const char* p = begin;
  if (p != end && *p == '-')
    ++p;
  const char* intStart = p;
  p = skipDigits(p, end);
  if (p == intStart)
    return false;
  if (p != end && *p == '.') {
    ++p;
    const char* fracStart = p;
    p = skipDigits(p, end);
    if (p == fracStart)
      return false;
  }
  if (p != end && (*p == 'e' || *p == 'E')) {
    ++p;
    if (p != end && (*p == '+' || *p == '-'))
      ++p;
    const char* expStart = p;
    p = skipDigits(p, end);
    if (p == expStart)
      return false;
  }
  return p == end;
}

// The zero-allocation exact fast path below needs two things this fork cannot
// assume on every supported target:
//  (a) a 64-bit accumulator. With JSON_NO_INT64, LargestUInt is 32 bits and
//      accumulating 10-15 significant digits would wrap silently.
//  (b) single-operation round-trip arithmetic. Under x87 excess precision
//      (__FLT_EVAL_METHOD__ == 2, e.g. MinGW i686 without -msse2
//      -mfpmath=sse) `mantissa * 10^k` is evaluated in an 80-bit register and
//      rounded twice on store, which can be 1 ULP off the correctly rounded
//      result. This is measurable: ~1 in 6000 literals with 13-15
//      significant digits.
// When either condition fails the code always uses the strtod fallback.
#if defined(JSON_HAS_INT64) &&                                                 \
    (!defined(__FLT_EVAL_METHOD__) || __FLT_EVAL_METHOD__ == 0)
#define JSONCPP_FAST_DOUBLE_PARSE 1
#else
#define JSONCPP_FAST_DOUBLE_PARSE 0
#endif

// Zero-allocation fast path for exact IEEE-754 double parsing (<= 15
// significant digits and |exp10| <= 22, where both mantissa and 10^|exp10| are
// exact doubles so a single multiply/divide is correctly rounded to 0 ULP).
// Falls back to stack-buffered strtod for edge cases.
// Caller guarantees [begin, end) satisfies isValidJsonNumber().
static bool parseJsonDouble(const char* begin, const char* end, double& out) {
#if JSONCPP_FAST_DOUBLE_PARSE
  static const double kPow10[23] = {
      1e0,  1e1,  1e2,  1e3,  1e4,  1e5,  1e6,  1e7,  1e8,  1e9,  1e10, 1e11,
      1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22};

  const char* p = begin;
  bool negative = false;
  if (p != end && *p == '-') {
    negative = true;
    ++p;
  }

  // Exact fast path: accumulate significant digits into a 64-bit integer.
  // Value = mantissa * 10^(intSigLen - sigDigits + parsedExp).
  Value::LargestUInt mantissa = 0;
  int sigDigits = 0;
  int trailingZeros = 0;
  int intSigLen = 0;
  bool nonZero = false;
  bool exactFast = true;

  while (p != end && *p >= '0' && *p <= '9') {
    unsigned int d = static_cast<unsigned int>(*p++ - '0');
    if (nonZero) {
      ++intSigLen;
      if (d == 0) {
        ++trailingZeros;
      } else if (exactFast) {
        if (sigDigits + trailingZeros + 1 <= 15) {
          while (trailingZeros > 0) {
            mantissa *= 10;
            ++sigDigits;
            --trailingZeros;
          }
          mantissa = mantissa * 10 + d;
          ++sigDigits;
        } else {
          exactFast = false;
        }
      }
    } else if (d != 0) {
      nonZero = true;
      intSigLen = 1;
      mantissa = d;
      sigDigits = 1;
    }
  }

  if (p != end && *p == '.') {
    ++p;
    while (p != end && *p >= '0' && *p <= '9') {
      unsigned int d = static_cast<unsigned int>(*p++ - '0');
      if (nonZero) {
        if (d == 0) {
          ++trailingZeros;
        } else if (exactFast) {
          if (sigDigits + trailingZeros + 1 <= 15) {
            while (trailingZeros > 0) {
              mantissa *= 10;
              ++sigDigits;
              --trailingZeros;
            }
            mantissa = mantissa * 10 + d;
            ++sigDigits;
          } else {
            exactFast = false;
          }
        }
      } else if (d != 0) {
        nonZero = true;
        mantissa = d;
        sigDigits = 1;
      } else {
        --intSigLen;
      }
    }
  }

  int parsedExp = 0;
  if (p != end && (*p == 'e' || *p == 'E')) {
    ++p;
    bool expNeg = false;
    if (p != end && (*p == '+' || *p == '-')) {
      expNeg = (*p == '-');
      ++p;
    }
    while (p != end && *p >= '0' && *p <= '9') {
      if (parsedExp < 10000)
        parsedExp = parsedExp * 10 + (*p - '0');
      ++p;
    }
    if (expNeg)
      parsedExp = -parsedExp;
  }

  if (!nonZero) {
    out = negative ? -0.0 : 0.0;
    return true;
  }

  if (exactFast) {
    int const exp10 = intSigLen - sigDigits + parsedExp;
    if (exp10 >= -22 && exp10 <= 22) {
      double d = static_cast<double>(mantissa);
      if (exp10 > 0)
        d *= kPow10[exp10];
      else if (exp10 < 0)
        d /= kPow10[-exp10];
      out = negative ? -d : d;
      return true;
    }
  }
#endif // JSONCPP_FAST_DOUBLE_PARSE

  // Fallback: stack-buffered strtod. JSON numbers always use '.', so it is
  // rewritten to the current locale's decimal point first. This is the same
  // rewrite the non-MSVC branch always used; `_strtod_l` is deliberately not
  // used here because a namespace-scope locale object with a destructor makes
  // parses from other translation units' static destructors undefined, while
  // a lazily created one is not thread-safe on VS2005 / gcc 4.x.
  size_t const len = static_cast<size_t>(end - begin);
  char stackBuf[128];
  String heapBuf;
  char* buf = stackBuf;
  if (len >= sizeof(stackBuf)) {
    heapBuf.resize(len + 1);
    buf = &heapBuf[0];
  }
  std::memcpy(buf, begin, len);
  buf[len] = '\0';
  fixNumericLocaleInput(buf, buf + len);

  char* endPtr = JSONCPP_NULL;
  errno = 0;
  double value = std::strtod(buf, &endPtr);
  if (endPtr != buf + len)
    return false;
  if (errno == ERANGE) {
    if (value == HUGE_VAL) {
      value = std::numeric_limits<double>::infinity();
    } else if (value == -HUGE_VAL) {
      value = -std::numeric_limits<double>::infinity();
    } else if (value == 0.0) {
      // Total underflow to zero (e.g. "1e-999") is rejected, as the iostream
      // path always did on MSVC and as upstream master does. Before this
      // rewrite libstdc++ silently accepted it as 0.0, so the old behavior was
      // platform dependent; this makes it uniform.
      return false;
    }
  }
  out = value;
  return true;
}

bool Reader::decodeNumber(Token& token, Value& decoded) {
  // Attempts to parse the number as an integer in a single pass. If it
  // contains fractional/exponent parts or exceeds integer range, validate and
  // decode as double.
  Location current = token.start_;
  if (current == token.end_)
    return addError(
        "'" + String(token.start_, token.end_) + "' is not a number.", token);
  bool isNegative = *current == '-';
  if (isNegative)
    ++current;
  if (current == token.end_ || *current < '0' || *current > '9')
    return addError(
        "'" + String(token.start_, token.end_) + "' is not a number.", token);
  Value::LargestUInt maxIntegerValue =
      isNegative ? Value::LargestUInt(Value::maxLargestInt) + 1
                 : Value::maxLargestUInt;
  Value::LargestUInt threshold = maxIntegerValue / 10;
  Value::LargestUInt value = 0;
  while (current < token.end_) {
    Char c = *current++;
    if (c < '0' || c > '9') {
      if (!isValidJsonNumber(token.start_, token.end_))
        return addError("'" + String(token.start_, token.end_) +
                            "' is not a number.",
                        token);
      return decodeDouble(token, decoded);
    }
    Value::UInt digit(static_cast<Value::UInt>(c - '0'));
    if (value >= threshold) {
      if (value > threshold || current != token.end_ ||
          digit > maxIntegerValue % 10) {
        if (!isValidJsonNumber(token.start_, token.end_))
          return addError("'" + String(token.start_, token.end_) +
                              "' is not a number.",
                          token);
        return decodeDouble(token, decoded);
      }
    }
    value = value * 10 + digit;
  }
  if (isNegative && value == maxIntegerValue)
    decoded.setPayloadInt(Value::minLargestInt);
  else if (isNegative)
    decoded.setPayloadInt(-Value::LargestInt(value));
  else if (value <= Value::LargestUInt(Value::maxInt))
    decoded.setPayloadInt(Value::LargestInt(value));
  else
    decoded.setPayloadUInt(value);
  return true;
}

bool Reader::decodeDouble(Token& token) {
  Value& cur = currentValue();
  if (!decodeDouble(token, cur))
    return false;
  cur.setOffsetStart(token.start_ - begin_);
  cur.setOffsetLimit(token.end_ - begin_);
  return true;
}

bool Reader::decodeDouble(Token& token, Value& decoded) {
  double value = 0.0;
  if (!parseJsonDouble(token.start_, token.end_, value)) {
    return addError(
        "'" + String(token.start_, token.end_) + "' is not a number.", token);
  }
  decoded.setPayloadDouble(value);
  return true;
}

bool Reader::decodeString(Token& token) {
  Location const rawBegin = token.start_ + 1;
  Location const rawEnd = token.end_ - 1;
  Value& cur = currentValue();
  if (isPlainJsonString(rawBegin, rawEnd)) {
    cur.setPayloadString(rawBegin, static_cast<unsigned>(rawEnd - rawBegin));
    cur.setOffsetStart(token.start_ - begin_);
    cur.setOffsetLimit(token.end_ - begin_);
    return true;
  }
  String decoded_string;
  if (!decodeString(token, decoded_string))
    return false;
  cur.setPayloadString(decoded_string.data(),
                       static_cast<unsigned>(decoded_string.size()));
  cur.setOffsetStart(token.start_ - begin_);
  cur.setOffsetLimit(token.end_ - begin_);
  return true;
}

// The opening quote of the token terminates the string; a single-quoted
// string may legally contain '"'.
bool Reader::decodeString(Token& token, String& decoded) {
  Char const quote = *token.start_;
  decoded.reserve(static_cast<size_t>(token.end_ - token.start_ - 2));
  Location current = token.start_ + 1; // skip '"'
  Location end = token.end_ - 1;       // do not include '"'
  Location chunkStart = current;
  while (current != end) {
    Char c = *current++;
    if (c == quote) {
      if (current - 1 > chunkStart)
        decoded.append(chunkStart,
                       static_cast<size_t>((current - 1) - chunkStart));
      return true;
    }
    if (c == '\\') {
      if (current - 1 > chunkStart)
        decoded.append(chunkStart,
                       static_cast<size_t>((current - 1) - chunkStart));
      if (current == end)
        return addError("Empty escape sequence in string", token, current);
      Char escape = *current++;
      switch (escape) {
      case '"':
        decoded += '"';
        break;
      case '/':
        decoded += '/';
        break;
      case '\\':
        decoded += '\\';
        break;
      case 'b':
        decoded += '\b';
        break;
      case 'f':
        decoded += '\f';
        break;
      case 'n':
        decoded += '\n';
        break;
      case 'r':
        decoded += '\r';
        break;
      case 't':
        decoded += '\t';
        break;
      case 'u': {
        unsigned int unicode;
        if (!decodeUnicodeCodePoint(token, current, end, unicode))
          return false;
        appendCodePointToUTF8(decoded, unicode);
      } break;
      default:
        return addError("Bad escape sequence in string", token, current);
      }
      chunkStart = current;
    } else if (static_cast<unsigned char>(c) < 0x20) {
      return addError("Control character in string", token, current - 1);
    }
  }
  if (current > chunkStart)
    decoded.append(chunkStart, static_cast<size_t>(current - chunkStart));
  return true;
}

bool Reader::decodeUnicodeCodePoint(Token& token, Location& current,
                                    Location end, unsigned int& unicode) {

  if (!decodeUnicodeEscapeSequence(token, current, end, unicode))
    return false;
  if (unicode >= 0xD800 && unicode <= 0xDBFF) {
    // surrogate pairs
    if (end - current < 6)
      return addError(
          "additional six characters expected to parse unicode surrogate pair.",
          token, current);
    if (*(current++) == '\\' && *(current++) == 'u') {
      unsigned int surrogatePair;
      if (decodeUnicodeEscapeSequence(token, current, end, surrogatePair)) {
        // The second half must be a low surrogate (U+DC00..U+DFFF). Without
        // this check "\uD800\u0041" silently produced a wrong code point and
        // a lone low surrogate was emitted as invalid UTF-8 (CESU-8).
        if (surrogatePair < 0xDC00 || surrogatePair > 0xDFFF)
          return addError("invalid low surrogate in unicode surrogate pair",
                          token, current);
        unicode = 0x10000 + ((unicode & 0x3FF) << 10) + (surrogatePair & 0x3FF);
      } else
        return false;
    } else
      return addError("expecting another \\u token to begin the second half of "
                      "a unicode surrogate pair",
                      token, current);
  } else if (unicode >= 0xDC00 && unicode <= 0xDFFF) {
    // A low surrogate may only follow a high one; on its own it has no code
    // point and would be emitted as a 3-byte CESU-8 sequence.
    return addError("unexpected lone low surrogate in unicode escape sequence",
                    token, current);
  }
  return true;
}

bool Reader::decodeUnicodeEscapeSequence(Token& token, Location& current,
                                         Location end,
                                         unsigned int& ret_unicode) {
  if (end - current < 4)
    return addError(
        "Bad unicode escape sequence in string: four digits expected.", token,
        current);
  int unicode = 0;
  for (int index = 0; index < 4; ++index) {
    Char c = *current++;
    unicode *= 16;
    if (c >= '0' && c <= '9')
      unicode += c - '0';
    else if (c >= 'a' && c <= 'f')
      unicode += c - 'a' + 10;
    else if (c >= 'A' && c <= 'F')
      unicode += c - 'A' + 10;
    else
      return addError(
          "Bad unicode escape sequence in string: hexadecimal digit expected.",
          token, current);
  }
  ret_unicode = static_cast<unsigned int>(unicode);
  return true;
}

bool Reader::addError(const String& message, Token& token, Location extra) {
  ErrorInfo info;
  info.token_ = token;
  info.message_ = message;
  info.extra_ = extra;
  errors_.push_back(info);
  return false;
}

bool Reader::recoverFromError(TokenType skipUntilToken) {
  size_t const errorCount = errors_.size();
  Token skip;
  for (;;) {
    if (!readToken(skip))
      errors_.resize(errorCount); // discard errors caused by recovery
    if (skip.type_ == skipUntilToken || skip.type_ == tokenEndOfStream)
      break;
  }
  errors_.resize(errorCount);
  return false;
}

bool Reader::addErrorAndRecover(const String& message, Token& token,
                                TokenType skipUntilToken) {
  addError(message, token);
  return recoverFromError(skipUntilToken);
}

Value& Reader::currentValue() { return *(nodes_.top()); }

Reader::Char Reader::getNextChar() {
  if (current_ == end_)
    return 0;
  return *current_++;
}

void Reader::getLocationLineAndColumn(Location location, int& line,
                                      int& column) const {
  Location current = begin_;
  Location lastLineStart = current;
  line = 0;
  while (current < location && current != end_) {
    Char c = *current++;
    if (c == '\r') {
      if (current != end_ && *current == '\n')
        ++current;
      lastLineStart = current;
      ++line;
    } else if (c == '\n') {
      lastLineStart = current;
      ++line;
    }
  }
  // column & line start at 1
  column = int(location - lastLineStart) + 1;
  ++line;
}

String Reader::getLocationLineAndColumn(Location location) const {
  int line, column;
  getLocationLineAndColumn(location, line, column);
  char buffer[18 + 16 + 16 + 1] = {0};
  jsoncpp_snprintf(buffer, sizeof(buffer), "Line %d, Column %d", line, column);
  return buffer;
}

// Deprecated. Preserved for backward compatibility
String Reader::getFormatedErrorMessages() const {
  return getFormattedErrorMessages();
}

String Reader::getFormattedErrorMessages() const {
  String formattedMessage;
  for (Errors::const_iterator itError = errors_.begin();
       itError != errors_.end(); ++itError) {
    const ErrorInfo& error = *itError;
    formattedMessage +=
        "* " + getLocationLineAndColumn(error.token_.start_) + "\n";
    formattedMessage += "  " + error.message_ + "\n";
    if (error.extra_)
      formattedMessage +=
          "See " + getLocationLineAndColumn(error.extra_) + " for detail.\n";
  }
  return formattedMessage;
}

std::vector<Reader::StructuredError> Reader::getStructuredErrors() const {
  std::vector<Reader::StructuredError> allErrors;
  for (Errors::const_iterator itError = errors_.begin();
       itError != errors_.end(); ++itError) {
    const ErrorInfo& error = *itError;
    Reader::StructuredError structured;
    structured.offset_start = error.token_.start_ - begin_;
    structured.offset_limit = error.token_.end_ - begin_;
    structured.message = error.message_;
    allErrors.push_back(structured);
  }
  return allErrors;
}

bool Reader::pushError(const Value& value, const String& message) {
  ptrdiff_t const length = end_ - begin_;
  if (value.getOffsetStart() > length || value.getOffsetLimit() > length)
    return false;
  Token token;
  token.type_ = tokenError;
  token.start_ = begin_ + value.getOffsetStart();
  token.end_ = begin_ + value.getOffsetLimit();
  ErrorInfo info;
  info.token_ = token;
  info.message_ = message;
  info.extra_ = JSONCPP_NULL;
  errors_.push_back(info);
  return true;
}

bool Reader::pushError(const Value& value, const String& message,
                       const Value& extra) {
  ptrdiff_t const length = end_ - begin_;
  if (value.getOffsetStart() > length || value.getOffsetLimit() > length ||
      extra.getOffsetLimit() > length)
    return false;
  Token token;
  token.type_ = tokenError;
  token.start_ = begin_ + value.getOffsetStart();
  token.end_ = begin_ + value.getOffsetLimit();
  ErrorInfo info;
  info.token_ = token;
  info.message_ = message;
  info.extra_ = begin_ + extra.getOffsetStart();
  errors_.push_back(info);
  return true;
}

bool Reader::good() const { return errors_.empty(); }

// Originally copied from the Features class (now deprecated), used internally
// for features implementation.
class OurFeatures {
public:
  static OurFeatures all();
  bool allowComments_;
  bool allowTrailingCommas_;
  bool strictRoot_;
  bool allowDroppedNullPlaceholders_;
  bool allowNumericKeys_;
  bool allowSingleQuotes_;
  bool failIfExtra_;
  bool rejectDupKeys_;
  bool allowSpecialFloats_;
  bool skipBom_;
  size_t stackLimit_;
}; // OurFeatures

OurFeatures OurFeatures::all() { return OurFeatures(); }

// Implementation of class Reader
// ////////////////////////////////

// Originally copied from the Reader class (now deprecated), used internally
// for implementing JSON reading.
class OurReader {
public:
  typedef char Char;
  typedef const Char* Location;

  JSONCPP_OP_EXPLICIT OurReader(OurFeatures const& features);
  bool parse(const char* beginDoc, const char* endDoc, Value& root,
             bool collectComments = true);
  String getFormattedErrorMessages() const;
  std::vector<CharReader::StructuredError> getStructuredErrors() const;
  bool good() const { return errors_.empty(); }

private:
  OurReader(OurReader const&);      // no impl
  void operator=(OurReader const&); // no impl

  enum TokenType {
    tokenEndOfStream = 0,
    tokenObjectBegin,
    tokenObjectEnd,
    tokenArrayBegin,
    tokenArrayEnd,
    tokenString,
    tokenNumber,
    tokenTrue,
    tokenFalse,
    tokenNull,
    tokenNaN,
    tokenPosInf,
    tokenNegInf,
    tokenArraySeparator,
    tokenMemberSeparator,
    tokenComment,
    tokenError
  };

  class Token {
  public:
    Token()
        : type_(tokenError), start_(JSONCPP_NULL), end_(JSONCPP_NULL),
          hasEscape_(false) {}
    TokenType type_;
    Location start_;
    Location end_;
    // Set by readString()/readStringSingleQuote(): the raw token body needs
    // escape processing, so the caller must not copy it verbatim.
    bool hasEscape_;
  };

  class ErrorInfo {
  public:
    Token token_;
    String message_;
    Location extra_;
  };

  typedef std::deque<ErrorInfo> Errors;

  bool readToken(Token& token);
  void skipSpaces();
  void skipBom(bool skipBom);
  bool match(const Char* pattern, int patternLength);
  bool readComment();
  bool readCStyleComment(bool* containsNewLineResult);
  bool readCppStyleComment();
  bool readString(Token& token);
  bool readStringSingleQuote(Token& token);
  bool readNumber(bool checkInf);
  bool readValue();
  bool readObject(Token& token);
  bool readArray(Token& token);
  bool decodeNumber(Token& token);
  bool decodeNumber(Token& token, Value& decoded);
  bool decodeString(Token& token);
  bool decodeString(Token& token, String& decoded);
  bool decodeDouble(Token& token);
  bool decodeDouble(Token& token, Value& decoded);
  bool decodeUnicodeCodePoint(Token& token, Location& current, Location end,
                              unsigned int& unicode);
  bool decodeUnicodeEscapeSequence(Token& token, Location& current,
                                   Location end, unsigned int& unicode);
  bool addError(const String& message, Token& token,
                Location extra = JSONCPP_NULL);
  bool recoverFromError(TokenType skipUntilToken);
  bool addErrorAndRecover(const String& message, Token& token,
                          TokenType skipUntilToken);
  void skipUntilSpace();
  Value& currentValue();
  Char getNextChar();
  void getLocationLineAndColumn(Location location, int& line,
                                int& column) const;
  String getLocationLineAndColumn(Location location) const;
  void addComment(Location begin, Location end, CommentPlacement placement);
  bool readTokenSkippingComments(Token& token);
  void skipCommentTokens();

  static String normalizeEOL(Location begin, Location end);
  static bool containsNewLine(Location begin, Location end);

  typedef std::vector<Value*> Nodes;

  Nodes nodes_;
  Errors errors_;
  Location begin_;
  Location end_;
  Location current_;
  Location lastValueEnd_;
  Value* lastValue_;
  bool lastValueHasAComment_;
  String commentsBefore_;
  String decodeScratch_;

  OurFeatures const features_;
  bool collectComments_;
}; // OurReader

// complete copy of Read impl, for OurReader

bool OurReader::containsNewLine(OurReader::Location begin,
                                OurReader::Location end) {
  newlineScanByteCountForTesting() += static_cast<size_t>(end - begin);
  for (; begin < end; ++begin)
    if (*begin == '\n' || *begin == '\r')
      return true;
  return false;
}

OurReader::OurReader(OurFeatures const& features)
    : nodes_(), errors_(), begin_(JSONCPP_NULL), end_(JSONCPP_NULL),
      current_(JSONCPP_NULL), lastValueEnd_(JSONCPP_NULL),
      lastValue_(JSONCPP_NULL), lastValueHasAComment_(false), commentsBefore_(),
      decodeScratch_(), features_(features), collectComments_(false) {}

bool OurReader::parse(const char* beginDoc, const char* endDoc, Value& root,
                      bool collectComments) {
  if (!features_.allowComments_) {
    collectComments = false;
  }

  begin_ = beginDoc;
  end_ = endDoc;
  collectComments_ = collectComments;
  current_ = begin_;
  lastValueEnd_ = JSONCPP_NULL;
  lastValue_ = JSONCPP_NULL;
  lastValueHasAComment_ = false;
  commentsBefore_.clear();
  errors_.clear();
  nodes_.clear();
  nodes_.push_back(&root);

  // skip byte order mark if it exists at the beginning of the UTF-8 text.
  skipBom(features_.skipBom_);
  bool successful = readValue();
  nodes_.pop_back();
  Token token;
  readTokenSkippingComments(token);
  if (features_.failIfExtra_ && (token.type_ != tokenEndOfStream)) {
    addError("Extra non-whitespace after JSON value.", token);
    return false;
  }
  if (collectComments_ && !commentsBefore_.empty())
    root.setComment(commentsBefore_, commentAfter);
  if (features_.strictRoot_) {
    if (!root.isArray() && !root.isObject()) {
      // Set error location to start of doc, ideally should be first token found
      // in doc
      token.type_ = tokenError;
      token.start_ = beginDoc;
      token.end_ = endDoc;
      addError(
          "A valid JSON document must be either an array or an object value.",
          token);
      return false;
    }
  }
  return successful;
}

bool OurReader::readValue() {
  //  To preserve the old behaviour we cast size_t to int.
  if (nodes_.size() > features_.stackLimit_) {
#if JSON_USE_EXCEPTION
    throwRuntimeError("Exceeded stackLimit in readValue().");
#else
    // throwRuntimeError aborts; report the error instead (upstream #1619).
    Token bad;
    bad.type_ = tokenError;
    bad.start_ = current_;
    bad.end_ = current_;
    return addError("Exceeded stackLimit in readValue().", bad);
#endif
  }
  Token token;
  readTokenSkippingComments(token);
  bool successful = true;

  if (collectComments_ && !commentsBefore_.empty()) {
    currentValue().setComment(commentsBefore_, commentBefore);
    commentsBefore_.clear();
  }

  switch (token.type_) {
  case tokenObjectBegin:
    successful = readObject(token);
    currentValue().setOffsetLimit(current_ - begin_);
    break;
  case tokenArrayBegin:
    successful = readArray(token);
    currentValue().setOffsetLimit(current_ - begin_);
    break;
  case tokenNumber:
    successful = decodeNumber(token);
    break;
  case tokenString:
    successful = decodeString(token);
    break;
  case tokenTrue: {
    Value& cur = currentValue();
    cur.setPayloadBool(true);
    cur.setOffsetStart(token.start_ - begin_);
    cur.setOffsetLimit(token.end_ - begin_);
  } break;
  case tokenFalse: {
    Value& cur = currentValue();
    cur.setPayloadBool(false);
    cur.setOffsetStart(token.start_ - begin_);
    cur.setOffsetLimit(token.end_ - begin_);
  } break;
  case tokenNull: {
    Value& cur = currentValue();
    cur.setPayloadNull();
    cur.setOffsetStart(token.start_ - begin_);
    cur.setOffsetLimit(token.end_ - begin_);
  } break;
  case tokenNaN: {
    Value& cur = currentValue();
    cur.setPayloadDouble(std::numeric_limits<double>::quiet_NaN());
    cur.setOffsetStart(token.start_ - begin_);
    cur.setOffsetLimit(token.end_ - begin_);
  } break;
  case tokenPosInf: {
    Value& cur = currentValue();
    cur.setPayloadDouble(std::numeric_limits<double>::infinity());
    cur.setOffsetStart(token.start_ - begin_);
    cur.setOffsetLimit(token.end_ - begin_);
  } break;
  case tokenNegInf: {
    Value& cur = currentValue();
    cur.setPayloadDouble(-std::numeric_limits<double>::infinity());
    cur.setOffsetStart(token.start_ - begin_);
    cur.setOffsetLimit(token.end_ - begin_);
  } break;
  case tokenArraySeparator:
  case tokenObjectEnd:
  case tokenArrayEnd:
    if (features_.allowDroppedNullPlaceholders_) {
      // "Un-read" the current token and mark the current value as a null
      // token.
      current_--;
      Value& cur = currentValue();
      cur.setPayloadNull();
      cur.setOffsetStart(current_ - begin_ - 1);
      cur.setOffsetLimit(current_ - begin_);
      break;
    } // else, fall through ...
  default:
    currentValue().setOffsetStart(token.start_ - begin_);
    currentValue().setOffsetLimit(token.end_ - begin_);
    return addError("Syntax error: value, object or array expected.", token);
  }

  if (collectComments_) {
    lastValueEnd_ = current_;
    lastValueHasAComment_ = false;
    lastValue_ = &currentValue();
  }

  return successful;
}

bool OurReader::readTokenSkippingComments(Token& token) {
  bool success = readToken(token);
  if (features_.allowComments_) {
    while (success && token.type_ == tokenComment) {
      success = readToken(token);
    }
  }
  return success;
}

bool OurReader::readToken(Token& token) {
  skipSpaces();
  token.start_ = current_;
  Char c = getNextChar();
  bool ok = true;
  switch (c) {
  case '{':
    token.type_ = tokenObjectBegin;
    break;
  case '}':
    token.type_ = tokenObjectEnd;
    break;
  case '[':
    token.type_ = tokenArrayBegin;
    break;
  case ']':
    token.type_ = tokenArrayEnd;
    break;
  case '"':
    token.type_ = tokenString;
    ok = readString(token);
    break;
  case '\'':
    if (features_.allowSingleQuotes_) {
      token.type_ = tokenString;
      ok = readStringSingleQuote(token);
    } else {
      // If we don't allow single quotes, this is a failure case.
      ok = false;
    }
    break;
  case '/':
    token.type_ = tokenComment;
    ok = readComment();
    break;
  case '0':
  case '1':
  case '2':
  case '3':
  case '4':
  case '5':
  case '6':
  case '7':
  case '8':
  case '9':
    token.type_ = tokenNumber;
    readNumber(false);
    break;
  case '-':
    if (readNumber(true)) {
      token.type_ = tokenNumber;
    } else {
      token.type_ = tokenNegInf;
      ok = features_.allowSpecialFloats_ && match("nfinity", 7);
    }
    break;
  case '+':
    if (readNumber(true)) {
      token.type_ = tokenNumber;
    } else {
      token.type_ = tokenPosInf;
      ok = features_.allowSpecialFloats_ && match("nfinity", 7);
    }
    break;
  case 't':
    token.type_ = tokenTrue;
    ok = match("rue", 3);
    break;
  case 'f':
    token.type_ = tokenFalse;
    ok = match("alse", 4);
    break;
  case 'n':
    token.type_ = tokenNull;
    ok = match("ull", 3);
    break;
  case 'N':
    if (features_.allowSpecialFloats_) {
      token.type_ = tokenNaN;
      ok = match("aN", 2);
    } else {
      ok = false;
    }
    break;
  case 'I':
    if (features_.allowSpecialFloats_) {
      token.type_ = tokenPosInf;
      ok = match("nfinity", 7);
    } else {
      ok = false;
    }
    break;
  case ',':
    token.type_ = tokenArraySeparator;
    break;
  case ':':
    token.type_ = tokenMemberSeparator;
    break;
  case 0:
    // getNextChar() returns 0 both at the end of the document and for an
    // embedded NUL byte. Only the former is end-of-stream; a NUL inside the
    // buffer is a syntax error, otherwise it hides everything after it from
    // failIfExtra (former review-report II.5, see UPSTREAM-BACKPORTS.md).
    // token.start_ still holds the position
    // from before that byte was consumed, so it tells the two cases apart.
    {
      bool const atEnd = (token.start_ == end_);
      token.type_ = atEnd ? tokenEndOfStream : tokenError;
      ok = atEnd;
    }
    break;
  default:
    ok = false;
    break;
  }
  if (!ok)
    token.type_ = tokenError;
  token.end_ = current_;
  return ok;
}

void OurReader::skipSpaces() {
  Location p = current_;
  Location const end = end_;
  while (p != end) {
    Char c = *p;
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
      ++p;
    else
      break;
  }
  current_ = p;
}

// Skip whitespace and any comments, leaving current_ at the next significant
// character. Consumed comments are recorded (commentsBefore_) so the next
// value still receives them; if none follows they are simply not attached.
// This lets callers peek for a delimiter that is preceded by comments (e.g. a
// ']' after a trailing comma -- see readArray and upstream #1500).
void OurReader::skipCommentTokens() {
  skipSpaces();
  if (!features_.allowComments_)
    return;
  while (current_ != end_ && *current_ == '/' && (current_ + 1) != end_ &&
         (current_[1] == '/' || current_[1] == '*')) {
    Token comment;
    if (!readToken(comment))
      return;
    skipSpaces();
  }
}

void OurReader::skipBom(bool skipBom) {
  // The default behavior is to skip BOM.
  if (skipBom) {
    if ((end_ - begin_) >= 3 && strncmp(begin_, "\xEF\xBB\xBF", 3) == 0) {
      begin_ += 3;
      current_ = begin_;
    }
  }
}

bool OurReader::match(const Char* pattern, int patternLength) {
  if (end_ - current_ < patternLength)
    return false;
  int index = patternLength;
  while (index--)
    if (current_[index] != pattern[index])
      return false;
  current_ += patternLength;
  return true;
}

bool OurReader::readComment() {
  const Location commentBegin = current_ - 1;
  const Char c = getNextChar();
  bool successful = false;
  bool cStyleWithEmbeddedNewline = false;

  const bool isCStyleComment = (c == '*');
  const bool isCppStyleComment = (c == '/');
  if (isCStyleComment) {
    successful = readCStyleComment(&cStyleWithEmbeddedNewline);
  } else if (isCppStyleComment) {
    successful = readCppStyleComment();
  }

  if (!successful)
    return false;

  if (collectComments_) {
    CommentPlacement placement = commentBefore;

    if (!lastValueHasAComment_) {
      if (lastValueEnd_ && !containsNewLine(lastValueEnd_, commentBegin)) {
        if (isCppStyleComment || !cStyleWithEmbeddedNewline) {
          placement = commentAfterOnSameLine;
        }
      }
      // The gap between the last value and this comment only grows as more
      // comments are consumed, so a later comment can never be on the same
      // line as that value. Mark it handled so each following comment does
      // not re-scan the same growing prefix (quadratic parse time on input
      // with many trailing comments -- upstream #1689).
      lastValueHasAComment_ = true;
    }

    addComment(commentBegin, current_, placement);
  }
  return true;
}

String OurReader::normalizeEOL(OurReader::Location begin,
                               OurReader::Location end) {
  String normalized;
  normalized.reserve(static_cast<size_t>(end - begin));
  OurReader::Location current = begin;
  while (current != end) {
    char c = *current++;
    if (c == '\r') {
      if (current != end && *current == '\n')
        // convert dos EOL
        ++current;
      // convert Mac EOL
      normalized += '\n';
    } else {
      normalized += c;
    }
  }
  return normalized;
}

void OurReader::addComment(Location begin, Location end,
                           CommentPlacement placement) {
  assert(collectComments_);
  const String& normalized = normalizeEOL(begin, end);
  if (placement == commentAfterOnSameLine) {
    assert(lastValue_ != JSONCPP_NULL);
    lastValue_->setComment(normalized, placement);
  } else {
    commentsBefore_ += normalized;
  }
}

// A comment ends at the first "*/" whose '/' lies inside the document, so a
// trailing "/*/" is an unterminated comment rather than "/*" + "/".
bool OurReader::readCStyleComment(bool* containsNewLineResult) {
  *containsNewLineResult = false;

  while (current_ != end_) {
    Char c = getNextChar();
    if (c == '*' && current_ != end_ && *current_ == '/')
      break;
    if (c == '\n')
      *containsNewLineResult = true;
  }

  return current_ != end_ && getNextChar() == '/';
}

bool OurReader::readCppStyleComment() {
  while (current_ != end_) {
    Char c = getNextChar();
    if (c == '\n')
      break;
    if (c == '\r') {
      // Consume DOS EOL. It will be normalized in addComment.
      if (current_ != end_ && *current_ == '\n')
        getNextChar();
      // Break on Moc OS 9 EOL.
      break;
    }
  }
  return true;
}

bool OurReader::readNumber(bool checkInf) {
  Location p = current_;
  Location const end = end_;
  if (checkInf && p != end && *p == 'I') {
    current_ = ++p;
    return false;
  }
  Location cur = p;
  char c = '0'; // stopgap for already consumed character
  // integral part
  while (c >= '0' && c <= '9')
    c = (cur = p) < end ? *p++ : '\0';
  // fractional part
  if (c == '.') {
    c = (cur = p) < end ? *p++ : '\0';
    while (c >= '0' && c <= '9')
      c = (cur = p) < end ? *p++ : '\0';
  }
  // exponential part
  if (c == 'e' || c == 'E') {
    c = (cur = p) < end ? *p++ : '\0';
    if (c == '+' || c == '-')
      c = (cur = p) < end ? *p++ : '\0';
    while (c >= '0' && c <= '9')
      c = (cur = p) < end ? *p++ : '\0';
  }
  current_ = cur;
  return true;
}
bool OurReader::readString(Token& token) {
  Location p = current_;
  Location const end = end_;
  bool hasEscape = false;
  Char c = 0;
  while (p != end) {
    c = *p++;
    if (c == '"') {
      break;
    }
    if (c == '\\') {
      hasEscape = true;
      if (p != end)
        ++p;
    } else if (static_cast<unsigned char>(c) < 0x20) {
      hasEscape = true;
    }
  }
  current_ = p;
  token.hasEscape_ = hasEscape;
  return c == '"';
}

bool OurReader::readStringSingleQuote(Token& token) {
  Location p = current_;
  Location const end = end_;
  bool hasEscape = false;
  Char c = 0;
  while (p != end) {
    c = *p++;
    if (c == '\'') {
      break;
    }
    if (c == '\\') {
      hasEscape = true;
      if (p != end)
        ++p;
    } else if (static_cast<unsigned char>(c) < 0x20) {
      // Only an escape or a control character needs decoding; a '"' is an
      // ordinary character inside a single-quoted string.
      hasEscape = true;
    }
  }
  current_ = p;
  token.hasEscape_ = hasEscape;
  return c == '\'';
}

bool OurReader::readObject(Token& token) {
  Token tokenName;
  String name;
  bool firstMember = true;
  Value& obj = currentValue();
  obj.setPayloadObject();
  obj.setOffsetStart(token.start_ - begin_);
  while (readTokenSkippingComments(tokenName)) {
    if (tokenName.type_ == tokenObjectEnd &&
        (firstMember ||
         features_.allowTrailingCommas_)) // empty object or trailing comma
      return true;
    firstMember = false;
    Location keyBegin = JSONCPP_NULL;
    Location keyEnd = JSONCPP_NULL;
    if (tokenName.type_ == tokenString) {
      if (!tokenName.hasEscape_) {
        keyBegin = tokenName.start_ + 1;
        keyEnd = tokenName.end_ - 1;
      } else {
        name.clear();
        if (!decodeString(tokenName, name))
          return recoverFromError(tokenObjectEnd);
        keyBegin = name.data();
        keyEnd = keyBegin + name.size();
      }
    } else if (tokenName.type_ == tokenNumber && features_.allowNumericKeys_) {
      Value numberName;
      if (!decodeNumber(tokenName, numberName))
        return recoverFromError(tokenObjectEnd);
      name = numberName.asString();
      keyBegin = name.data();
      keyEnd = keyBegin + name.size();
    } else {
      break;
    }
    if (static_cast<size_t>(keyEnd - keyBegin) >= (1U << 30))
      throwRuntimeError("keylength >= 2^30");

    // Duplicate-key detection is done by demandObjectMember() below (a single
    // map lookup per member). The misplaced-colon error path used to report
    // "Missing ':'" where a duplicate key is the more accurate diagnosis, so it
    // re-checks for a duplicate there -- error paths only, no hot-path cost.
    Token colon;
    if (!readToken(colon) || colon.type_ != tokenMemberSeparator) {
      if (features_.rejectDupKeys_ && obj.find(keyBegin, keyEnd)) {
        String msg = "Duplicate key: '" + String(keyBegin, keyEnd) + "'";
        return addErrorAndRecover(msg, tokenName, tokenObjectEnd);
      }
      return addErrorAndRecover("Missing ':' after object member name", colon,
                                tokenObjectEnd);
    }
    Value* value =
        obj.demandObjectMember(keyBegin, keyEnd, features_.rejectDupKeys_);
    if (!value) {
      String msg = "Duplicate key: '" + String(keyBegin, keyEnd) + "'";
      return addErrorAndRecover(msg, tokenName, tokenObjectEnd);
    }
    nodes_.push_back(value);
    bool ok = readValue();
    nodes_.pop_back();
    if (!ok) // error already set
      return recoverFromError(tokenObjectEnd);

    Token comma;
    if (!readTokenSkippingComments(comma) ||
        (comma.type_ != tokenObjectEnd && comma.type_ != tokenArraySeparator)) {
      return addErrorAndRecover("Missing ',' or '}' in object declaration",
                                comma, tokenObjectEnd);
    }
    if (comma.type_ == tokenObjectEnd)
      return true;
  }
  return addErrorAndRecover("Missing '}' or object member name", tokenName,
                            tokenObjectEnd);
}

bool OurReader::readArray(Token& token) {
  Value& arr = currentValue();
  arr.setPayloadArray();
  arr.setOffsetStart(token.start_ - begin_);
  ArrayIndex index = 0;
  for (;;) {
    // Skip comments too, so a ']' that follows a trailing comma (or comments
    // in an otherwise empty array) is recognized rather than mistaken for the
    // start of another value. See upstream #1500.
    skipCommentTokens();
    if (current_ != end_ && *current_ == ']' &&
        (index == 0 ||
         (features_.allowTrailingCommas_ &&
          !features_.allowDroppedNullPlaceholders_))) // empty array or trailing
                                                      // comma
    {
      Token endArray;
      readToken(endArray);
      return true;
    }
    Value& value = arr.appendArrayElement(index++);
    nodes_.push_back(&value);
    bool ok = readValue();
    nodes_.pop_back();
    if (!ok) // error already set
      return recoverFromError(tokenArrayEnd);

    Token currentToken;
    // Accept Comment after last item in the array.
    ok = readTokenSkippingComments(currentToken);
    bool badTokenType = (currentToken.type_ != tokenArraySeparator &&
                         currentToken.type_ != tokenArrayEnd);
    if (!ok || badTokenType) {
      return addErrorAndRecover("Missing ',' or ']' in array declaration",
                                currentToken, tokenArrayEnd);
    }
    if (currentToken.type_ == tokenArrayEnd)
      break;
  }
  return true;
}

bool OurReader::decodeNumber(Token& token) {
  Value& cur = currentValue();
  if (!decodeNumber(token, cur))
    return false;
  cur.setOffsetStart(token.start_ - begin_);
  cur.setOffsetLimit(token.end_ - begin_);
  return true;
}

bool OurReader::decodeNumber(Token& token, Value& decoded) {
  // Attempts to parse the number as an integer in a single pass. If it
  // contains fractional/exponent parts or exceeds integer range, validate and
  // decode as double.
  Location current = token.start_;
  if (current == token.end_)
    return addError(
        "'" + String(token.start_, token.end_) + "' is not a number.", token);
  const bool isNegative = *current == '-';
  if (isNegative) {
    ++current;
  }
  if (current == token.end_ || *current < '0' || *current > '9')
    return addError(
        "'" + String(token.start_, token.end_) + "' is not a number.", token);

  // We assume we can represent the largest and smallest integer types as
  // unsigned integers with separate sign. This is only true if they can fit
  // into an unsigned integer.
  JSONCPP_STATIC_ASSERT(LargestUInt(Value::maxLargestInt) <=
                            Value::maxLargestUInt,
                        "Int must be smaller than Uint");
  // We need to convert minLargestInt into a positive number. The easiest way
  // to do this conversion is to assume our "threshold" value of minLargestInt
  // divided by 10 can fit in maxLargestInt when absolute valued. This should
  // be a safe assumption.
  JSONCPP_STATIC_ASSERT(
      Value::minLargestInt <= -Value::maxLargestInt,
      "The absolute value of minLargestInt must ve greater than or"
      "equal to maxLargestInt");

  JSONCPP_STATIC_ASSERT(
      Value::minLargestInt / 10 >= -Value::maxLargestInt,
      "The absolute value of minLargestInt must be only 1 magnitude"
      "larger than maxLargestInt");

  static JSONCPP_CONST Value::LargestUInt positive_threshold =
      Value::maxLargestUInt / 10;
  static JSONCPP_CONST Value::UInt positive_last_digit =
      Value::maxLargestUInt % 10;

  // For the negative values, we have to be more careful. Since typically
  // -Value::minLargestInt will cause an overflow, we first divide by 10 and
  // then take the inverse. This assumes that minLargestInt is only a single
  // power of 10 different in magnitude, which we check above. For the last
  // digit, we take the modulus before negating for the same reason.
  static JSONCPP_CONST Value::LargestUInt negative_threshold =
      Value::LargestUInt(-(Value::minLargestInt / 10));
  static JSONCPP_CONST Value::UInt negative_last_digit =
      Value::UInt(-(Value::minLargestInt % 10));

  const Value::LargestUInt threshold =
      isNegative ? negative_threshold : positive_threshold;
  const Value::UInt max_last_digit =
      isNegative ? negative_last_digit : positive_last_digit;

  Value::LargestUInt value = 0;
  while (current < token.end_) {
    Char c = *current++;
    if (c < '0' || c > '9') {
      if (!isValidJsonNumber(token.start_, token.end_))
        return addError("'" + String(token.start_, token.end_) +
                            "' is not a number.",
                        token);
      return decodeDouble(token, decoded);
    }

    const Value::UInt digit(static_cast<Value::UInt>(c - '0'));
    if (value >= threshold) {
      if (value > threshold || current != token.end_ ||
          digit > max_last_digit) {
        if (!isValidJsonNumber(token.start_, token.end_))
          return addError("'" + String(token.start_, token.end_) +
                              "' is not a number.",
                          token);
        return decodeDouble(token, decoded);
      }
    }
    value = value * 10 + digit;
  }

  if (isNegative) {
    // We use the same magnitude assumption here, just in case.
    const Value::UInt last_digit = static_cast<Value::UInt>(value % 10);
    decoded.setPayloadInt(-Value::LargestInt(value / 10) * 10 - last_digit);
  } else if (value <= Value::LargestUInt(Value::maxLargestInt)) {
    decoded.setPayloadInt(Value::LargestInt(value));
  } else {
    decoded.setPayloadUInt(value);
  }

  return true;
}

bool OurReader::decodeDouble(Token& token) {
  Value& cur = currentValue();
  if (!decodeDouble(token, cur))
    return false;
  cur.setOffsetStart(token.start_ - begin_);
  cur.setOffsetLimit(token.end_ - begin_);
  return true;
}

bool OurReader::decodeDouble(Token& token, Value& decoded) {
  double value = 0.0;
  if (!parseJsonDouble(token.start_, token.end_, value)) {
    return addError(
        "'" + String(token.start_, token.end_) + "' is not a number.", token);
  }
  decoded.setPayloadDouble(value);
  return true;
}

bool OurReader::decodeString(Token& token) {
  Value& cur = currentValue();
  if (!token.hasEscape_) {
    Location const rawBegin = token.start_ + 1;
    Location const rawEnd = token.end_ - 1;
    cur.setPayloadString(rawBegin, static_cast<unsigned>(rawEnd - rawBegin));
    cur.setOffsetStart(token.start_ - begin_);
    cur.setOffsetLimit(token.end_ - begin_);
    return true;
  }
  decodeScratch_.clear();
  if (!decodeString(token, decodeScratch_))
    return false;
  cur.setPayloadString(decodeScratch_.data(),
                       static_cast<unsigned>(decodeScratch_.size()));
  cur.setOffsetStart(token.start_ - begin_);
  cur.setOffsetLimit(token.end_ - begin_);
  return true;
}

// The opening quote of the token terminates the string; a single-quoted
// string may legally contain '"'.
bool OurReader::decodeString(Token& token, String& decoded) {
  Char const quote = *token.start_;
  decoded.reserve(static_cast<size_t>(token.end_ - token.start_ - 2));
  Location current = token.start_ + 1; // skip '"'
  Location end = token.end_ - 1;       // do not include '"'
  Location chunkStart = current;
  while (current != end) {
    Char c = *current++;
    if (c == quote) {
      if (current - 1 > chunkStart)
        decoded.append(chunkStart,
                       static_cast<size_t>((current - 1) - chunkStart));
      return true;
    }
    if (c == '\\') {
      if (current - 1 > chunkStart)
        decoded.append(chunkStart,
                       static_cast<size_t>((current - 1) - chunkStart));
      if (current == end)
        return addError("Empty escape sequence in string", token, current);
      Char escape = *current++;
      switch (escape) {
      case '"':
        decoded += '"';
        break;
      case '/':
        decoded += '/';
        break;
      case '\\':
        decoded += '\\';
        break;
      case 'b':
        decoded += '\b';
        break;
      case 'f':
        decoded += '\f';
        break;
      case 'n':
        decoded += '\n';
        break;
      case 'r':
        decoded += '\r';
        break;
      case 't':
        decoded += '\t';
        break;
      case 'u': {
        unsigned int unicode;
        if (!decodeUnicodeCodePoint(token, current, end, unicode))
          return false;
        appendCodePointToUTF8(decoded, unicode);
      } break;
      default:
        return addError("Bad escape sequence in string", token, current);
      }
      chunkStart = current;
    } else if (static_cast<unsigned char>(c) < 0x20) {
      return addError("Control character in string", token, current - 1);
    }
  }
  if (current > chunkStart)
    decoded.append(chunkStart, static_cast<size_t>(current - chunkStart));
  return true;
}

bool OurReader::decodeUnicodeCodePoint(Token& token, Location& current,
                                       Location end, unsigned int& unicode) {

  if (!decodeUnicodeEscapeSequence(token, current, end, unicode))
    return false;
  if (unicode >= 0xD800 && unicode <= 0xDBFF) {
    // surrogate pairs
    if (end - current < 6)
      return addError(
          "additional six characters expected to parse unicode surrogate pair.",
          token, current);
    if (*(current++) == '\\' && *(current++) == 'u') {
      unsigned int surrogatePair;
      if (decodeUnicodeEscapeSequence(token, current, end, surrogatePair)) {
        // The second half must be a low surrogate (U+DC00..U+DFFF). Without
        // this check "\uD800\u0041" silently produced a wrong code point and
        // a lone low surrogate was emitted as invalid UTF-8 (CESU-8).
        if (surrogatePair < 0xDC00 || surrogatePair > 0xDFFF)
          return addError("invalid low surrogate in unicode surrogate pair",
                          token, current);
        unicode = 0x10000 + ((unicode & 0x3FF) << 10) + (surrogatePair & 0x3FF);
      } else
        return false;
    } else
      return addError("expecting another \\u token to begin the second half of "
                      "a unicode surrogate pair",
                      token, current);
  } else if (unicode >= 0xDC00 && unicode <= 0xDFFF) {
    // A low surrogate may only follow a high one; on its own it has no code
    // point and would be emitted as a 3-byte CESU-8 sequence.
    return addError("unexpected lone low surrogate in unicode escape sequence",
                    token, current);
  }
  return true;
}

bool OurReader::decodeUnicodeEscapeSequence(Token& token, Location& current,
                                            Location end,
                                            unsigned int& ret_unicode) {
  if (end - current < 4)
    return addError(
        "Bad unicode escape sequence in string: four digits expected.", token,
        current);
  int unicode = 0;
  for (int index = 0; index < 4; ++index) {
    Char c = *current++;
    unicode *= 16;
    if (c >= '0' && c <= '9')
      unicode += c - '0';
    else if (c >= 'a' && c <= 'f')
      unicode += c - 'a' + 10;
    else if (c >= 'A' && c <= 'F')
      unicode += c - 'A' + 10;
    else
      return addError(
          "Bad unicode escape sequence in string: hexadecimal digit expected.",
          token, current);
  }
  ret_unicode = static_cast<unsigned int>(unicode);
  return true;
}

bool OurReader::addError(const String& message, Token& token, Location extra) {
  ErrorInfo info;
  info.token_ = token;
  info.message_ = message;
  info.extra_ = extra;
  errors_.push_back(info);
  return false;
}

bool OurReader::recoverFromError(TokenType skipUntilToken) {
  size_t errorCount = errors_.size();
  Token skip;
  for (;;) {
    if (!readToken(skip))
      errors_.resize(errorCount); // discard errors caused by recovery
    if (skip.type_ == skipUntilToken || skip.type_ == tokenEndOfStream)
      break;
  }
  errors_.resize(errorCount);
  return false;
}

bool OurReader::addErrorAndRecover(const String& message, Token& token,
                                   TokenType skipUntilToken) {
  addError(message, token);
  return recoverFromError(skipUntilToken);
}

Value& OurReader::currentValue() { return *(nodes_.back()); }

OurReader::Char OurReader::getNextChar() {
  if (current_ == end_)
    return 0;
  return *current_++;
}

void OurReader::getLocationLineAndColumn(Location location, int& line,
                                         int& column) const {
  Location current = begin_;
  Location lastLineStart = current;
  line = 0;
  while (current < location && current != end_) {
    Char c = *current++;
    if (c == '\r') {
      if (current != end_ && *current == '\n')
        ++current;
      lastLineStart = current;
      ++line;
    } else if (c == '\n') {
      lastLineStart = current;
      ++line;
    }
  }
  // column & line start at 1
  column = int(location - lastLineStart) + 1;
  ++line;
}

String OurReader::getLocationLineAndColumn(Location location) const {
  int line, column;
  getLocationLineAndColumn(location, line, column);
  char buffer[18 + 16 + 16 + 1] = {0};
  jsoncpp_snprintf(buffer, sizeof(buffer), "Line %d, Column %d", line, column);
  return buffer;
}

String OurReader::getFormattedErrorMessages() const {
  String formattedMessage;
  for (Errors::const_iterator itError = errors_.begin();
       itError != errors_.end(); ++itError) {
    const ErrorInfo& error = *itError;
    formattedMessage +=
        "* " + getLocationLineAndColumn(error.token_.start_) + "\n";
    formattedMessage += "  " + error.message_ + "\n";
    if (error.extra_)
      formattedMessage +=
          "See " + getLocationLineAndColumn(error.extra_) + " for detail.\n";
  }
  return formattedMessage;
}

std::vector<CharReader::StructuredError>
OurReader::getStructuredErrors() const {
  std::vector<CharReader::StructuredError> allErrors;
  for (Errors::const_iterator itError = errors_.begin();
       itError != errors_.end(); ++itError) {
    const ErrorInfo& error = *itError;
    CharReader::StructuredError structured;
    structured.offset_start = error.token_.start_ - begin_;
    structured.offset_limit = error.token_.end_ - begin_;
    structured.message = error.message_;
    allErrors.push_back(structured);
  }
  return allErrors;
}

std::vector<CharReader::StructuredError>
CharReader::getStructuredErrors() const {
  return std::vector<CharReader::StructuredError>();
}

class OurCharReader : public CharReader {
  bool const collectComments_;
  OurReader reader_;

public:
  OurCharReader(bool collectComments, OurFeatures const& features)
      : collectComments_(collectComments), reader_(features) {}
  bool parse(char const* beginDoc, char const* endDoc, Value* root,
             String* errs) JSONCPP_OVERRIDE {
    bool ok = reader_.parse(beginDoc, endDoc, *root, collectComments_);
    if (errs) {
      if (!ok || !reader_.good()) {
        *errs = reader_.getFormattedErrorMessages();
      } else {
        errs->clear();
      }
    }
    return ok;
  }
  std::vector<StructuredError> getStructuredErrors() const JSONCPP_OVERRIDE {
    return reader_.getStructuredErrors();
  }
};

namespace {

struct CharReaderGuard {
  CharReader* reader;
  explicit CharReaderGuard(CharReader* r) : reader(r) {}
  ~CharReaderGuard() { delete reader; }

private:
  CharReaderGuard(CharReaderGuard const&);
  void operator=(CharReaderGuard const&);
};

static void parseCharReaderSettings(Value const& settings,
                                    bool& collectComments,
                                    OurFeatures& features) {
  if (!settings.isNull() && !settings.isObject()) {
    // Trigger the same type-precondition failure as the previous
    // settings["collectComments"] lookup.
    (void)settings["collectComments"];
  }
  // Missing settings fall back to the null singleton, whose asBool()/asUInt()
  // return false/0 - exactly the old "read every key" defaults.
  Value const& nullV = Value::nullSingleton();
  Value const* vCollectComments = &nullV;
  Value const* vAllowComments = &nullV;
  Value const* vAllowTrailingCommas = &nullV;
  Value const* vStrictRoot = &nullV;
  Value const* vAllowDroppedNulls = &nullV;
  Value const* vAllowNumericKeys = &nullV;
  Value const* vAllowSingleQuotes = &nullV;
  Value const* vStackLimit = &nullV;
  Value const* vFailIfExtra = &nullV;
  Value const* vRejectDupKeys = &nullV;
  Value const* vAllowSpecialFloats = &nullV;
  Value const* vSkipBom = &nullV;
  if (settings.isObject()) {
    for (Value::const_iterator it = settings.begin(), itEnd = settings.end();
         it != itEnd; ++it) {
      char const* nameEnd = JSONCPP_NULL;
      char const* name = it.memberName(&nameEnd);
      if (!name)
        continue;
      size_t const len = static_cast<size_t>(nameEnd - name);
      switch (len) {
      case 7:
        if (std::memcmp(name, "skipBom", 7) == 0)
          vSkipBom = &(*it);
        break;
      case 10:
        if (name[2] == 'a') {
          if (std::memcmp(name, "stackLimit", 10) == 0)
            vStackLimit = &(*it);
        } else if (name[2] == 'r') {
          if (std::memcmp(name, "strictRoot", 10) == 0)
            vStrictRoot = &(*it);
        }
        break;
      case 11:
        if (std::memcmp(name, "failIfExtra", 11) == 0)
          vFailIfExtra = &(*it);
        break;
      case 13:
        if (name[0] == 'a' && std::memcmp(name, "allowComments", 13) == 0)
          vAllowComments = &(*it);
        else if (name[0] == 'r' && std::memcmp(name, "rejectDupKeys", 13) == 0)
          vRejectDupKeys = &(*it);
        break;
      case 15:
        if (std::memcmp(name, "collectComments", 15) == 0)
          vCollectComments = &(*it);
        break;
      case 16:
        if (std::memcmp(name, "allowNumericKeys", 16) == 0)
          vAllowNumericKeys = &(*it);
        break;
      case 17:
        if (std::memcmp(name, "allowSingleQuotes", 17) == 0)
          vAllowSingleQuotes = &(*it);
        break;
      case 18:
        if (std::memcmp(name, "allowSpecialFloats", 18) == 0)
          vAllowSpecialFloats = &(*it);
        break;
      case 19:
        if (std::memcmp(name, "allowTrailingCommas", 19) == 0)
          vAllowTrailingCommas = &(*it);
        break;
      case 28:
        if (std::memcmp(name, "allowDroppedNullPlaceholders", 28) == 0)
          vAllowDroppedNulls = &(*it);
        break;
      default:
        break;
      }
    }
  }

  collectComments = vCollectComments->asBool();
  features = OurFeatures::all();
  features.allowComments_ = vAllowComments->asBool();
  features.allowTrailingCommas_ = vAllowTrailingCommas->asBool();
  features.strictRoot_ = vStrictRoot->asBool();
  features.allowDroppedNullPlaceholders_ = vAllowDroppedNulls->asBool();
  features.allowNumericKeys_ = vAllowNumericKeys->asBool();
  features.allowSingleQuotes_ = vAllowSingleQuotes->asBool();
  // Stack limit is always a size_t, so we get this as an unsigned int
  // regardless of it we have 64-bit integer support enabled.
  features.stackLimit_ = static_cast<size_t>(vStackLimit->asUInt());
  features.failIfExtra_ = vFailIfExtra->asBool();
  features.rejectDupKeys_ = vRejectDupKeys->asBool();
  features.allowSpecialFloats_ = vAllowSpecialFloats->asBool();
  features.skipBom_ = vSkipBom->asBool();
}

} // namespace

CharReaderBuilder::CharReaderBuilder() { setDefaults(&settings_); }
CharReaderBuilder::~CharReaderBuilder() {}
CharReader* CharReaderBuilder::newCharReader() const {
  bool collectComments = false;
  OurFeatures features;
  parseCharReaderSettings(settings_, collectComments, features);
  return new OurCharReader(collectComments, features);
}
static void getValidReaderKeys(std::set<String>* valid_keys) {
  valid_keys->clear();
  valid_keys->insert("collectComments");
  valid_keys->insert("allowComments");
  valid_keys->insert("allowTrailingCommas");
  valid_keys->insert("strictRoot");
  valid_keys->insert("allowDroppedNullPlaceholders");
  valid_keys->insert("allowNumericKeys");
  valid_keys->insert("allowSingleQuotes");
  valid_keys->insert("stackLimit");
  valid_keys->insert("failIfExtra");
  valid_keys->insert("rejectDupKeys");
  valid_keys->insert("allowSpecialFloats");
  valid_keys->insert("skipBom");
}
bool CharReaderBuilder::validate(Json::Value* invalid) const {
  Json::Value my_invalid;
  if (!invalid)
    invalid = &my_invalid; // so we do not need to test for NULL
  Json::Value& inv = *invalid;
  std::set<String> valid_keys;
  getValidReaderKeys(&valid_keys);
  Value::Members keys = settings_.getMemberNames();
  size_t n = keys.size();
  for (size_t i = 0; i < n; ++i) {
    String const& key = keys[i];
    if (valid_keys.find(key) == valid_keys.end()) {
      inv[key] = settings_[key];
    }
  }
  return inv.empty();
}
Value& CharReaderBuilder::operator[](const String& key) {
  return settings_[key];
}
// static
void CharReaderBuilder::strictMode(Json::Value* settings) {
  //! [CharReaderBuilderStrictMode]
  (*settings)[StaticString("allowComments")] = false;
  (*settings)[StaticString("allowTrailingCommas")] = false;
  (*settings)[StaticString("strictRoot")] = true;
  (*settings)[StaticString("allowDroppedNullPlaceholders")] = false;
  (*settings)[StaticString("allowNumericKeys")] = false;
  (*settings)[StaticString("allowSingleQuotes")] = false;
  (*settings)[StaticString("stackLimit")] = 256;
  (*settings)[StaticString("failIfExtra")] = true;
  (*settings)[StaticString("rejectDupKeys")] = true;
  (*settings)[StaticString("allowSpecialFloats")] = false;
  (*settings)[StaticString("skipBom")] = true;
  //! [CharReaderBuilderStrictMode]
}
// static
void CharReaderBuilder::setDefaults(Json::Value* settings) {
  //! [CharReaderBuilderDefaults]
  (*settings)[StaticString("collectComments")] = true;
  (*settings)[StaticString("allowComments")] = true;
  (*settings)[StaticString("allowTrailingCommas")] = true;
  (*settings)[StaticString("strictRoot")] = false;
  (*settings)[StaticString("allowDroppedNullPlaceholders")] = false;
  (*settings)[StaticString("allowNumericKeys")] = false;
  (*settings)[StaticString("allowSingleQuotes")] = false;
  (*settings)[StaticString("stackLimit")] = 256;
  (*settings)[StaticString("failIfExtra")] = false;
  (*settings)[StaticString("rejectDupKeys")] = false;
  (*settings)[StaticString("allowSpecialFloats")] = false;
  (*settings)[StaticString("skipBom")] = true;
  //! [CharReaderBuilderDefaults]
}
// static
void CharReaderBuilder::ecma404Mode(Json::Value* settings) {
  //! [CharReaderBuilderECMA404Mode]
  (*settings)[StaticString("allowComments")] = false;
  (*settings)[StaticString("allowTrailingCommas")] = false;
  (*settings)[StaticString("strictRoot")] = false;
  (*settings)[StaticString("allowDroppedNullPlaceholders")] = false;
  (*settings)[StaticString("allowNumericKeys")] = false;
  (*settings)[StaticString("allowSingleQuotes")] = false;
  (*settings)[StaticString("stackLimit")] = 256;
  (*settings)[StaticString("failIfExtra")] = true;
  (*settings)[StaticString("rejectDupKeys")] = false;
  (*settings)[StaticString("allowSpecialFloats")] = false;
  (*settings)[StaticString("skipBom")] = false;
  //! [CharReaderBuilderECMA404Mode]
}

//////////////////////////////////
// global functions

bool parseFromStream(CharReader::Factory const& fact, IStream& sin, Value* root,
                     String* errs) {
  String doc;
  std::streambuf* sb = sin.rdbuf();
  if (sb) {
    char buf[4096];
    for (;;) {
      std::streamsize n = sb->sgetn(buf, sizeof(buf));
      if (n <= 0)
        break;
      doc.append(buf, static_cast<size_t>(n));
    }
  }
  char const* begin = doc.data();
  char const* end = begin + doc.size();
  // Note that we do not actually need a null-terminator.
#if defined(_CPPRTTI) || defined(__GXX_RTTI)
  if (typeid(fact) == typeid(CharReaderBuilder)) {
    CharReaderBuilder const& rb = static_cast<CharReaderBuilder const&>(fact);
    bool collectComments = false;
    OurFeatures features;
    parseCharReaderSettings(rb.settings_, collectComments, features);
    OurCharReader reader(collectComments, features);
    return reader.parse(begin, end, root, errs);
  }
#endif
  CharReaderGuard guard(fact.newCharReader());
  return guard.reader->parse(begin, end, root, errs);
}

IStream& operator>>(IStream& sin, Value& root) {
  CharReaderBuilder b;
  String errs;
  bool ok = parseFromStream(b, sin, &root, &errs);
  if (!ok) {
    throwRuntimeError(errs);
  }
  return sin;
}

} // namespace Json
