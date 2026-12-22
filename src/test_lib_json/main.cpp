// Copyright 2007-2010 Baptiste Lepilleur and The JsonCpp Authors
// Distributed under MIT license, or public domain if desired and
// recognized in your jurisdiction.
// See file LICENSE for detail or copy at http://jsoncpp.sourceforge.net/LICENSE

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#elif defined(_MSC_VER)
#pragma warning(disable : 4996)
#endif

// ValueTest/CZStringCoverage exercises the private Value::CZString; Value
// grants friendship to ::ValueTest in this translation unit only (see
// value.h). The declaration must precede the json headers.
struct ValueTest;
#define JSONCPP_UNIT_TEST_FRIEND_VALUE_TEST 1

#include "fuzz.h"
#include "jsontest.h"
#undef JSONCPP_UNIT_TEST_FRIEND_VALUE_TEST
#include <clocale>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <json/config.h>
#include <json/json.h>
#include <limits>
#include <memory>
#include <sstream>
#include <string>
#if defined(_MSC_VER)
#include <crtdbg.h>
#endif

typedef Json::CharReader* CharReaderPtr;

// Make numeric limits more convenient to talk about.
// Assumes int type in 32 bits.
#define kint32max Json::Value::maxInt
#define kint32min Json::Value::minInt
#define kuint32max Json::Value::maxUInt
#define kint64max Json::Value::maxInt64
#define kint64min Json::Value::minInt64
#define kuint64max Json::Value::maxUInt64

// static const double kdint64max = double(kint64max);
// static const float kfint64max = float(kint64max);
static const float kfint32max = float(kint32max);
static const float kfuint32max = float(kuint32max);

// //////////////////////////////////////////////////////////////////
// //////////////////////////////////////////////////////////////////
// Json Library test cases
// //////////////////////////////////////////////////////////////////
// //////////////////////////////////////////////////////////////////

#if !defined(JSON_USE_INT64_DOUBLE_CONVERSION)
static inline double uint64ToDouble(Json::UInt64 value) {
  return static_cast<double>(value);
}
#else  // if !defined(JSON_USE_INT64_DOUBLE_CONVERSION)
static inline double uint64ToDouble(Json::UInt64 value) {
  return static_cast<double>(Json::Int64(value / 2)) * 2.0 +
         static_cast<double>(Json::Int64(value & 1));
}
#endif // if !defined(JSON_USE_INT64_DOUBLE_CONVERSION)

// local_ is the collection for the testcases in this code file.
static std::deque<JsonTest::TestCaseFactory> local_;
#define JSONTEST_FIXTURE_LOCAL(FixtureType, name)                              \
  JSONTEST_FIXTURE_V2(FixtureType, name, local_)

struct ValueTest : JsonTest::TestCase {
  void runCZStringTests(); // used by CZStringCoverage
  Json::Value null_;
  Json::Value emptyArray_;
  Json::Value emptyObject_;
  Json::Value integer_;
  Json::Value unsignedInteger_;
  Json::Value smallUnsignedInteger_;
  Json::Value real_;
  Json::Value float_;
  Json::Value array1_;
  Json::Value object1_;
  Json::Value emptyString_;
  Json::Value string1_;
  Json::Value string_;
  Json::Value true_;
  Json::Value false_;

  ValueTest()
      : emptyArray_(Json::arrayValue), emptyObject_(Json::objectValue),
        integer_(123456789), unsignedInteger_(34567890u),
        smallUnsignedInteger_(Json::Value::UInt(Json::Value::maxInt)),
        real_(1234.56789), float_(0.00390625f), emptyString_(""), string1_("a"),
        string_("sometext with space"), true_(true), false_(false) {
    array1_.append(1234);
    object1_["id"] = 1234;
  }

  struct IsCheck {
    /// Initialize all checks to \c false by default.
    IsCheck();

    bool isObject_;
    bool isArray_;
    bool isBool_;
    bool isString_;
    bool isNull_;

    bool isInt_;
    bool isInt64_;
    bool isUInt_;
    bool isUInt64_;
    bool isIntegral_;
    bool isDouble_;
    bool isNumeric_;
  };

  void checkConstMemberCount(const Json::Value& value,
                             unsigned int expectedCount);

  void checkMemberCount(Json::Value& value, unsigned int expectedCount);

  void checkIs(const Json::Value& value, const IsCheck& check);

  void checkIsLess(const Json::Value& x, const Json::Value& y);

  void checkIsEqual(const Json::Value& x, const Json::Value& y);

  /// Normalize the representation of floating-point number by stripped leading
  /// 0 in exponent.
  static Json::String normalizeFloatingPointStr(const Json::String& s);
};

Json::String ValueTest::normalizeFloatingPointStr(const Json::String& s) {
  Json::String::size_type index = s.find_last_of("eE");
  if (index == s.npos)
    return s;
  std::size_t signWidth = (s[index + 1] == '+' || s[index + 1] == '-') ? 1 : 0;
  Json::String::size_type exponentStartIndex = index + 1 + signWidth;
  Json::String normalized = s.substr(0, exponentStartIndex);
  Json::String::size_type indexDigit =
      s.find_first_not_of('0', exponentStartIndex);
  Json::String exponent = "0";
  if (indexDigit != s.npos) { // nonzero exponent
    exponent = s.substr(indexDigit);
  }
  return normalized + exponent;
}

JSONTEST_FIXTURE_LOCAL(ValueTest, checkNormalizeFloatingPointStr) {
  struct TestData {
    Json::String in;
    Json::String out;
  } const testData[] = {
      {"0.0", "0.0"},
      {"0e0", "0e0"},
      {"1234.0", "1234.0"},
      {"1234.0e0", "1234.0e0"},
      {"1234.0e-1", "1234.0e-1"},
      {"1234.0e+0", "1234.0e+0"},
      {"1234.0e+001", "1234.0e+1"},
      {"1234e-1", "1234e-1"},
      {"1234e+000", "1234e+0"},
      {"1234e+001", "1234e+1"},
      {"1234e10", "1234e10"},
      {"1234e010", "1234e10"},
      {"1234e+010", "1234e+10"},
      {"1234e-010", "1234e-10"},
      {"1234e+100", "1234e+100"},
      {"1234e-100", "1234e-100"},
  };
  for (unsigned int index = 0; index < sizeof(testData) / sizeof(testData[0]);
       ++index) {
    const struct TestData td = testData[index];
    JSONTEST_ASSERT_STRING_EQUAL(normalizeFloatingPointStr(td.in), td.out);
  }
}

JSONTEST_FIXTURE_LOCAL(ValueTest, memberCount) {
  JSONTEST_ASSERT_PRED(checkMemberCount(emptyArray_, 0));
  JSONTEST_ASSERT_PRED(checkMemberCount(emptyObject_, 0));
  JSONTEST_ASSERT_PRED(checkMemberCount(array1_, 1));
  JSONTEST_ASSERT_PRED(checkMemberCount(object1_, 1));
  JSONTEST_ASSERT_PRED(checkMemberCount(null_, 0));
  JSONTEST_ASSERT_PRED(checkMemberCount(integer_, 0));
  JSONTEST_ASSERT_PRED(checkMemberCount(unsignedInteger_, 0));
  JSONTEST_ASSERT_PRED(checkMemberCount(smallUnsignedInteger_, 0));
  JSONTEST_ASSERT_PRED(checkMemberCount(real_, 0));
  JSONTEST_ASSERT_PRED(checkMemberCount(emptyString_, 0));
  JSONTEST_ASSERT_PRED(checkMemberCount(string_, 0));
  JSONTEST_ASSERT_PRED(checkMemberCount(true_, 0));
  JSONTEST_ASSERT_PRED(checkMemberCount(false_, 0));
  JSONTEST_ASSERT_PRED(checkMemberCount(string1_, 0));
  JSONTEST_ASSERT_PRED(checkMemberCount(float_, 0));
}

JSONTEST_FIXTURE_LOCAL(ValueTest, objects) {
  // Types
  IsCheck checks;
  checks.isObject_ = true;
  JSONTEST_ASSERT_PRED(checkIs(emptyObject_, checks));
  JSONTEST_ASSERT_PRED(checkIs(object1_, checks));

  JSONTEST_ASSERT_EQUAL(Json::objectValue, emptyObject_.type());

  // Empty object okay
  JSONTEST_ASSERT(emptyObject_.isConvertibleTo(Json::nullValue));

  // Non-empty object not okay
  JSONTEST_ASSERT(!object1_.isConvertibleTo(Json::nullValue));

  // Always okay
  JSONTEST_ASSERT(emptyObject_.isConvertibleTo(Json::objectValue));

  // Never okay
  JSONTEST_ASSERT(!emptyObject_.isConvertibleTo(Json::arrayValue));
  JSONTEST_ASSERT(!emptyObject_.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!emptyObject_.isConvertibleTo(Json::uintValue));
  JSONTEST_ASSERT(!emptyObject_.isConvertibleTo(Json::realValue));
  JSONTEST_ASSERT(!emptyObject_.isConvertibleTo(Json::booleanValue));
  JSONTEST_ASSERT(!emptyObject_.isConvertibleTo(Json::stringValue));

  // Access through const reference
  const Json::Value& constObject = object1_;

  JSONTEST_ASSERT_EQUAL(Json::Value(1234), constObject["id"]);
  JSONTEST_ASSERT_EQUAL(Json::Value(), constObject["unknown id"]);

  // Access through find()
  const char idKey[] = "id";
  const Json::Value* foundId = object1_.find(idKey, idKey + strlen(idKey));
  JSONTEST_ASSERT(foundId != JSONCPP_NULL);
  JSONTEST_ASSERT_EQUAL(Json::Value(1234), *foundId);

  const char unknownIdKey[] = "unknown id";
  const Json::Value* foundUnknownId =
      object1_.find(unknownIdKey, unknownIdKey + strlen(unknownIdKey));
  JSONTEST_ASSERT(JSONCPP_NULL == foundUnknownId);

  // Access through demand()
  const char yetAnotherIdKey[] = "yet another id";
  const Json::Value* foundYetAnotherId =
      object1_.find(yetAnotherIdKey, yetAnotherIdKey + strlen(yetAnotherIdKey));
  JSONTEST_ASSERT(JSONCPP_NULL == foundYetAnotherId);
  Json::Value* demandedYetAnotherId = object1_.demand(
      yetAnotherIdKey, yetAnotherIdKey + strlen(yetAnotherIdKey));
  JSONTEST_ASSERT(demandedYetAnotherId != JSONCPP_NULL);
  *demandedYetAnotherId = "baz";

  JSONTEST_ASSERT_EQUAL(Json::Value("baz"), object1_["yet another id"]);

  // Access through non-const reference
  JSONTEST_ASSERT_EQUAL(Json::Value(1234), object1_["id"]);
  JSONTEST_ASSERT_EQUAL(Json::Value(), object1_["unknown id"]);

  object1_["some other id"] = "foo";
  JSONTEST_ASSERT_EQUAL(Json::Value("foo"), object1_["some other id"]);
  JSONTEST_ASSERT_EQUAL(Json::Value("foo"), object1_["some other id"]);

  // Remove.
  Json::Value got;
  bool did;
  did = object1_.removeMember("some other id", &got);
  JSONTEST_ASSERT_EQUAL(Json::Value("foo"), got);
  JSONTEST_ASSERT_EQUAL(true, did);
  got = Json::Value("bar");
  did = object1_.removeMember("some other id", &got);
  JSONTEST_ASSERT_EQUAL(Json::Value("bar"), got);
  JSONTEST_ASSERT_EQUAL(false, did);

  object1_["some other id"] = "foo";
  Json::Value* gotPtr = JSONCPP_NULL;
  did = object1_.removeMember("some other id", gotPtr);
  JSONTEST_ASSERT(JSONCPP_NULL == gotPtr);
  JSONTEST_ASSERT_EQUAL(true, did);

  // Using other removeMember interfaces, the test idea is the same as above.
  object1_["some other id"] = "foo";
  const Json::String key("some other id");
  did = object1_.removeMember(key, &got);
  JSONTEST_ASSERT_EQUAL(Json::Value("foo"), got);
  JSONTEST_ASSERT_EQUAL(true, did);
  got = Json::Value("bar");
  did = object1_.removeMember(key, &got);
  JSONTEST_ASSERT_EQUAL(Json::Value("bar"), got);
  JSONTEST_ASSERT_EQUAL(false, did);

  object1_["some other id"] = "foo";
  object1_.removeMember(key);
  JSONTEST_ASSERT_EQUAL(Json::nullValue, object1_[key]);
}

JSONTEST_FIXTURE_LOCAL(ValueTest, arrays) {
  const unsigned int index0 = 0;

  // Types
  IsCheck checks;
  checks.isArray_ = true;
  JSONTEST_ASSERT_PRED(checkIs(emptyArray_, checks));
  JSONTEST_ASSERT_PRED(checkIs(array1_, checks));

  JSONTEST_ASSERT_EQUAL(Json::arrayValue, array1_.type());

  // Empty array okay
  JSONTEST_ASSERT(emptyArray_.isConvertibleTo(Json::nullValue));

  // Non-empty array not okay
  JSONTEST_ASSERT(!array1_.isConvertibleTo(Json::nullValue));

  // Always okay
  JSONTEST_ASSERT(emptyArray_.isConvertibleTo(Json::arrayValue));

  // Never okay
  JSONTEST_ASSERT(!emptyArray_.isConvertibleTo(Json::objectValue));
  JSONTEST_ASSERT(!emptyArray_.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!emptyArray_.isConvertibleTo(Json::uintValue));
  JSONTEST_ASSERT(!emptyArray_.isConvertibleTo(Json::realValue));
  JSONTEST_ASSERT(!emptyArray_.isConvertibleTo(Json::booleanValue));
  JSONTEST_ASSERT(!emptyArray_.isConvertibleTo(Json::stringValue));

  // Access through const reference
  const Json::Value& constArray = array1_;
  JSONTEST_ASSERT_EQUAL(Json::Value(1234), constArray[index0]);
  JSONTEST_ASSERT_EQUAL(Json::Value(1234), constArray[0]);

  // Access through non-const reference
  JSONTEST_ASSERT_EQUAL(Json::Value(1234), array1_[index0]);
  JSONTEST_ASSERT_EQUAL(Json::Value(1234), array1_[0]);

  array1_[2] = Json::Value(17);
  JSONTEST_ASSERT_EQUAL(Json::Value(), array1_[1]);
  JSONTEST_ASSERT_EQUAL(Json::Value(17), array1_[2]);
  Json::Value got;
  JSONTEST_ASSERT_EQUAL(true, array1_.removeIndex(2, &got));
  JSONTEST_ASSERT_EQUAL(Json::Value(17), got);
  JSONTEST_ASSERT_EQUAL(false, array1_.removeIndex(2, &got)); // gone now
}
JSONTEST_FIXTURE_LOCAL(ValueTest, resizeArray) {
  Json::Value array;
  {
    for (Json::ArrayIndex i = 0; i < 10; i++)
      array[i] = i;
    JSONTEST_ASSERT_EQUAL(array.size(), 10);
    // The length set is greater than the length of the array.
    array.resize(15);
    JSONTEST_ASSERT_EQUAL(array.size(), 15);

    // The length set is less than the length of the array.
    array.resize(5);
    JSONTEST_ASSERT_EQUAL(array.size(), 5);

    // The length of the array is set to 0.
    array.resize(0);
    JSONTEST_ASSERT_EQUAL(array.size(), 0);
  }
  {
    for (Json::ArrayIndex i = 0; i < 10; i++)
      array[i] = i;
    JSONTEST_ASSERT_EQUAL(array.size(), 10);
    array.clear();
    JSONTEST_ASSERT_EQUAL(array.size(), 0);
  }
}
JSONTEST_FIXTURE_LOCAL(ValueTest, getArrayValue) {
  Json::Value array;
  for (Json::ArrayIndex i = 0; i < 5; i++)
    array[i] = i;

  JSONTEST_ASSERT_EQUAL(array.size(), 5);
  const Json::Value defaultValue(10);
  Json::ArrayIndex index = 0;
  for (; index <= 4; index++)
    JSONTEST_ASSERT_EQUAL(index, array.get(index, defaultValue).asInt());

  index = 4;
  JSONTEST_ASSERT_EQUAL(array.isValidIndex(index), true);
  index = 5;
  JSONTEST_ASSERT_EQUAL(array.isValidIndex(index), false);
  JSONTEST_ASSERT_EQUAL(defaultValue, array.get(index, defaultValue));
  JSONTEST_ASSERT_EQUAL(array.isValidIndex(index), false);
}
JSONTEST_FIXTURE_LOCAL(ValueTest, arrayIssue252) {
  int count = 5;
  Json::Value root;
  Json::Value item;
  root["array"] = Json::Value::nullSingleton();
  for (int i = 0; i < count; i++) {
    item["a"] = i;
    item["b"] = i;
    root["array"][i] = item;
  }
  // JSONTEST_ASSERT_EQUAL(5, root["array"].size());
}

JSONTEST_FIXTURE_LOCAL(ValueTest, arrayInsertAtRandomIndex) {
  Json::Value array;
  const Json::Value str0("index2");
  const Json::Value str1("index3");
  array.append("index0"); // append rvalue
  array.append("index1");
  array.append(str0); // append lvalue

  std::vector<Json::Value*> vec; // storage value address for checking
  for (Json::ArrayIndex i = 0; i < 3; i++) {
    vec.push_back(&array[i]);
  }
  JSONTEST_ASSERT_EQUAL(Json::Value("index0"), array[0]); // check append
  JSONTEST_ASSERT_EQUAL(Json::Value("index1"), array[1]);
  JSONTEST_ASSERT_EQUAL(Json::Value("index2"), array[2]);

  // insert lvalue at the head
  JSONTEST_ASSERT(array.insert(0, str1));
  JSONTEST_ASSERT_EQUAL(Json::Value("index3"), array[0]);
  JSONTEST_ASSERT_EQUAL(Json::Value("index0"), array[1]);
  JSONTEST_ASSERT_EQUAL(Json::Value("index1"), array[2]);
  JSONTEST_ASSERT_EQUAL(Json::Value("index2"), array[3]);
  // checking address
  for (Json::ArrayIndex i = 0; i < 3; i++) {
    JSONTEST_ASSERT_EQUAL(vec[i], &array[i]);
  }
  vec.push_back(&array[3]);
  // insert rvalue at middle
  JSONTEST_ASSERT(array.insert(2, "index4"));
  JSONTEST_ASSERT_EQUAL(Json::Value("index3"), array[0]);
  JSONTEST_ASSERT_EQUAL(Json::Value("index0"), array[1]);
  JSONTEST_ASSERT_EQUAL(Json::Value("index4"), array[2]);
  JSONTEST_ASSERT_EQUAL(Json::Value("index1"), array[3]);
  JSONTEST_ASSERT_EQUAL(Json::Value("index2"), array[4]);
  // checking address
  for (Json::ArrayIndex i = 0; i < 4; i++) {
    JSONTEST_ASSERT_EQUAL(vec[i], &array[i]);
  }
  vec.push_back(&array[4]);
  // insert rvalue at the tail
  JSONTEST_ASSERT(array.insert(5, "index5"));
  JSONTEST_ASSERT_EQUAL(Json::Value("index3"), array[0]);
  JSONTEST_ASSERT_EQUAL(Json::Value("index0"), array[1]);
  JSONTEST_ASSERT_EQUAL(Json::Value("index4"), array[2]);
  JSONTEST_ASSERT_EQUAL(Json::Value("index1"), array[3]);
  JSONTEST_ASSERT_EQUAL(Json::Value("index2"), array[4]);
  JSONTEST_ASSERT_EQUAL(Json::Value("index5"), array[5]);
  // checking address
  for (Json::ArrayIndex i = 0; i < 5; i++) {
    JSONTEST_ASSERT_EQUAL(vec[i], &array[i]);
  }
  vec.push_back(&array[5]);
  // beyond max array size, it should not be allowed to insert into its tail
  JSONTEST_ASSERT(!array.insert(10, "index10"));
}

// Regression test for upstream #1265: resize() used to touch only the last
// index, so a sparse map was left behind and iteration visited fewer
// elements than size() reported.
JSONTEST_FIXTURE_LOCAL(ValueTest, resizePopulatesAllMissingElements) {
  const int n = 10;
  Json::Value v;
  v.resize(n);
  JSONTEST_ASSERT_PRED(checkMemberCount(v, n));
  for (Json::Value::iterator it = v.begin(); it != v.end(); ++it)
    JSONTEST_ASSERT_EQUAL(Json::nullValue, it->type());

  // Shrink and grow again: the re-opened slots must be filled, too.
  v.resize(3);
  JSONTEST_ASSERT_PRED(checkMemberCount(v, 3));
  v.resize(n);
  JSONTEST_ASSERT_PRED(checkMemberCount(v, n));
}

// Regression test for upstream #1611: assigning past the end via operator[]
// must fill the intervening indices with null so that size(), iteration and
// serialization agree (JSON arrays are dense). size() is "highest index + 1"
// and agrees either way, so the density is pinned through a const view before
// any non-const operator[] access could materialize the gaps: const
// iteration counts the stored map entries and const operator[] never
// inserts.
JSONTEST_FIXTURE_LOCAL(ValueTest, assignBeyondEndPopulatesGapsWithNull) {
  Json::Value arr(Json::arrayValue);
  arr[5] = "Hello, World!";

  const Json::Value& carr = arr;
  JSONTEST_ASSERT_EQUAL(6u, carr.size());
  JSONTEST_ASSERT_PRED(checkConstMemberCount(carr, 6u));

  JSONTEST_ASSERT_EQUAL("Hello, World!", arr[5].asString());
  for (Json::ArrayIndex i = 0; i < 5; ++i)
    JSONTEST_ASSERT_EQUAL(Json::nullValue, carr[i].type());

  Json::StreamWriterBuilder b;
  b.settings_["indentation"] = "";
  JSONTEST_ASSERT_EQUAL("[null,null,null,null,null,\"Hello, World!\"]",
                        Json::writeString(b, arr));
}

JSONTEST_FIXTURE_LOCAL(ValueTest, null) {
  JSONTEST_ASSERT_EQUAL(Json::nullValue, null_.type());

  IsCheck checks;
  checks.isNull_ = true;
  JSONTEST_ASSERT_PRED(checkIs(null_, checks));

  JSONTEST_ASSERT(null_.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(null_.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(null_.isConvertibleTo(Json::uintValue));
  JSONTEST_ASSERT(null_.isConvertibleTo(Json::realValue));
  JSONTEST_ASSERT(null_.isConvertibleTo(Json::booleanValue));
  JSONTEST_ASSERT(null_.isConvertibleTo(Json::stringValue));
  JSONTEST_ASSERT(null_.isConvertibleTo(Json::arrayValue));
  JSONTEST_ASSERT(null_.isConvertibleTo(Json::objectValue));

  JSONTEST_ASSERT_EQUAL(Json::Int(0), null_.asInt());
  JSONTEST_ASSERT_EQUAL(Json::LargestInt(0), null_.asLargestInt());
  JSONTEST_ASSERT_EQUAL(Json::UInt(0), null_.asUInt());
  JSONTEST_ASSERT_EQUAL(Json::LargestUInt(0), null_.asLargestUInt());
  JSONTEST_ASSERT_EQUAL(0.0, null_.asDouble());
  JSONTEST_ASSERT_EQUAL(0.0, null_.asFloat());
  JSONTEST_ASSERT_STRING_EQUAL("", null_.asString());

  JSONTEST_ASSERT_EQUAL(Json::Value::nullSingleton(), null_);

  // Test using a Value in a boolean context (false iff null)
  JSONTEST_ASSERT_EQUAL(null_, false);
  JSONTEST_ASSERT_EQUAL(object1_, true);
  JSONTEST_ASSERT_EQUAL(!null_, true);
  JSONTEST_ASSERT_EQUAL(!object1_, false);
}

JSONTEST_FIXTURE_LOCAL(ValueTest, strings) {
  JSONTEST_ASSERT_EQUAL(Json::stringValue, string1_.type());

  IsCheck checks;
  checks.isString_ = true;
  JSONTEST_ASSERT_PRED(checkIs(emptyString_, checks));
  JSONTEST_ASSERT_PRED(checkIs(string_, checks));
  JSONTEST_ASSERT_PRED(checkIs(string1_, checks));

  // Empty string okay
  JSONTEST_ASSERT(emptyString_.isConvertibleTo(Json::nullValue));

  // Non-empty string not okay
  JSONTEST_ASSERT(!string1_.isConvertibleTo(Json::nullValue));

  // Always okay
  JSONTEST_ASSERT(string1_.isConvertibleTo(Json::stringValue));

  // Never okay
  JSONTEST_ASSERT(!string1_.isConvertibleTo(Json::objectValue));
  JSONTEST_ASSERT(!string1_.isConvertibleTo(Json::arrayValue));
  JSONTEST_ASSERT(!string1_.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!string1_.isConvertibleTo(Json::uintValue));
  JSONTEST_ASSERT(!string1_.isConvertibleTo(Json::realValue));

  JSONTEST_ASSERT_STRING_EQUAL("a", string1_.asString());
  JSONTEST_ASSERT_STRING_EQUAL("a", string1_.asCString());
}

JSONTEST_FIXTURE_LOCAL(ValueTest, bools) {
  JSONTEST_ASSERT_EQUAL(Json::booleanValue, false_.type());

  IsCheck checks;
  checks.isBool_ = true;
  JSONTEST_ASSERT_PRED(checkIs(false_, checks));
  JSONTEST_ASSERT_PRED(checkIs(true_, checks));

  // False okay
  JSONTEST_ASSERT(false_.isConvertibleTo(Json::nullValue));

  // True not okay
  JSONTEST_ASSERT(!true_.isConvertibleTo(Json::nullValue));

  // Always okay
  JSONTEST_ASSERT(true_.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(true_.isConvertibleTo(Json::uintValue));
  JSONTEST_ASSERT(true_.isConvertibleTo(Json::realValue));
  JSONTEST_ASSERT(true_.isConvertibleTo(Json::booleanValue));
  JSONTEST_ASSERT(true_.isConvertibleTo(Json::stringValue));

  // Never okay
  JSONTEST_ASSERT(!true_.isConvertibleTo(Json::arrayValue));
  JSONTEST_ASSERT(!true_.isConvertibleTo(Json::objectValue));

  JSONTEST_ASSERT_EQUAL(true, true_.asBool());
  JSONTEST_ASSERT_EQUAL(1, true_.asInt());
  JSONTEST_ASSERT_EQUAL(1, true_.asLargestInt());
  JSONTEST_ASSERT_EQUAL(1, true_.asUInt());
  JSONTEST_ASSERT_EQUAL(1, true_.asLargestUInt());
  JSONTEST_ASSERT_EQUAL(1.0, true_.asDouble());
  JSONTEST_ASSERT_EQUAL(1.0, true_.asFloat());

  JSONTEST_ASSERT_EQUAL(false, false_.asBool());
  JSONTEST_ASSERT_EQUAL(0, false_.asInt());
  JSONTEST_ASSERT_EQUAL(0, false_.asLargestInt());
  JSONTEST_ASSERT_EQUAL(0, false_.asUInt());
  JSONTEST_ASSERT_EQUAL(0, false_.asLargestUInt());
  JSONTEST_ASSERT_EQUAL(0.0, false_.asDouble());
  JSONTEST_ASSERT_EQUAL(0.0, false_.asFloat());
}

JSONTEST_FIXTURE_LOCAL(ValueTest, integers) {
  IsCheck checks;
  Json::Value val;

  // Conversions that don't depend on the value.
  JSONTEST_ASSERT(Json::Value(17).isConvertibleTo(Json::realValue));
  JSONTEST_ASSERT(Json::Value(17).isConvertibleTo(Json::stringValue));
  JSONTEST_ASSERT(Json::Value(17).isConvertibleTo(Json::booleanValue));
  JSONTEST_ASSERT(!Json::Value(17).isConvertibleTo(Json::arrayValue));
  JSONTEST_ASSERT(!Json::Value(17).isConvertibleTo(Json::objectValue));

  JSONTEST_ASSERT(Json::Value(17U).isConvertibleTo(Json::realValue));
  JSONTEST_ASSERT(Json::Value(17U).isConvertibleTo(Json::stringValue));
  JSONTEST_ASSERT(Json::Value(17U).isConvertibleTo(Json::booleanValue));
  JSONTEST_ASSERT(!Json::Value(17U).isConvertibleTo(Json::arrayValue));
  JSONTEST_ASSERT(!Json::Value(17U).isConvertibleTo(Json::objectValue));

  JSONTEST_ASSERT(Json::Value(17.0).isConvertibleTo(Json::realValue));
  JSONTEST_ASSERT(Json::Value(17.0).isConvertibleTo(Json::stringValue));
  JSONTEST_ASSERT(Json::Value(17.0).isConvertibleTo(Json::booleanValue));
  JSONTEST_ASSERT(!Json::Value(17.0).isConvertibleTo(Json::arrayValue));
  JSONTEST_ASSERT(!Json::Value(17.0).isConvertibleTo(Json::objectValue));

  // Default int
  val = Json::Value(Json::intValue);

  JSONTEST_ASSERT_EQUAL(Json::intValue, val.type());

  checks = IsCheck();
  checks.isInt_ = true;
  checks.isInt64_ = true;
  checks.isUInt_ = true;
  checks.isUInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(0, val.asInt());
  JSONTEST_ASSERT_EQUAL(0, val.asLargestInt());
  JSONTEST_ASSERT_EQUAL(0, val.asUInt());
  JSONTEST_ASSERT_EQUAL(0, val.asLargestUInt());
  JSONTEST_ASSERT_EQUAL(0.0, val.asDouble());
  JSONTEST_ASSERT_EQUAL(0.0, val.asFloat());
  JSONTEST_ASSERT_EQUAL(false, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("0", val.asString());

  // Default uint
  val = Json::Value(Json::uintValue);

  JSONTEST_ASSERT_EQUAL(Json::uintValue, val.type());

  checks = IsCheck();
  checks.isInt_ = true;
  checks.isInt64_ = true;
  checks.isUInt_ = true;
  checks.isUInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(0, val.asInt());
  JSONTEST_ASSERT_EQUAL(0, val.asLargestInt());
  JSONTEST_ASSERT_EQUAL(0, val.asUInt());
  JSONTEST_ASSERT_EQUAL(0, val.asLargestUInt());
  JSONTEST_ASSERT_EQUAL(0.0, val.asDouble());
  JSONTEST_ASSERT_EQUAL(0.0, val.asFloat());
  JSONTEST_ASSERT_EQUAL(false, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("0", val.asString());

  // Default real
  val = Json::Value(Json::realValue);

  JSONTEST_ASSERT_EQUAL(Json::realValue, val.type());

  JSONTEST_ASSERT(val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::uintValue));

  checks = IsCheck();
  checks.isInt_ = true;
  checks.isInt64_ = true;
  checks.isUInt_ = true;
  checks.isUInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT_EQUAL(0, val.asInt());
  JSONTEST_ASSERT_EQUAL(0, val.asLargestInt());
  JSONTEST_ASSERT_EQUAL(0, val.asUInt());
  JSONTEST_ASSERT_EQUAL(0, val.asLargestUInt());
  JSONTEST_ASSERT_EQUAL(0.0, val.asDouble());
  JSONTEST_ASSERT_EQUAL(0.0, val.asFloat());
  JSONTEST_ASSERT_EQUAL(false, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("0.0", val.asString());

  // Zero (signed constructor arg)
  val = Json::Value(0);

  JSONTEST_ASSERT_EQUAL(Json::intValue, val.type());

  checks = IsCheck();
  checks.isInt_ = true;
  checks.isInt64_ = true;
  checks.isUInt_ = true;
  checks.isUInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(0, val.asInt());
  JSONTEST_ASSERT_EQUAL(0, val.asLargestInt());
  JSONTEST_ASSERT_EQUAL(0, val.asUInt());
  JSONTEST_ASSERT_EQUAL(0, val.asLargestUInt());
  JSONTEST_ASSERT_EQUAL(0.0, val.asDouble());
  JSONTEST_ASSERT_EQUAL(0.0, val.asFloat());
  JSONTEST_ASSERT_EQUAL(false, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("0", val.asString());

  // Zero (unsigned constructor arg)
  val = Json::Value(0u);

  JSONTEST_ASSERT_EQUAL(Json::uintValue, val.type());

  checks = IsCheck();
  checks.isInt_ = true;
  checks.isInt64_ = true;
  checks.isUInt_ = true;
  checks.isUInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(0, val.asInt());
  JSONTEST_ASSERT_EQUAL(0, val.asLargestInt());
  JSONTEST_ASSERT_EQUAL(0, val.asUInt());
  JSONTEST_ASSERT_EQUAL(0, val.asLargestUInt());
  JSONTEST_ASSERT_EQUAL(0.0, val.asDouble());
  JSONTEST_ASSERT_EQUAL(0.0, val.asFloat());
  JSONTEST_ASSERT_EQUAL(false, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("0", val.asString());

  // Zero (floating-point constructor arg)
  val = Json::Value(0.0);

  JSONTEST_ASSERT_EQUAL(Json::realValue, val.type());

  checks = IsCheck();
  checks.isInt_ = true;
  checks.isInt64_ = true;
  checks.isUInt_ = true;
  checks.isUInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(0, val.asInt());
  JSONTEST_ASSERT_EQUAL(0, val.asLargestInt());
  JSONTEST_ASSERT_EQUAL(0, val.asUInt());
  JSONTEST_ASSERT_EQUAL(0, val.asLargestUInt());
  JSONTEST_ASSERT_EQUAL(0.0, val.asDouble());
  JSONTEST_ASSERT_EQUAL(0.0, val.asFloat());
  JSONTEST_ASSERT_EQUAL(false, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("0.0", val.asString());

  // 2^20 (signed constructor arg)
  val = Json::Value(1 << 20);

  JSONTEST_ASSERT_EQUAL(Json::intValue, val.type());
  checks = IsCheck();
  checks.isInt_ = true;
  checks.isInt64_ = true;
  checks.isUInt_ = true;
  checks.isUInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL((1 << 20), val.asInt());
  JSONTEST_ASSERT_EQUAL((1 << 20), val.asLargestInt());
  JSONTEST_ASSERT_EQUAL((1 << 20), val.asUInt());
  JSONTEST_ASSERT_EQUAL((1 << 20), val.asLargestUInt());
  JSONTEST_ASSERT_EQUAL((1 << 20), val.asDouble());
  JSONTEST_ASSERT_EQUAL((1 << 20), val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("1048576", val.asString());

  // 2^20 (unsigned constructor arg)
  val = Json::Value(Json::UInt(1 << 20));

  JSONTEST_ASSERT_EQUAL(Json::uintValue, val.type());

  checks = IsCheck();
  checks.isInt_ = true;
  checks.isInt64_ = true;
  checks.isUInt_ = true;
  checks.isUInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL((1 << 20), val.asInt());
  JSONTEST_ASSERT_EQUAL((1 << 20), val.asLargestInt());
  JSONTEST_ASSERT_EQUAL((1 << 20), val.asUInt());
  JSONTEST_ASSERT_EQUAL((1 << 20), val.asLargestUInt());
  JSONTEST_ASSERT_EQUAL((1 << 20), val.asDouble());
  JSONTEST_ASSERT_EQUAL((1 << 20), val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("1048576", val.asString());

  // 2^20 (floating-point constructor arg)
  val = Json::Value((1 << 20) / 1.0);

  JSONTEST_ASSERT_EQUAL(Json::realValue, val.type());

  checks = IsCheck();
  checks.isInt_ = true;
  checks.isInt64_ = true;
  checks.isUInt_ = true;
  checks.isUInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL((1 << 20), val.asInt());
  JSONTEST_ASSERT_EQUAL((1 << 20), val.asLargestInt());
  JSONTEST_ASSERT_EQUAL((1 << 20), val.asUInt());
  JSONTEST_ASSERT_EQUAL((1 << 20), val.asLargestUInt());
  JSONTEST_ASSERT_EQUAL((1 << 20), val.asDouble());
  JSONTEST_ASSERT_EQUAL((1 << 20), val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL(
      "1048576.0",
      normalizeFloatingPointStr(JsonTest::ToJsonString(val.asString())));

  // -2^20
  val = Json::Value(-(1 << 20));

  JSONTEST_ASSERT_EQUAL(Json::intValue, val.type());

  checks = IsCheck();
  checks.isInt_ = true;
  checks.isInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(-(1 << 20), val.asInt());
  JSONTEST_ASSERT_EQUAL(-(1 << 20), val.asLargestInt());
  JSONTEST_ASSERT_EQUAL(-(1 << 20), val.asDouble());
  JSONTEST_ASSERT_EQUAL(-(1 << 20), val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("-1048576", val.asString());

  // int32 max
  val = Json::Value(kint32max);

  JSONTEST_ASSERT_EQUAL(Json::intValue, val.type());

  checks = IsCheck();
  checks.isInt_ = true;
  checks.isInt64_ = true;
  checks.isUInt_ = true;
  checks.isUInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(kint32max, val.asInt());
  JSONTEST_ASSERT_EQUAL(kint32max, val.asLargestInt());
  JSONTEST_ASSERT_EQUAL(kint32max, val.asUInt());
  JSONTEST_ASSERT_EQUAL(kint32max, val.asLargestUInt());
  JSONTEST_ASSERT_EQUAL(kint32max, val.asDouble());
  JSONTEST_ASSERT_EQUAL(kfint32max, val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("2147483647", val.asString());

  // int32 min
  val = Json::Value(kint32min);

  JSONTEST_ASSERT_EQUAL(Json::intValue, val.type());

  checks = IsCheck();
  checks.isInt_ = true;
  checks.isInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(kint32min, val.asInt());
  JSONTEST_ASSERT_EQUAL(kint32min, val.asLargestInt());
  JSONTEST_ASSERT_EQUAL(kint32min, val.asDouble());
  JSONTEST_ASSERT_EQUAL(kint32min, val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("-2147483648", val.asString());

  // uint32 max
  val = Json::Value(kuint32max);

  JSONTEST_ASSERT_EQUAL(Json::uintValue, val.type());

  checks = IsCheck();
  checks.isInt64_ = true;
  checks.isUInt_ = true;
  checks.isUInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::uintValue));

#ifndef JSON_NO_INT64
  JSONTEST_ASSERT_EQUAL(kuint32max, val.asLargestInt());
#endif
  JSONTEST_ASSERT_EQUAL(kuint32max, val.asUInt());
  JSONTEST_ASSERT_EQUAL(kuint32max, val.asLargestUInt());
  JSONTEST_ASSERT_EQUAL(kuint32max, val.asDouble());
  JSONTEST_ASSERT_EQUAL(kfuint32max, val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("4294967295", val.asString());

#ifdef JSON_NO_INT64
  // int64 max
  val = Json::Value(double(kint64max));

  JSONTEST_ASSERT_EQUAL(Json::realValue, val.type());

  checks = IsCheck();
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(double(kint64max), val.asDouble());
  JSONTEST_ASSERT_EQUAL(float(kint64max), val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("9.22337e+18", val.asString());

  // int64 min
  val = Json::Value(double(kint64min));

  JSONTEST_ASSERT_EQUAL(Json::realValue, val.type());

  checks = IsCheck();
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(double(kint64min), val.asDouble());
  JSONTEST_ASSERT_EQUAL(float(kint64min), val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("-9.22337e+18", val.asString());

  // uint64 max
  val = Json::Value(double(kuint64max));

  JSONTEST_ASSERT_EQUAL(Json::realValue, val.type());

  checks = IsCheck();
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(double(kuint64max), val.asDouble());
  JSONTEST_ASSERT_EQUAL(float(kuint64max), val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("1.84467e+19", val.asString());
#else // ifdef JSON_NO_INT64
  // 2^40 (signed constructor arg)
  val = Json::Value(Json::Int64(1) << 40);

  JSONTEST_ASSERT_EQUAL(Json::intValue, val.type());

  checks = IsCheck();
  checks.isInt64_ = true;
  checks.isUInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL((Json::Int64(1) << 40), val.asInt64());
  JSONTEST_ASSERT_EQUAL((Json::Int64(1) << 40), val.asLargestInt());
  JSONTEST_ASSERT_EQUAL((Json::Int64(1) << 40), val.asUInt64());
  JSONTEST_ASSERT_EQUAL((Json::Int64(1) << 40), val.asLargestUInt());
  JSONTEST_ASSERT_EQUAL((Json::Int64(1) << 40), val.asDouble());
  JSONTEST_ASSERT_EQUAL((Json::Int64(1) << 40), val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("1099511627776", val.asString());

  // 2^40 (unsigned constructor arg)
  val = Json::Value(Json::UInt64(1) << 40);

  JSONTEST_ASSERT_EQUAL(Json::uintValue, val.type());

  checks = IsCheck();
  checks.isInt64_ = true;
  checks.isUInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL((Json::Int64(1) << 40), val.asInt64());
  JSONTEST_ASSERT_EQUAL((Json::Int64(1) << 40), val.asLargestInt());
  JSONTEST_ASSERT_EQUAL((Json::Int64(1) << 40), val.asUInt64());
  JSONTEST_ASSERT_EQUAL((Json::Int64(1) << 40), val.asLargestUInt());
  JSONTEST_ASSERT_EQUAL((Json::Int64(1) << 40), val.asDouble());
  JSONTEST_ASSERT_EQUAL((Json::Int64(1) << 40), val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("1099511627776", val.asString());

  // 2^40 (floating-point constructor arg)
  val = Json::Value((Json::Int64(1) << 40) / 1.0);

  JSONTEST_ASSERT_EQUAL(Json::realValue, val.type());

  checks = IsCheck();
  checks.isInt64_ = true;
  checks.isUInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL((Json::Int64(1) << 40), val.asInt64());
  JSONTEST_ASSERT_EQUAL((Json::Int64(1) << 40), val.asLargestInt());
  JSONTEST_ASSERT_EQUAL((Json::Int64(1) << 40), val.asUInt64());
  JSONTEST_ASSERT_EQUAL((Json::Int64(1) << 40), val.asLargestUInt());
  JSONTEST_ASSERT_EQUAL((Json::Int64(1) << 40), val.asDouble());
  JSONTEST_ASSERT_EQUAL((Json::Int64(1) << 40), val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL(
      "1099511627776.0",
      normalizeFloatingPointStr(JsonTest::ToJsonString(val.asString())));

  // -2^40
  val = Json::Value(-(Json::Int64(1) << 40));

  JSONTEST_ASSERT_EQUAL(Json::intValue, val.type());

  checks = IsCheck();
  checks.isInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(-(Json::Int64(1) << 40), val.asInt64());
  JSONTEST_ASSERT_EQUAL(-(Json::Int64(1) << 40), val.asLargestInt());
  JSONTEST_ASSERT_EQUAL(-(Json::Int64(1) << 40), val.asDouble());
  JSONTEST_ASSERT_EQUAL(-(Json::Int64(1) << 40), val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("-1099511627776", val.asString());

  // int64 max
  val = Json::Value(Json::Int64(kint64max));

  JSONTEST_ASSERT_EQUAL(Json::intValue, val.type());

  checks = IsCheck();
  checks.isInt64_ = true;
  checks.isUInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(kint64max, val.asInt64());
  JSONTEST_ASSERT_EQUAL(kint64max, val.asLargestInt());
  JSONTEST_ASSERT_EQUAL(kint64max, val.asUInt64());
  JSONTEST_ASSERT_EQUAL(kint64max, val.asLargestUInt());
  JSONTEST_ASSERT_EQUAL(double(kint64max), val.asDouble());
  JSONTEST_ASSERT_EQUAL(float(kint64max), val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("9223372036854775807", val.asString());

  // int64 max (floating point constructor). Note that kint64max is not exactly
  // representable as a double, and will be rounded up to be higher.
  val = Json::Value(double(kint64max));

  JSONTEST_ASSERT_EQUAL(Json::realValue, val.type());

  checks = IsCheck();
  checks.isUInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(Json::UInt64(1) << 63, val.asUInt64());
  JSONTEST_ASSERT_EQUAL(Json::UInt64(1) << 63, val.asLargestUInt());
  JSONTEST_ASSERT_EQUAL(uint64ToDouble(Json::UInt64(1) << 63), val.asDouble());
  JSONTEST_ASSERT_EQUAL(float(Json::UInt64(1) << 63), val.asFloat());

  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL(
      "9.2233720368547758e+18",
      normalizeFloatingPointStr(JsonTest::ToJsonString(val.asString())));

  // int64 min
  val = Json::Value(Json::Int64(kint64min));

  JSONTEST_ASSERT_EQUAL(Json::intValue, val.type());

  checks = IsCheck();
  checks.isInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(kint64min, val.asInt64());
  JSONTEST_ASSERT_EQUAL(kint64min, val.asLargestInt());
  JSONTEST_ASSERT_EQUAL(double(kint64min), val.asDouble());
  JSONTEST_ASSERT_EQUAL(float(kint64min), val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("-9223372036854775808", val.asString());

  // int64 min (floating point constructor). Note that kint64min *is* exactly
  // representable as a double.
  val = Json::Value(double(kint64min));

  JSONTEST_ASSERT_EQUAL(Json::realValue, val.type());

  checks = IsCheck();
  checks.isInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(kint64min, val.asInt64());
  JSONTEST_ASSERT_EQUAL(kint64min, val.asLargestInt());
  JSONTEST_ASSERT_EQUAL(-9223372036854775808.0, val.asDouble());
  JSONTEST_ASSERT_EQUAL(-9223372036854775808.0, val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL(
      "-9.2233720368547758e+18",
      normalizeFloatingPointStr(JsonTest::ToJsonString(val.asString())));

  // 10^19
  const Json::UInt64 ten_to_19 = static_cast<Json::UInt64>(1e19);
  val = Json::Value(Json::UInt64(ten_to_19));

  JSONTEST_ASSERT_EQUAL(Json::uintValue, val.type());

  checks = IsCheck();
  checks.isUInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(ten_to_19, val.asUInt64());
  JSONTEST_ASSERT_EQUAL(ten_to_19, val.asLargestUInt());
  JSONTEST_ASSERT_EQUAL(uint64ToDouble(ten_to_19), val.asDouble());
  JSONTEST_ASSERT_EQUAL(float(uint64ToDouble(ten_to_19)), val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("10000000000000000000", val.asString());

  // 10^19 (double constructor). Note that 10^19 is not exactly representable
  // as a double.
  val = Json::Value(uint64ToDouble(ten_to_19));

  JSONTEST_ASSERT_EQUAL(Json::realValue, val.type());

  checks = IsCheck();
  checks.isUInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(1e19, val.asDouble());
  JSONTEST_ASSERT_EQUAL(1e19, val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL(
      "1e+19",
      normalizeFloatingPointStr(JsonTest::ToJsonString(val.asString())));

  // uint64 max
  val = Json::Value(Json::UInt64(kuint64max));

  JSONTEST_ASSERT_EQUAL(Json::uintValue, val.type());

  checks = IsCheck();
  checks.isUInt64_ = true;
  checks.isIntegral_ = true;
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(kuint64max, val.asUInt64());
  JSONTEST_ASSERT_EQUAL(kuint64max, val.asLargestUInt());
  JSONTEST_ASSERT_EQUAL(uint64ToDouble(kuint64max), val.asDouble());
  JSONTEST_ASSERT_EQUAL(float(uint64ToDouble(kuint64max)), val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL("18446744073709551615", val.asString());

  // uint64 max (floating point constructor). Note that kuint64max is not
  // exactly representable as a double, and will be rounded up to be higher.
  val = Json::Value(uint64ToDouble(kuint64max));

  JSONTEST_ASSERT_EQUAL(Json::realValue, val.type());

  checks = IsCheck();
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));

  JSONTEST_ASSERT_EQUAL(18446744073709551616.0, val.asDouble());
  JSONTEST_ASSERT_EQUAL(18446744073709551616.0, val.asFloat());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_STRING_EQUAL(
      "1.8446744073709552e+19",
      normalizeFloatingPointStr(JsonTest::ToJsonString(val.asString())));
#endif
}

JSONTEST_FIXTURE_LOCAL(ValueTest, nonIntegers) {
  IsCheck checks;
  Json::Value val;

  // Small positive number
  val = Json::Value(1.5);

  JSONTEST_ASSERT_EQUAL(Json::realValue, val.type());

  checks = IsCheck();
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::uintValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::realValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::booleanValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::stringValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::arrayValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::objectValue));

  JSONTEST_ASSERT_EQUAL(1.5, val.asDouble());
  JSONTEST_ASSERT_EQUAL(1.5, val.asFloat());
  JSONTEST_ASSERT_EQUAL(1, val.asInt());
  JSONTEST_ASSERT_EQUAL(1, val.asLargestInt());
  JSONTEST_ASSERT_EQUAL(1, val.asUInt());
  JSONTEST_ASSERT_EQUAL(1, val.asLargestUInt());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_EQUAL("1.5", val.asString());

  // Small negative number
  val = Json::Value(-1.5);

  JSONTEST_ASSERT_EQUAL(Json::realValue, val.type());

  checks = IsCheck();
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::realValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::booleanValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::stringValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::arrayValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::objectValue));

  JSONTEST_ASSERT_EQUAL(-1.5, val.asDouble());
  JSONTEST_ASSERT_EQUAL(-1.5, val.asFloat());
  JSONTEST_ASSERT_EQUAL(-1, val.asInt());
  JSONTEST_ASSERT_EQUAL(-1, val.asLargestInt());
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_EQUAL("-1.5", val.asString());

  // A bit over int32 max
  val = Json::Value(kint32max + 0.5);

  JSONTEST_ASSERT_EQUAL(Json::realValue, val.type());

  checks = IsCheck();
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(val.isConvertibleTo(Json::uintValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::realValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::booleanValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::stringValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::arrayValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::objectValue));

  JSONTEST_ASSERT_EQUAL(2147483647.5, val.asDouble());
  JSONTEST_ASSERT_EQUAL(float(2147483647.5), val.asFloat());
  JSONTEST_ASSERT_EQUAL(2147483647U, val.asUInt());
#ifdef JSON_HAS_INT64
  JSONTEST_ASSERT_EQUAL(2147483647L, val.asLargestInt());
  JSONTEST_ASSERT_EQUAL(2147483647U, val.asLargestUInt());
#endif
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_EQUAL(
      "2147483647.5",
      normalizeFloatingPointStr(JsonTest::ToJsonString(val.asString())));

  // A bit under int32 min
  val = Json::Value(kint32min - 0.5);

  JSONTEST_ASSERT_EQUAL(Json::realValue, val.type());

  checks = IsCheck();
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(val.isConvertibleTo(Json::realValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::booleanValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::stringValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::arrayValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::objectValue));

  JSONTEST_ASSERT_EQUAL(-2147483648.5, val.asDouble());
  JSONTEST_ASSERT_EQUAL(float(-2147483648.5), val.asFloat());
#ifdef JSON_HAS_INT64
  JSONTEST_ASSERT_EQUAL(-(Json::Int64(1) << 31), val.asLargestInt());
#endif
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_EQUAL(
      "-2147483648.5",
      normalizeFloatingPointStr(JsonTest::ToJsonString(val.asString())));

  // A bit over uint32 max
  val = Json::Value(kuint32max + 0.5);

  JSONTEST_ASSERT_EQUAL(Json::realValue, val.type());

  checks = IsCheck();
  checks.isDouble_ = true;
  checks.isNumeric_ = true;
  JSONTEST_ASSERT_PRED(checkIs(val, checks));

  JSONTEST_ASSERT(val.isConvertibleTo(Json::realValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::booleanValue));
  JSONTEST_ASSERT(val.isConvertibleTo(Json::stringValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::nullValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::intValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::uintValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::arrayValue));
  JSONTEST_ASSERT(!val.isConvertibleTo(Json::objectValue));

  JSONTEST_ASSERT_EQUAL(4294967295.5, val.asDouble());
  JSONTEST_ASSERT_EQUAL(float(4294967295.5), val.asFloat());
#ifdef JSON_HAS_INT64
  JSONTEST_ASSERT_EQUAL((Json::Int64(1) << 32) - 1, val.asLargestInt());
  JSONTEST_ASSERT_EQUAL((Json::UInt64(1) << 32) - Json::UInt64(1),
                        val.asLargestUInt());
#endif
  JSONTEST_ASSERT_EQUAL(true, val.asBool());
  JSONTEST_ASSERT_EQUAL(
      "4294967295.5",
      normalizeFloatingPointStr(JsonTest::ToJsonString(val.asString())));

  val = Json::Value(1.2345678901234);
  JSONTEST_ASSERT_STRING_EQUAL(
      "1.2345678901234001",
      normalizeFloatingPointStr(JsonTest::ToJsonString(val.asString())));

  // A 16-digit floating point number.
  val = Json::Value(2199023255552000.0f);
  JSONTEST_ASSERT_EQUAL(float(2199023255552000.0f), val.asFloat());
  JSONTEST_ASSERT_STRING_EQUAL(
      "2199023255552000.0",
      normalizeFloatingPointStr(JsonTest::ToJsonString(val.asString())));

  // A very large floating point number.
  val = Json::Value(3.402823466385289e38);
  JSONTEST_ASSERT_EQUAL(float(3.402823466385289e38), val.asFloat());
  JSONTEST_ASSERT_STRING_EQUAL(
      "3.402823466385289e+38",
      normalizeFloatingPointStr(JsonTest::ToJsonString(val.asString())));

  // An even larger floating point number.
  val = Json::Value(1.2345678e300);
  JSONTEST_ASSERT_EQUAL(double(1.2345678e300), val.asDouble());
  JSONTEST_ASSERT_STRING_EQUAL(
      "1.2345678e+300",
      normalizeFloatingPointStr(JsonTest::ToJsonString(val.asString())));
}

void ValueTest::checkConstMemberCount(const Json::Value& value,
                                      unsigned int expectedCount) {
  unsigned int count = 0;
  Json::Value::const_iterator itEnd = value.end();
  for (Json::Value::const_iterator it = value.begin(); it != itEnd; ++it) {
    ++count;
  }
  JSONTEST_ASSERT_EQUAL(expectedCount, count) << "Json::Value::const_iterator";
}

void ValueTest::checkMemberCount(Json::Value& value,
                                 unsigned int expectedCount) {
  JSONTEST_ASSERT_EQUAL(expectedCount, value.size());

  unsigned int count = 0;
  Json::Value::iterator itEnd = value.end();
  for (Json::Value::iterator it = value.begin(); it != itEnd; ++it) {
    ++count;
  }
  JSONTEST_ASSERT_EQUAL(expectedCount, count) << "Json::Value::iterator";

  JSONTEST_ASSERT_PRED(checkConstMemberCount(value, expectedCount));
}

ValueTest::IsCheck::IsCheck()
    : isObject_(false), isArray_(false), isBool_(false), isString_(false),
      isNull_(false), isInt_(false), isInt64_(false), isUInt_(false),
      isUInt64_(false), isIntegral_(false), isDouble_(false),
      isNumeric_(false) {}

void ValueTest::checkIs(const Json::Value& value, const IsCheck& check) {
  JSONTEST_ASSERT_EQUAL(check.isObject_, value.isObject());
  JSONTEST_ASSERT_EQUAL(check.isArray_, value.isArray());
  JSONTEST_ASSERT_EQUAL(check.isBool_, value.isBool());
  JSONTEST_ASSERT_EQUAL(check.isDouble_, value.isDouble());
  JSONTEST_ASSERT_EQUAL(check.isInt_, value.isInt());
  JSONTEST_ASSERT_EQUAL(check.isUInt_, value.isUInt());
  JSONTEST_ASSERT_EQUAL(check.isIntegral_, value.isIntegral());
  JSONTEST_ASSERT_EQUAL(check.isNumeric_, value.isNumeric());
  JSONTEST_ASSERT_EQUAL(check.isString_, value.isString());
  JSONTEST_ASSERT_EQUAL(check.isNull_, value.isNull());

#ifdef JSON_HAS_INT64
  JSONTEST_ASSERT_EQUAL(check.isInt64_, value.isInt64());
  JSONTEST_ASSERT_EQUAL(check.isUInt64_, value.isUInt64());
#else
  JSONTEST_ASSERT_EQUAL(false, value.isInt64());
  JSONTEST_ASSERT_EQUAL(false, value.isUInt64());
#endif
}

JSONTEST_FIXTURE_LOCAL(ValueTest, compareNull) {
  JSONTEST_ASSERT_PRED(checkIsEqual(Json::Value(), Json::Value()));
  JSONTEST_ASSERT_PRED(
      checkIsEqual(Json::Value::nullSingleton(), Json::Value()));
  JSONTEST_ASSERT_PRED(
      checkIsEqual(Json::Value::nullSingleton(), Json::Value::nullSingleton()));
}

JSONTEST_FIXTURE_LOCAL(ValueTest, compareInt) {
  JSONTEST_ASSERT_PRED(checkIsLess(0, 10));
  JSONTEST_ASSERT_PRED(checkIsEqual(10, 10));
  JSONTEST_ASSERT_PRED(checkIsEqual(-10, -10));
  JSONTEST_ASSERT_PRED(checkIsLess(-10, 0));
}

JSONTEST_FIXTURE_LOCAL(ValueTest, compareUInt) {
  JSONTEST_ASSERT_PRED(checkIsLess(0u, 10u));
  JSONTEST_ASSERT_PRED(checkIsLess(0u, Json::Value::maxUInt));
  JSONTEST_ASSERT_PRED(checkIsEqual(10u, 10u));
}

JSONTEST_FIXTURE_LOCAL(ValueTest, compareDouble) {
  JSONTEST_ASSERT_PRED(checkIsLess(0.0, 10.0));
  JSONTEST_ASSERT_PRED(checkIsEqual(10.0, 10.0));
  JSONTEST_ASSERT_PRED(checkIsEqual(-10.0, -10.0));
  JSONTEST_ASSERT_PRED(checkIsLess(-10.0, 0.0));
}

JSONTEST_FIXTURE_LOCAL(ValueTest, compareString) {
  JSONTEST_ASSERT_PRED(checkIsLess("", " "));
  JSONTEST_ASSERT_PRED(checkIsLess("", "a"));
  JSONTEST_ASSERT_PRED(checkIsLess("abcd", "zyui"));
  JSONTEST_ASSERT_PRED(checkIsLess("abc", "abcd"));
  JSONTEST_ASSERT_PRED(checkIsEqual("abcd", "abcd"));
  JSONTEST_ASSERT_PRED(checkIsEqual(" ", " "));
  JSONTEST_ASSERT_PRED(checkIsLess("ABCD", "abcd"));
  JSONTEST_ASSERT_PRED(checkIsEqual("ABCD", "ABCD"));
}

JSONTEST_FIXTURE_LOCAL(ValueTest, compareBoolean) {
  JSONTEST_ASSERT_PRED(checkIsLess(false, true));
  JSONTEST_ASSERT_PRED(checkIsEqual(false, false));
  JSONTEST_ASSERT_PRED(checkIsEqual(true, true));
}

JSONTEST_FIXTURE_LOCAL(ValueTest, compareArray) {
  // array compare size then content
  Json::Value emptyArray(Json::arrayValue);
  Json::Value l1aArray;
  l1aArray.append(0);
  Json::Value l1bArray;
  l1bArray.append(10);
  Json::Value l2aArray;
  l2aArray.append(0);
  l2aArray.append(0);
  Json::Value l2bArray;
  l2bArray.append(0);
  l2bArray.append(10);
  JSONTEST_ASSERT_PRED(checkIsLess(emptyArray, l1aArray));
  JSONTEST_ASSERT_PRED(checkIsLess(emptyArray, l2aArray));
  JSONTEST_ASSERT_PRED(checkIsLess(l1aArray, l1bArray));
  JSONTEST_ASSERT_PRED(checkIsLess(l1bArray, l2aArray));
  JSONTEST_ASSERT_PRED(checkIsLess(l2aArray, l2bArray));
  JSONTEST_ASSERT_PRED(checkIsEqual(emptyArray, Json::Value(emptyArray)));
  JSONTEST_ASSERT_PRED(checkIsEqual(l1aArray, Json::Value(l1aArray)));
  JSONTEST_ASSERT_PRED(checkIsEqual(l1bArray, Json::Value(l1bArray)));
  JSONTEST_ASSERT_PRED(checkIsEqual(l2aArray, Json::Value(l2aArray)));
  JSONTEST_ASSERT_PRED(checkIsEqual(l2bArray, Json::Value(l2bArray)));
}

JSONTEST_FIXTURE_LOCAL(ValueTest, compareObject) {
  // object compare size then content
  Json::Value emptyObject(Json::objectValue);
  Json::Value l1aObject;
  l1aObject["key1"] = 0;
  Json::Value l1bObject;
  l1bObject["key1"] = 10;
  Json::Value l2aObject;
  l2aObject["key1"] = 0;
  l2aObject["key2"] = 0;
  Json::Value l2bObject;
  l2bObject["key1"] = 10;
  l2bObject["key2"] = 0;
  JSONTEST_ASSERT_PRED(checkIsLess(emptyObject, l1aObject));
  JSONTEST_ASSERT_PRED(checkIsLess(l1aObject, l1bObject));
  JSONTEST_ASSERT_PRED(checkIsLess(l1bObject, l2aObject));
  JSONTEST_ASSERT_PRED(checkIsLess(l2aObject, l2bObject));
  JSONTEST_ASSERT_PRED(checkIsEqual(emptyObject, Json::Value(emptyObject)));
  JSONTEST_ASSERT_PRED(checkIsEqual(l1aObject, Json::Value(l1aObject)));
  JSONTEST_ASSERT_PRED(checkIsEqual(l1bObject, Json::Value(l1bObject)));
  JSONTEST_ASSERT_PRED(checkIsEqual(l2aObject, Json::Value(l2aObject)));
  JSONTEST_ASSERT_PRED(checkIsEqual(l2bObject, Json::Value(l2bObject)));
  {
    Json::Value aObject;
    aObject["a"] = 10;
    Json::Value bObject;
    bObject["b"] = 0;
    Json::Value cObject;
    cObject["c"] = 20;
    cObject["f"] = 15;
    Json::Value dObject;
    dObject["d"] = -2;
    dObject["e"] = 10;
    JSONTEST_ASSERT_PRED(checkIsLess(aObject, bObject));
    JSONTEST_ASSERT_PRED(checkIsLess(bObject, cObject));
    JSONTEST_ASSERT_PRED(checkIsLess(cObject, dObject));
    JSONTEST_ASSERT_PRED(checkIsEqual(aObject, Json::Value(aObject)));
    JSONTEST_ASSERT_PRED(checkIsEqual(bObject, Json::Value(bObject)));
    JSONTEST_ASSERT_PRED(checkIsEqual(cObject, Json::Value(cObject)));
    JSONTEST_ASSERT_PRED(checkIsEqual(dObject, Json::Value(dObject)));
  }
}

JSONTEST_FIXTURE_LOCAL(ValueTest, compareType) {
  // object of different type are ordered according to their type
  JSONTEST_ASSERT_PRED(checkIsLess(Json::Value(), Json::Value(1)));
  JSONTEST_ASSERT_PRED(checkIsLess(Json::Value(1), Json::Value(1u)));
  JSONTEST_ASSERT_PRED(checkIsLess(Json::Value(1u), Json::Value(1.0)));
  JSONTEST_ASSERT_PRED(checkIsLess(Json::Value(1.0), Json::Value("a")));
  JSONTEST_ASSERT_PRED(checkIsLess(Json::Value("a"), Json::Value(true)));
  JSONTEST_ASSERT_PRED(
      checkIsLess(Json::Value(true), Json::Value(Json::arrayValue)));
  JSONTEST_ASSERT_PRED(checkIsLess(Json::Value(Json::arrayValue),
                                   Json::Value(Json::objectValue)));
}

JSONTEST_FIXTURE_LOCAL(ValueTest, CopyObject) {
  Json::Value arrayVal;
  arrayVal.append("val1");
  arrayVal.append("val2");
  arrayVal.append("val3");
  Json::Value stringVal("string value");
  Json::Value copy1, copy2;
  {
    Json::Value arrayCopy, stringCopy;
    arrayCopy.copy(arrayVal);
    stringCopy.copy(stringVal);
    JSONTEST_ASSERT_PRED(checkIsEqual(arrayCopy, arrayVal));
    JSONTEST_ASSERT_PRED(checkIsEqual(stringCopy, stringVal));
    arrayCopy.append("val4");
    JSONTEST_ASSERT(arrayCopy.size() == 4);
    arrayVal.append("new4");
    arrayVal.append("new5");
    JSONTEST_ASSERT(arrayVal.size() == 5);
    JSONTEST_ASSERT(!(arrayCopy == arrayVal));
    stringCopy = "another string";
    JSONTEST_ASSERT(!(stringCopy == stringVal));
    copy1.copy(arrayCopy);
    copy2.copy(stringCopy);
  }
  JSONTEST_ASSERT(arrayVal.size() == 5);
  JSONTEST_ASSERT(stringVal == "string value");
  JSONTEST_ASSERT(copy1.size() == 4);
  JSONTEST_ASSERT(copy2 == "another string");
  copy1.copy(stringVal);
  JSONTEST_ASSERT(copy1 == "string value");
  copy2.copy(arrayVal);
  JSONTEST_ASSERT(copy2.size() == 5);
  {
    Json::Value srcObject, objectCopy, otherObject;
    srcObject["key0"] = 10;
    objectCopy.copy(srcObject);
    JSONTEST_ASSERT(srcObject["key0"].asInt() == 10);
    JSONTEST_ASSERT(objectCopy["key0"].asInt() == 10);
    JSONTEST_ASSERT(srcObject.getMemberNames().size() == 1);
    JSONTEST_ASSERT(objectCopy.getMemberNames().size() == 1);
    otherObject["key1"] = 15;
    otherObject["key2"] = 16;
    JSONTEST_ASSERT(otherObject.getMemberNames().size() == 2);
    objectCopy.copy(otherObject);
    JSONTEST_ASSERT(objectCopy["key1"].asInt() == 15);
    JSONTEST_ASSERT(objectCopy["key2"].asInt() == 16);
    JSONTEST_ASSERT(objectCopy.getMemberNames().size() == 2);
    otherObject["key1"] = 20;
    JSONTEST_ASSERT(objectCopy["key1"].asInt() == 15);
  }
}

void ValueTest::checkIsLess(const Json::Value& x, const Json::Value& y) {
  JSONTEST_ASSERT(x < y);
  JSONTEST_ASSERT(y > x);
  JSONTEST_ASSERT(x <= y);
  JSONTEST_ASSERT(y >= x);
  JSONTEST_ASSERT(!(x == y));
  JSONTEST_ASSERT(!(y == x));
  JSONTEST_ASSERT(!(x >= y));
  JSONTEST_ASSERT(!(y <= x));
  JSONTEST_ASSERT(!(x > y));
  JSONTEST_ASSERT(!(y < x));
  JSONTEST_ASSERT(x.compare(y) < 0);
  JSONTEST_ASSERT(y.compare(x) >= 0);
}

void ValueTest::checkIsEqual(const Json::Value& x, const Json::Value& y) {
  JSONTEST_ASSERT(x == y);
  JSONTEST_ASSERT(y == x);
  JSONTEST_ASSERT(x <= y);
  JSONTEST_ASSERT(y <= x);
  JSONTEST_ASSERT(x >= y);
  JSONTEST_ASSERT(y >= x);
  JSONTEST_ASSERT(!(x < y));
  JSONTEST_ASSERT(!(y < x));
  JSONTEST_ASSERT(!(x > y));
  JSONTEST_ASSERT(!(y > x));
  JSONTEST_ASSERT(x.compare(y) == 0);
  JSONTEST_ASSERT(y.compare(x) == 0);
}

JSONTEST_FIXTURE_LOCAL(ValueTest, typeChecksThrowExceptions) {
#if JSON_USE_EXCEPTION

  Json::Value intVal(1);
  Json::Value strVal("Test");
  Json::Value objVal(Json::objectValue);
  Json::Value arrVal(Json::arrayValue);

  JSONTEST_ASSERT_THROWS(intVal["test"]);
  JSONTEST_ASSERT_THROWS(strVal["test"]);
  JSONTEST_ASSERT_THROWS(arrVal["test"]);

  JSONTEST_ASSERT_THROWS(intVal.removeMember("test"));
  JSONTEST_ASSERT_THROWS(strVal.removeMember("test"));
  JSONTEST_ASSERT_THROWS(arrVal.removeMember("test"));

  JSONTEST_ASSERT_THROWS(intVal.getMemberNames());
  JSONTEST_ASSERT_THROWS(strVal.getMemberNames());
  JSONTEST_ASSERT_THROWS(arrVal.getMemberNames());

  JSONTEST_ASSERT_THROWS(intVal[0]);
  JSONTEST_ASSERT_THROWS(objVal[0]);
  JSONTEST_ASSERT_THROWS(strVal[0]);

  JSONTEST_ASSERT_THROWS(intVal.clear());

  JSONTEST_ASSERT_THROWS(intVal.resize(1));
  JSONTEST_ASSERT_THROWS(strVal.resize(1));
  JSONTEST_ASSERT_THROWS(objVal.resize(1));

  JSONTEST_ASSERT_THROWS(intVal.asCString());

  JSONTEST_ASSERT_THROWS(objVal.asString());
  JSONTEST_ASSERT_THROWS(arrVal.asString());

  JSONTEST_ASSERT_THROWS(strVal.asInt());
  JSONTEST_ASSERT_THROWS(objVal.asInt());
  JSONTEST_ASSERT_THROWS(arrVal.asInt());

  JSONTEST_ASSERT_THROWS(strVal.asUInt());
  JSONTEST_ASSERT_THROWS(objVal.asUInt());
  JSONTEST_ASSERT_THROWS(arrVal.asUInt());

  JSONTEST_ASSERT_THROWS(strVal.asInt64());
  JSONTEST_ASSERT_THROWS(objVal.asInt64());
  JSONTEST_ASSERT_THROWS(arrVal.asInt64());

  JSONTEST_ASSERT_THROWS(strVal.asUInt64());
  JSONTEST_ASSERT_THROWS(objVal.asUInt64());
  JSONTEST_ASSERT_THROWS(arrVal.asUInt64());

  JSONTEST_ASSERT_THROWS(strVal.asDouble());
  JSONTEST_ASSERT_THROWS(objVal.asDouble());
  JSONTEST_ASSERT_THROWS(arrVal.asDouble());

  JSONTEST_ASSERT_THROWS(strVal.asFloat());
  JSONTEST_ASSERT_THROWS(objVal.asFloat());
  JSONTEST_ASSERT_THROWS(arrVal.asFloat());

  JSONTEST_ASSERT_THROWS(strVal.asBool());
  JSONTEST_ASSERT_THROWS(objVal.asBool());
  JSONTEST_ASSERT_THROWS(arrVal.asBool());

#endif
}

JSONTEST_FIXTURE_LOCAL(ValueTest, offsetAccessors) {
  Json::Value x;
  JSONTEST_ASSERT(x.getOffsetStart() == 0);
  JSONTEST_ASSERT(x.getOffsetLimit() == 0);
  x.setOffsetStart(10);
  x.setOffsetLimit(20);
  JSONTEST_ASSERT(x.getOffsetStart() == 10);
  JSONTEST_ASSERT(x.getOffsetLimit() == 20);
  Json::Value y(x);
  JSONTEST_ASSERT(y.getOffsetStart() == 10);
  JSONTEST_ASSERT(y.getOffsetLimit() == 20);
  Json::Value z;
  z.swap(y);
  JSONTEST_ASSERT(z.getOffsetStart() == 10);
  JSONTEST_ASSERT(z.getOffsetLimit() == 20);
  JSONTEST_ASSERT(y.getOffsetStart() == 0);
  JSONTEST_ASSERT(y.getOffsetLimit() == 0);
}

JSONTEST_FIXTURE_LOCAL(ValueTest, StaticString) {
  char mutant[] = "hello";
  Json::StaticString ss(mutant);
  Json::String regular(mutant);
  mutant[1] = 'a';
  JSONTEST_ASSERT_STRING_EQUAL("hallo", ss.c_str());
  JSONTEST_ASSERT_STRING_EQUAL("hello", regular.c_str());
  {
    Json::Value root;
    root["top"] = ss;
    JSONTEST_ASSERT_STRING_EQUAL("hallo", root["top"].asString());
    mutant[1] = 'u';
    JSONTEST_ASSERT_STRING_EQUAL("hullo", root["top"].asString());
  }
  {
    Json::Value root;
    root["top"] = regular;
    JSONTEST_ASSERT_STRING_EQUAL("hello", root["top"].asString());
    mutant[1] = 'u';
    JSONTEST_ASSERT_STRING_EQUAL("hello", root["top"].asString());
  }
}

JSONTEST_FIXTURE_LOCAL(ValueTest, WideString) {
  // https://github.com/open-source-parsers/jsoncpp/issues/756
  // Spelled as explicit UTF-8 bytes rather than \u escapes: a narrow \u
  // escape is converted to the execution character set, which is not UTF-8
  // on MSVC without /utf-8 (and VS2005 has no /utf-8 switch at all).
  const Json::String uni = "\xE5\xBC\x8F"  // U+5F0F "shi"
                           "\xEF\xBC\x8C"  // U+FF0C fullwidth comma
                           "\xE8\xBF\x9B"; // U+8FDB "jin"
  Json::String styled;
  {
    Json::Value v;
    v["abc"] = uni;
    styled = v.toStyledString();
  }
  Json::Value root;
  {
    JSONCPP_STRING errs;
    Json::IStringStream iss(styled);
    bool ok = parseFromStream(Json::CharReaderBuilder(), iss, &root, &errs);
    JSONTEST_ASSERT(ok);
    if (!ok) {
      std::cerr << "errs: " << errs << std::endl;
    }
  }
  JSONTEST_ASSERT_STRING_EQUAL(root["abc"].asString(), uni);
}

JSONTEST_FIXTURE_LOCAL(ValueTest, CommentBefore) {
  Json::Value val; // fill val
  val.setComment(Json::String("// this comment should appear before"),
                 Json::commentBefore);
  Json::StreamWriterBuilder wbuilder;
  wbuilder.settings_["commentStyle"] = "All";
  {
    char const expected[] = "// this comment should appear before\nnull";
    Json::String result = Json::writeString(wbuilder, val);
    JSONTEST_ASSERT_STRING_EQUAL(expected, result);
    Json::String res2 = val.toStyledString();
    Json::String exp2 = "\n";
    exp2 += expected;
    exp2 += "\n";
    JSONTEST_ASSERT_STRING_EQUAL(exp2, res2);
  }
  Json::Value other = "hello";
  val.swapPayload(other);
  {
    char const expected[] = "// this comment should appear before\n\"hello\"";
    Json::String result = Json::writeString(wbuilder, val);
    JSONTEST_ASSERT_STRING_EQUAL(expected, result);
    Json::String res2 = val.toStyledString();
    Json::String exp2 = "\n";
    exp2 += expected;
    exp2 += "\n";
    JSONTEST_ASSERT_STRING_EQUAL(exp2, res2);
    JSONTEST_ASSERT_STRING_EQUAL("null\n", other.toStyledString());
  }
  val = "hello";
  // val.setComment("// this comment should appear before",
  // Json::CommentPlacement::commentBefore); Assignment over-writes comments.
  {
    char const expected[] = "\"hello\"";
    Json::String result = Json::writeString(wbuilder, val);
    JSONTEST_ASSERT_STRING_EQUAL(expected, result);
    Json::String res2 = val.toStyledString();
    Json::String exp2;
    exp2 += expected;
    exp2 += "\n";
    JSONTEST_ASSERT_STRING_EQUAL(exp2, res2);
  }
}

JSONTEST_FIXTURE_LOCAL(ValueTest, zeroes) {
  char const cstr[] = "h\0i";
  Json::String binary(cstr, sizeof(cstr)); // include trailing 0
  JSONTEST_ASSERT_EQUAL(4U, binary.length());
  Json::StreamWriterBuilder b;
  {
    Json::Value root;
    root = binary;
    JSONTEST_ASSERT_STRING_EQUAL(binary, root.asString());
  }
  {
    char const top[] = "top";
    Json::Value root;
    root[top] = binary;
    JSONTEST_ASSERT_STRING_EQUAL(binary, root[top].asString());
    Json::Value removed;
    bool did;
    did = root.removeMember(top, top + sizeof(top) - 1U, &removed);
    JSONTEST_ASSERT(did);
    JSONTEST_ASSERT_STRING_EQUAL(binary, removed.asString());
    did = root.removeMember(top, top + sizeof(top) - 1U, &removed);
    JSONTEST_ASSERT(!did);
    JSONTEST_ASSERT_STRING_EQUAL(binary, removed.asString()); // still
  }
}

JSONTEST_FIXTURE_LOCAL(ValueTest, zeroesInKeys) {
  char const cstr[] = "h\0i";
  Json::String binary(cstr, sizeof(cstr)); // include trailing 0
  JSONTEST_ASSERT_EQUAL(4U, binary.length());
  {
    Json::Value root;
    root[binary] = "there";
    JSONTEST_ASSERT_STRING_EQUAL("there", root[binary].asString());
    JSONTEST_ASSERT(!root.isMember("h"));
    JSONTEST_ASSERT(root.isMember(binary));
    JSONTEST_ASSERT_STRING_EQUAL(
        "there", root.get(binary, Json::Value::nullSingleton()).asString());
    Json::Value removed;
    bool did;
    did = root.removeMember(binary.data(), binary.data() + binary.length(),
                            &removed);
    JSONTEST_ASSERT(did);
    JSONTEST_ASSERT_STRING_EQUAL("there", removed.asString());
    did = root.removeMember(binary.data(), binary.data() + binary.length(),
                            &removed);
    JSONTEST_ASSERT(!did);
    JSONTEST_ASSERT_STRING_EQUAL("there", removed.asString()); // still
    JSONTEST_ASSERT(!root.isMember(binary));
    JSONTEST_ASSERT_STRING_EQUAL(
        "", root.get(binary, Json::Value::nullSingleton()).asString());
  }
}

JSONTEST_FIXTURE_LOCAL(ValueTest, specialFloats) {
  Json::StreamWriterBuilder b;
  b.settings_["useSpecialFloats"] = true;

  Json::Value v = std::numeric_limits<double>::quiet_NaN();
  Json::String expected = "NaN";
  Json::String result = Json::writeString(b, v);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);

  v = std::numeric_limits<double>::infinity();
  expected = "Infinity";
  result = Json::writeString(b, v);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);

  v = -std::numeric_limits<double>::infinity();
  expected = "-Infinity";
  result = Json::writeString(b, v);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);
}

JSONTEST_FIXTURE_LOCAL(ValueTest, precision) {
  Json::StreamWriterBuilder b;
  b.settings_["precision"] = 5;

  Json::Value v = 100.0 / 3;
  Json::String expected = "33.333";
  Json::String result = Json::writeString(b, v);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);

  v = 0.25000000;
  expected = "0.25";
  result = Json::writeString(b, v);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);

  v = 0.2563456;
  expected = "0.25635";
  result = Json::writeString(b, v);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);

  b.settings_["precision"] = 1;
  expected = "0.3";
  result = Json::writeString(b, v);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);

  b.settings_["precision"] = 17;
  v = 1234857476305.256345694873740545068;
  expected = "1234857476305.2563";
  result = Json::writeString(b, v);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);

  b.settings_["precision"] = 24;
  v = 0.256345694873740545068;
  expected = "0.25634569487374054";
  result = Json::writeString(b, v);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);

  b.settings_["precision"] = 5;
  b.settings_["precisionType"] = "decimal";
  v = 0.256345694873740545068;
  expected = "0.25635";
  result = Json::writeString(b, v);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);

  b.settings_["precision"] = 1;
  b.settings_["precisionType"] = "decimal";
  v = 0.256345694873740545068;
  expected = "0.3";
  result = Json::writeString(b, v);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);

  b.settings_["precision"] = 10;
  b.settings_["precisionType"] = "decimal";
  v = 0.23300000;
  expected = "0.233";
  result = Json::writeString(b, v);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);

  // Regression (issue #1): precision=0 with decimalPlaces must round to an
  // integer WITHOUT corrupting the magnitude or producing invalid JSON like
  // "1.0" (for 10.0) or ".0" (for 0.0). Backported from upstream master.
  b.settings_["precision"] = 0;
  b.settings_["precisionType"] = "decimal";
  v = 123.56345694873740545068;
  expected = "124";
  result = Json::writeString(b, v);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);

  v = 1230.001;
  expected = "1230";
  result = Json::writeString(b, v);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);

  v = 1231.5;
  expected = "1232";
  result = Json::writeString(b, v);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);

  // Exact multiples of 10 must keep their magnitude (was silently shrunk 10x).
  v = 10.0;
  expected = "10";
  result = Json::writeString(b, v);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);

  // 0.0 must stay a valid number (was emitted as the illegal ".0").
  v = 0.0;
  expected = "0";
  result = Json::writeString(b, v);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);
}
JSONTEST_FIXTURE_LOCAL(ValueTest, searchValueByPath) {
  Json::Value root, subroot;
  root["property1"][0] = 0;
  root["property1"][1] = 1;
  subroot["object"] = "object";
  root["property2"] = subroot;

  const Json::Value defaultValue("error");
  Json::FastWriter writer;

  {
    const Json::String expected("{"
                                "\"property1\":[0,1],"
                                "\"property2\":{\"object\":\"object\"}"
                                "}\n");
    Json::String outcome = writer.write(root);
    JSONTEST_ASSERT_STRING_EQUAL(expected, outcome);

    // Array member exists.
    const Json::Path path1(".property1.[%]", 1);
    Json::Value result = path1.resolve(root);
    JSONTEST_ASSERT_EQUAL(Json::Value(1), result);
    result = path1.resolve(root, defaultValue);
    JSONTEST_ASSERT_EQUAL(Json::Value(1), result);

    // Array member does not exist.
    const Json::Path path2(".property1.[2]");
    result = path2.resolve(root);
    JSONTEST_ASSERT_EQUAL(Json::nullValue, result);
    result = path2.resolve(root, defaultValue);
    JSONTEST_ASSERT_EQUAL(defaultValue, result);

    // Access array path form error
    const Json::Path path3(".property1.0");
    result = path3.resolve(root);
    JSONTEST_ASSERT_EQUAL(Json::nullValue, result);
    result = path3.resolve(root, defaultValue);
    JSONTEST_ASSERT_EQUAL(defaultValue, result);

    // Object member exists.
    const Json::Path path4(".property2.%", "object");
    result = path4.resolve(root);
    JSONTEST_ASSERT_EQUAL(Json::Value("object"), result);
    result = path4.resolve(root, defaultValue);
    JSONTEST_ASSERT_EQUAL(Json::Value("object"), result);

    // Object member does not exist.
    const Json::Path path5(".property2.hello");
    result = path5.resolve(root);
    JSONTEST_ASSERT_EQUAL(Json::nullValue, result);
    result = path5.resolve(root, defaultValue);
    JSONTEST_ASSERT_EQUAL(defaultValue, result);

    // Access object path form error
    const Json::Path path6(".property2.[0]");
    result = path5.resolve(root);
    JSONTEST_ASSERT_EQUAL(Json::nullValue, result);
    result = path6.resolve(root, defaultValue);
    JSONTEST_ASSERT_EQUAL(defaultValue, result);

    // resolve will not change the value
    outcome = writer.write(root);
    JSONTEST_ASSERT_STRING_EQUAL(expected, outcome);
  }
  {
    const Json::String expected("{"
                                "\"property1\":[0,1,null],"
                                "\"property2\":{"
                                "\"hello\":null,"
                                "\"object\":\"object\"}}\n");
    Json::Path path1(".property1.[%]", 2);
    Json::Value& value1 = path1.make(root);
    JSONTEST_ASSERT_EQUAL(Json::nullValue, value1);

    Json::Path path2(".property2.%", "hello");
    Json::Value& value2 = path2.make(root);
    JSONTEST_ASSERT_EQUAL(Json::nullValue, value2);

    // make will change the value
    const Json::String outcome = writer.write(root);
    JSONTEST_ASSERT_STRING_EQUAL(expected, outcome);
  }
}

JSONTEST_FIXTURE_LOCAL(ValueTest, asInt64UInt64Boundary) {
  // Regression (#6): asInt64()/asUInt64() must reject a double sitting exactly
  // on the 2^63 / 2^64 boundary. The old InRange() check used <= against a
  // double-rounded upper bound (double(maxInt64) rounds up to 2^63), so
  // exactly 2^63.0 slipped through the assert and the subsequent
  // double->integer conversion was UB (MSVC yields INT64_MIN). It must throw.
  Json::Value v;
  v = 9223372036854775808.0; // exactly 2^63
#if JSON_USE_EXCEPTION
  JSONTEST_ASSERT_THROWS(v.asInt64());
  v = 18446744073709551616.0; // exactly 2^64
  JSONTEST_ASSERT_THROWS(v.asUInt64());
#endif
  // With JSON_USE_EXCEPTION=0 an out-of-range conversion aborts via
  // JSON_ASSERT_MESSAGE (even under NDEBUG) and is pinned by the
  // NoExceptionsTest death tests below instead of being called in-process.
  // In-range doubles must still convert (guard against over-rejection).
  v = 123.0;
  JSONTEST_ASSERT_EQUAL(Json::Int64(123), v.asInt64());
  JSONTEST_ASSERT_EQUAL(Json::UInt64(123), v.asUInt64());
}

// Regression (#7): Path::make on a node whose type does not match the path
// argument must throw. The old code only had an empty "// Error:" comment, so
// in release builds (asserts compiled out) it fell through to operator[] on a
// non-array/non-object node and dereferenced value_.map_ as a wild pointer.
// In debug/test builds operator[]'s own assert already throws, so this test
// also pins the release-safe fix and guards against future regression.
JSONTEST_FIXTURE_LOCAL(ValueTest, pathMakeTypeMismatch) {
  Json::Value root;
  root["property1"][0] = 0;               // property1 is an array
  root["property2"]["object"] = "object"; // property2 is an object

  // Index argument applied to a non-array (object) node -> fail.
  // Key argument applied to a non-object (array) node -> fail.
#if JSON_USE_EXCEPTION
  JSONTEST_ASSERT_THROWS(Json::Path(".property2.[0]").make(root));
  JSONTEST_ASSERT_THROWS(Json::Path(".property1.hello").make(root));
#else
  // With JSON_USE_EXCEPTION=0 make() aborts via throwLogicError (covered by
  // NoExceptionsTest); resolve() stays non-mutating and returns null.
  JSONTEST_ASSERT(Json::Path(".property2.[0]").resolve(root).isNull());
  JSONTEST_ASSERT(Json::Path(".property1.hello").resolve(root).isNull());
#endif
}
struct FastWriterTest : JsonTest::TestCase {};

JSONTEST_FIXTURE_LOCAL(FastWriterTest, dropNullPlaceholders) {
  Json::FastWriter writer;
  Json::Value nullValue;
  JSONTEST_ASSERT(writer.write(nullValue) == "null\n");

  writer.dropNullPlaceholders();
  JSONTEST_ASSERT(writer.write(nullValue) == "\n");
}

JSONTEST_FIXTURE_LOCAL(FastWriterTest, enableYAMLCompatibility) {
  Json::FastWriter writer;
  Json::Value root;
  root["hello"] = "world";

  JSONTEST_ASSERT(writer.write(root) == "{\"hello\":\"world\"}\n");

  writer.enableYAMLCompatibility();
  JSONTEST_ASSERT(writer.write(root) == "{\"hello\": \"world\"}\n");
}

JSONTEST_FIXTURE_LOCAL(FastWriterTest, omitEndingLineFeed) {
  Json::FastWriter writer;
  Json::Value nullValue;

  JSONTEST_ASSERT(writer.write(nullValue) == "null\n");

  writer.omitEndingLineFeed();
  JSONTEST_ASSERT(writer.write(nullValue) == "null");
}

JSONTEST_FIXTURE_LOCAL(FastWriterTest, writeNumericValue) {
  Json::FastWriter writer;
  const Json::String expected("{"
                              "\"emptyValue\":null,"
                              "\"false\":false,"
                              "\"null\":\"null\","
                              "\"number\":-6200000000000000.0,"
                              "\"real\":1.256,"
                              "\"uintValue\":17"
                              "}\n");
  Json::Value root;
  root["emptyValue"] = Json::nullValue;
  root["false"] = false;
  root["null"] = "null";
  root["number"] = -6.2e+15;
  root["real"] = 1.256;
  root["uintValue"] = Json::Value(17U);

  const Json::String result = writer.write(root);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);
}

JSONTEST_FIXTURE_LOCAL(FastWriterTest, writeArrays) {
  Json::FastWriter writer;
  const Json::String expected("{"
                              "\"property1\":[\"value1\",\"value2\"],"
                              "\"property2\":[]"
                              "}\n");
  Json::Value root;
  root["property1"][0] = "value1";
  root["property1"][1] = "value2";
  root["property2"] = Json::arrayValue;

  const Json::String result = writer.write(root);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);
}

JSONTEST_FIXTURE_LOCAL(FastWriterTest, writeNestedObjects) {
  Json::FastWriter writer;
  const Json::String expected("{"
                              "\"object1\":{"
                              "\"bool\":true,"
                              "\"nested\":123"
                              "},"
                              "\"object2\":{}"
                              "}\n");
  Json::Value root, child;
  child["nested"] = 123;
  child["bool"] = true;
  root["object1"] = child;
  root["object2"] = Json::objectValue;

  const Json::String result = writer.write(root);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);
}

struct StyledWriterTest : JsonTest::TestCase {};

JSONTEST_FIXTURE_LOCAL(StyledWriterTest, writeNumericValue) {
  Json::StyledWriter writer;
  const Json::String expected("{\n"
                              "   \"emptyValue\" : null,\n"
                              "   \"false\" : false,\n"
                              "   \"null\" : \"null\",\n"
                              "   \"number\" : -6200000000000000.0,\n"
                              "   \"real\" : 1.256,\n"
                              "   \"uintValue\" : 17\n"
                              "}\n");
  Json::Value root;
  root["emptyValue"] = Json::nullValue;
  root["false"] = false;
  root["null"] = "null";
  root["number"] = -6.2e+15;
  root["real"] = 1.256;
  root["uintValue"] = Json::Value(17U);

  const Json::String result = writer.write(root);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);
}

JSONTEST_FIXTURE_LOCAL(StyledWriterTest, writeArrays) {
  Json::StyledWriter writer;
  const Json::String expected("{\n"
                              "   \"property1\" : [ \"value1\", \"value2\" ],\n"
                              "   \"property2\" : []\n"
                              "}\n");
  Json::Value root;
  root["property1"][0] = "value1";
  root["property1"][1] = "value2";
  root["property2"] = Json::arrayValue;

  const Json::String result = writer.write(root);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);
}

JSONTEST_FIXTURE_LOCAL(StyledWriterTest, writeNestedObjects) {
  Json::StyledWriter writer;
  const Json::String expected("{\n"
                              "   \"object1\" : {\n"
                              "      \"bool\" : true,\n"
                              "      \"nested\" : 123\n"
                              "   },\n"
                              "   \"object2\" : {}\n"
                              "}\n");
  Json::Value root, child;
  child["nested"] = 123;
  child["bool"] = true;
  root["object1"] = child;
  root["object2"] = Json::objectValue;

  const Json::String result = writer.write(root);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);
}

JSONTEST_FIXTURE_LOCAL(StyledWriterTest, multiLineArray) {
  Json::StyledWriter writer;
  {
    // Array member has more than 20 print effect rendering lines
    const Json::String expected("[\n   "
                                "0,\n   1,\n   2,\n   "
                                "3,\n   4,\n   5,\n   "
                                "6,\n   7,\n   8,\n   "
                                "9,\n   10,\n   11,\n   "
                                "12,\n   13,\n   14,\n   "
                                "15,\n   16,\n   17,\n   "
                                "18,\n   19,\n   20\n]\n");
    Json::Value root;
    for (Json::ArrayIndex i = 0; i < 21; i++)
      root[i] = i;
    const Json::String result = writer.write(root);
    JSONTEST_ASSERT_STRING_EQUAL(expected, result);
  }
  {
    // Array members do not exceed 21 print effects to render a single line
    const Json::String expected("[ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 ]\n");
    Json::Value root;
    for (Json::ArrayIndex i = 0; i < 10; i++)
      root[i] = i;
    const Json::String result = writer.write(root);
    JSONTEST_ASSERT_STRING_EQUAL(expected, result);
  }
}

JSONTEST_FIXTURE_LOCAL(StyledWriterTest, writeValueWithComment) {
  Json::StyledWriter writer;
  {
    const Json::String expected("\n//commentBeforeValue\n\"hello\"\n");
    Json::Value root = "hello";
    root.setComment(Json::String("//commentBeforeValue"), Json::commentBefore);
    const Json::String result = writer.write(root);
    JSONTEST_ASSERT_STRING_EQUAL(expected, result);
  }
  {
    const Json::String expected("\"hello\" //commentAfterValueOnSameLine\n");
    Json::Value root = "hello";
    root.setComment(Json::String("//commentAfterValueOnSameLine"),
                    Json::commentAfterOnSameLine);
    const Json::String result = writer.write(root);
    JSONTEST_ASSERT_STRING_EQUAL(expected, result);
  }
  {
    const Json::String expected("\"hello\"\n//commentAfter\n\n");
    Json::Value root = "hello";
    root.setComment(Json::String("//commentAfter"), Json::commentAfter);
    const Json::String result = writer.write(root);
    JSONTEST_ASSERT_STRING_EQUAL(expected, result);
  }
}

// Regression (issue #2): an object key may legitimately contain an embedded
// NUL (CZString stores keys by length). StyledWriter must emit the full key,
// not truncate it at the NUL the way valueToQuotedString(name.c_str()) did.
JSONTEST_FIXTURE_LOCAL(StyledWriterTest, embeddedNULInKey) {
  Json::StyledWriter writer;
  Json::Value root;
  root[Json::String("a\0b", 3)] = 1;
  const Json::String result = writer.write(root);
  JSONTEST_ASSERT(result.find("\"a\\u0000b\"") != Json::String::npos);
}

struct StyledStreamWriterTest : JsonTest::TestCase {};

JSONTEST_FIXTURE_LOCAL(StyledStreamWriterTest, writeNumericValue) {
  Json::StyledStreamWriter writer;
  const Json::String expected("{\n"
                              "\t\"emptyValue\" : null,\n"
                              "\t\"false\" : false,\n"
                              "\t\"null\" : \"null\",\n"
                              "\t\"number\" : -6200000000000000.0,\n"
                              "\t\"real\" : 1.256,\n"
                              "\t\"uintValue\" : 17\n"
                              "}\n");

  Json::Value root;
  root["emptyValue"] = Json::nullValue;
  root["false"] = false;
  root["null"] = "null";
  root["number"] = -6.2e+15; // big float number
  root["real"] = 1.256;      // float number
  root["uintValue"] = Json::Value(17U);

  Json::OStringStream sout;
  writer.write(sout, root);
  const Json::String result = sout.str();
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);
}

JSONTEST_FIXTURE_LOCAL(StyledStreamWriterTest, writeArrays) {
  Json::StyledStreamWriter writer;
  const Json::String expected("{\n"
                              "\t\"property1\" : [ \"value1\", \"value2\" ],\n"
                              "\t\"property2\" : []\n"
                              "}\n");
  Json::Value root;
  root["property1"][0] = "value1";
  root["property1"][1] = "value2";
  root["property2"] = Json::arrayValue;

  Json::OStringStream sout;
  writer.write(sout, root);
  const Json::String result = sout.str();
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);
}

JSONTEST_FIXTURE_LOCAL(StyledStreamWriterTest, writeNestedObjects) {
  Json::StyledStreamWriter writer;
  const Json::String expected("{\n"
                              "\t\"object1\" : \n"
                              "\t"
                              "{\n"
                              "\t\t\"bool\" : true,\n"
                              "\t\t\"nested\" : 123\n"
                              "\t},\n"
                              "\t\"object2\" : {}\n"
                              "}\n");
  Json::Value root, child;
  child["nested"] = 123;
  child["bool"] = true;
  root["object1"] = child;
  root["object2"] = Json::objectValue;

  Json::OStringStream sout;
  writer.write(sout, root);
  const Json::String result = sout.str();
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);
}

JSONTEST_FIXTURE_LOCAL(StyledStreamWriterTest, multiLineArray) {
  {
    // Array member has more than 20 print effect rendering lines
    const Json::String expected("[\n\t0,"
                                "\n\t1,"
                                "\n\t2,"
                                "\n\t3,"
                                "\n\t4,"
                                "\n\t5,"
                                "\n\t6,"
                                "\n\t7,"
                                "\n\t8,"
                                "\n\t9,"
                                "\n\t10,"
                                "\n\t11,"
                                "\n\t12,"
                                "\n\t13,"
                                "\n\t14,"
                                "\n\t15,"
                                "\n\t16,"
                                "\n\t17,"
                                "\n\t18,"
                                "\n\t19,"
                                "\n\t20\n]\n");
    Json::StyledStreamWriter writer;
    Json::Value root;
    for (Json::ArrayIndex i = 0; i < 21; i++)
      root[i] = i;
    Json::OStringStream sout;
    writer.write(sout, root);
    const Json::String result = sout.str();
    JSONTEST_ASSERT_STRING_EQUAL(expected, result);
  }
  {
    Json::StyledStreamWriter writer;
    // Array members do not exceed 21 print effects to render a single line
    const Json::String expected("[ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 ]\n");
    Json::Value root;
    for (Json::ArrayIndex i = 0; i < 10; i++)
      root[i] = i;
    Json::OStringStream sout;
    writer.write(sout, root);
    const Json::String result = sout.str();
    JSONTEST_ASSERT_STRING_EQUAL(expected, result);
  }
}

JSONTEST_FIXTURE_LOCAL(StyledStreamWriterTest, writeValueWithComment) {
  Json::StyledStreamWriter writer("\t");
  {
    const Json::String expected("//commentBeforeValue\n\"hello\"\n");
    Json::Value root = "hello";
    Json::OStringStream sout;
    root.setComment(Json::String("//commentBeforeValue"), Json::commentBefore);
    writer.write(sout, root);
    const Json::String result = sout.str();
    JSONTEST_ASSERT_STRING_EQUAL(expected, result);
  }
  {
    const Json::String expected("\"hello\" //commentAfterValueOnSameLine\n");
    Json::Value root = "hello";
    Json::OStringStream sout;
    root.setComment(Json::String("//commentAfterValueOnSameLine"),
                    Json::commentAfterOnSameLine);
    writer.write(sout, root);
    const Json::String result = sout.str();
    JSONTEST_ASSERT_STRING_EQUAL(expected, result);
  }
  {
    const Json::String expected("\"hello\"\n//commentAfter\n");
    Json::Value root = "hello";
    Json::OStringStream sout;
    root.setComment(Json::String("//commentAfter"), Json::commentAfter);
    writer.write(sout, root);
    const Json::String result = sout.str();
    JSONTEST_ASSERT_STRING_EQUAL(expected, result);
  }
}

// Regression (issue #2): see StyledWriterTest::embeddedNULInKey. The stream
// variant had the same strlen-based truncation.
JSONTEST_FIXTURE_LOCAL(StyledStreamWriterTest, embeddedNULInKey) {
  Json::StyledStreamWriter writer;
  Json::Value root;
  root[Json::String("a\0b", 3)] = 1;
  Json::OStringStream sout;
  writer.write(sout, root);
  const Json::String result = sout.str();
  JSONTEST_ASSERT(result.find("\"a\\u0000b\"") != Json::String::npos);
}

struct StreamWriterTest : JsonTest::TestCase {};

JSONTEST_FIXTURE_LOCAL(StreamWriterTest, writeNumericValue) {
  Json::StreamWriterBuilder writer;
  const Json::String expected("{\n"
                              "\t\"emptyValue\" : null,\n"
                              "\t\"false\" : false,\n"
                              "\t\"null\" : \"null\",\n"
                              "\t\"number\" : -6200000000000000.0,\n"
                              "\t\"real\" : 1.256,\n"
                              "\t\"uintValue\" : 17\n"
                              "}");
  Json::Value root;
  root["emptyValue"] = Json::nullValue;
  root["false"] = false;
  root["null"] = "null";
  root["number"] = -6.2e+15;
  root["real"] = 1.256;
  root["uintValue"] = Json::Value(17U);

  const Json::String result = Json::writeString(writer, root);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);
}

JSONTEST_FIXTURE_LOCAL(StreamWriterTest, writeArrays) {
  Json::StreamWriterBuilder writer;
  const Json::String expected("{\n"
                              "\t\"property1\" : \n"
                              "\t[\n"
                              "\t\t\"value1\",\n"
                              "\t\t\"value2\"\n"
                              "\t],\n"
                              "\t\"property2\" : []\n"
                              "}");

  Json::Value root;
  root["property1"][0] = "value1";
  root["property1"][1] = "value2";
  root["property2"] = Json::arrayValue;

  const Json::String result = Json::writeString(writer, root);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);
}

JSONTEST_FIXTURE_LOCAL(StreamWriterTest, writeNestedObjects) {
  Json::StreamWriterBuilder writer;
  const Json::String expected("{\n"
                              "\t\"object1\" : \n"
                              "\t{\n"
                              "\t\t\"bool\" : true,\n"
                              "\t\t\"nested\" : 123\n"
                              "\t},\n"
                              "\t\"object2\" : {}\n"
                              "}");

  Json::Value root, child;
  child["nested"] = 123;
  child["bool"] = true;
  root["object1"] = child;
  root["object2"] = Json::objectValue;

  const Json::String result = Json::writeString(writer, root);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);
}

JSONTEST_FIXTURE_LOCAL(StreamWriterTest, multiLineArray) {
  Json::StreamWriterBuilder wb;
  wb.settings_["commentStyle"] = "None";
  {
    // When wb.settings_["commentStyle"] = "None", the effect of
    // printing multiple lines will be displayed when there are
    // more than 20 array members.
    const Json::String expected("[\n\t0,"
                                "\n\t1,"
                                "\n\t2,"
                                "\n\t3,"
                                "\n\t4,"
                                "\n\t5,"
                                "\n\t6,"
                                "\n\t7,"
                                "\n\t8,"
                                "\n\t9,"
                                "\n\t10,"
                                "\n\t11,"
                                "\n\t12,"
                                "\n\t13,"
                                "\n\t14,"
                                "\n\t15,"
                                "\n\t16,"
                                "\n\t17,"
                                "\n\t18,"
                                "\n\t19,"
                                "\n\t20\n]");
    Json::Value root;
    for (Json::ArrayIndex i = 0; i < 21; i++)
      root[i] = i;
    const Json::String result = Json::writeString(wb, root);
    JSONTEST_ASSERT_STRING_EQUAL(expected, result);
  }
  {
    // Array members do not exceed 21 print effects to render a single line
    const Json::String expected("[ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 ]");
    Json::Value root;
    for (Json::ArrayIndex i = 0; i < 10; i++)
      root[i] = i;
    const Json::String result = Json::writeString(wb, root);
    JSONTEST_ASSERT_STRING_EQUAL(expected, result);
  }
}

JSONTEST_FIXTURE_LOCAL(StreamWriterTest, dropNullPlaceholders) {
  Json::StreamWriterBuilder b;
  Json::Value nullValue;
  b.settings_["dropNullPlaceholders"] = false;
  JSONTEST_ASSERT(Json::writeString(b, nullValue) == "null");
  b.settings_["dropNullPlaceholders"] = true;
  JSONTEST_ASSERT(Json::writeString(b, nullValue).empty());
}

JSONTEST_FIXTURE_LOCAL(StreamWriterTest, enableYAMLCompatibility) {
  Json::StreamWriterBuilder b;
  Json::Value root;
  root["hello"] = "world";

  b.settings_["indentation"] = "";
  JSONTEST_ASSERT(Json::writeString(b, root) == "{\"hello\":\"world\"}");

  b.settings_["enableYAMLCompatibility"] = true;
  JSONTEST_ASSERT(Json::writeString(b, root) == "{\"hello\": \"world\"}");

  b.settings_["enableYAMLCompatibility"] = false;
  JSONTEST_ASSERT(Json::writeString(b, root) == "{\"hello\":\"world\"}");
}

JSONTEST_FIXTURE_LOCAL(StreamWriterTest, indentation) {
  Json::StreamWriterBuilder b;
  Json::Value root;
  root["hello"] = "world";

  b.settings_["indentation"] = "";
  JSONTEST_ASSERT(Json::writeString(b, root) == "{\"hello\":\"world\"}");

  b.settings_["indentation"] = "\t";
  JSONTEST_ASSERT(Json::writeString(b, root) ==
                  "{\n\t\"hello\" : \"world\"\n}");
}

JSONTEST_FIXTURE_LOCAL(StreamWriterTest, writeZeroes) {
  Json::String binary("hi", 3); // include trailing 0
  JSONTEST_ASSERT_EQUAL(3, binary.length());
  Json::String expected("\"hi\\u0000\""); // unicoded zero
  Json::StreamWriterBuilder b;
  {
    Json::Value root;
    root = binary;
    JSONTEST_ASSERT_STRING_EQUAL(binary, root.asString());
    Json::String out = Json::writeString(b, root);
    JSONTEST_ASSERT_EQUAL(expected.size(), out.size());
    JSONTEST_ASSERT_STRING_EQUAL(expected, out);
  }
  {
    Json::Value root;
    root["top"] = binary;
    JSONTEST_ASSERT_STRING_EQUAL(binary, root["top"].asString());
    Json::String out = Json::writeString(b, root["top"]);
    JSONTEST_ASSERT_STRING_EQUAL(expected, out);
  }
}

JSONTEST_FIXTURE_LOCAL(StreamWriterTest, unicode) {
  // Create a Json value containing UTF-8 string with some chars that need
  // escape (tab,newline).
  Json::Value root;
  root["test"] = "\t\n\xF0\x91\xA2\xA1\x3D\xC4\xB3\xF0\x9B\x84\x9B\xEF\xBD\xA7";

  Json::StreamWriterBuilder b;

  // Default settings - should be unicode escaped.
  JSONTEST_ASSERT(Json::writeString(b, root) ==
                  "{\n\t\"test\" : "
                  "\"\\t\\n\\ud806\\udca1=\\u0133\\ud82c\\udd1b\\uff67\"\n}");

  b.settings_["emitUTF8"] = true;

  // Should not be unicode escaped.
  JSONTEST_ASSERT(
      Json::writeString(b, root) ==
      "{\n\t\"test\" : "
      "\"\\t\\n\xF0\x91\xA2\xA1=\xC4\xB3\xF0\x9B\x84\x9B\xEF\xBD\xA7\"\n}");

  b.settings_["emitUTF8"] = false;

  // Should be unicode escaped.
  JSONTEST_ASSERT(Json::writeString(b, root) ==
                  "{\n\t\"test\" : "
                  "\"\\t\\n\\ud806\\udca1=\\u0133\\ud82c\\udd1b\\uff67\"\n}");
}

// Regression test for upstream #1178: C0 control characters must be escaped
// even when emitUTF8 is on. Before the fix they were emitted raw, producing
// invalid JSON that jsoncpp itself could not read back.
// How the writers escape each C0 control character (U+0000..U+001F).
static const char* const kControlCharEscapes[] = {
    "\\u0000", "\\u0001", "\\u0002", "\\u0003", "\\u0004", "\\u0005", "\\u0006",
    "\\u0007", "\\b",     "\\t",     "\\n",     "\\u000b", "\\f",     "\\r",
    "\\u000e", "\\u000f", "\\u0010", "\\u0011", "\\u0012", "\\u0013", "\\u0014",
    "\\u0015", "\\u0016", "\\u0017", "\\u0018", "\\u0019", "\\u001a", "\\u001b",
    "\\u001c", "\\u001d", "\\u001e", "\\u001f"};

JSONTEST_FIXTURE_LOCAL(StreamWriterTest, escapeControlCharactersWithUTF8) {
  Json::StreamWriterBuilder b;
  b.settings_["emitUTF8"] = true;
  Json::CharReaderBuilder rb;
  CharReaderPtr cr(rb.newCharReader());
  for (unsigned i = 0; i < 0x20; ++i) {
    Json::Value root;
    root["test"] = Json::String(1, static_cast<char>(i));
    const Json::String expected =
        Json::String("{\n\t\"test\" : \"") + kControlCharEscapes[i] + "\"\n}";
    const Json::String written = Json::writeString(b, root);
    JSONTEST_ASSERT_STRING_EQUAL(expected, written);
    // The output must round-trip through jsoncpp's own reader.
    Json::Value back;
    Json::String errs;
    JSONTEST_ASSERT(cr->parse(written.data(), written.data() + written.size(),
                              &back, &errs));
    JSONTEST_ASSERT_EQUAL(1u, back["test"].asString().size());
  }
  delete cr;
  // A printable byte is still emitted raw in UTF-8 mode.
  Json::Value root;
  root["test"] = "A";
  JSONTEST_ASSERT_STRING_EQUAL("{\n\t\"test\" : \"A\"\n}",
                               Json::writeString(b, root));
}
#if JSONCPP_CXX_STD_11
struct ReaderTest : JsonTest::TestCase {
  void setStrictMode() {
    reader = std::unique_ptr<Json::Reader>(
        new Json::Reader(Json::Features{}.strictMode()));
  }

  void setFeatures(Json::Features& features) {
    reader = std::unique_ptr<Json::Reader>(new Json::Reader(features));
  }

  void checkStructuredErrors(
      const std::vector<Json::Reader::StructuredError>& actual,
      const std::vector<Json::Reader::StructuredError>& expected) {
    JSONTEST_ASSERT_EQUAL(expected.size(), actual.size());
    for (size_t i = 0; i < actual.size(); ++i) {
      const auto& a = actual[i];
      const auto& e = expected[i];
      JSONTEST_ASSERT_EQUAL(e.offset_start, a.offset_start) << i;
      JSONTEST_ASSERT_EQUAL(e.offset_limit, a.offset_limit) << i;
      JSONTEST_ASSERT_EQUAL(e.message, a.message) << i;
    }
  }

  template <typename Input> void checkParse(Input&& input) {
    JSONTEST_ASSERT(reader->parse(input, root));
  }

  template <typename Input>
  void
  checkParse(Input&& input,
             const std::vector<Json::Reader::StructuredError>& structured) {
    JSONTEST_ASSERT(!reader->parse(input, root));
    checkStructuredErrors(reader->getStructuredErrors(), structured);
  }

  template <typename Input>
  void checkParse(Input&& input,
                  const std::vector<Json::Reader::StructuredError>& structured,
                  const Json::String& formatted) {
    checkParse(input, structured);
    JSONTEST_ASSERT_EQUAL(formatted, reader->getFormattedErrorMessages());
  }

  std::unique_ptr<Json::Reader> reader{new Json::Reader()};
  Json::Value root;
};

JSONTEST_FIXTURE_LOCAL(ReaderTest, parseWithNoErrors) {
  checkParse("{ \"property\" : \"value\" }");
}

JSONTEST_FIXTURE_LOCAL(ReaderTest, parseObject) {
  checkParse("{\"property\"}",
             {{11, 12, "Missing ':' after object member name"}},
             "* Line 1, Column 12\n  Missing ':' after object member name\n");
  checkParse(
      "{\"property\" : \"value\" ",
      {{22, 22, "Missing ',' or '}' in object declaration"}},
      "* Line 1, Column 23\n  Missing ',' or '}' in object declaration\n");
  checkParse("{\"property\" : \"value\", ",
             {{23, 23, "Missing '}' or object member name"}},
             "* Line 1, Column 24\n  Missing '}' or object member name\n");
}

JSONTEST_FIXTURE_LOCAL(ReaderTest, parseArray) {
  checkParse(
      "[ \"value\" ", {{10, 10, "Missing ',' or ']' in array declaration"}},
      "* Line 1, Column 11\n  Missing ',' or ']' in array declaration\n");
  checkParse(
      "[ \"value1\" \"value2\" ] ",
      {{11, 19, "Missing ',' or ']' in array declaration"}},
      "* Line 1, Column 12\n  Missing ',' or ']' in array declaration\n");
}

JSONTEST_FIXTURE_LOCAL(ReaderTest, parseString) {
  checkParse("[ \"\u8a2a\" ]");
  checkParse(
      "[ \"\\ud801\" ]",
      {{2, 10,
        "additional six characters expected to parse unicode surrogate "
        "pair."}},
      "* Line 1, Column 3\n"
      "  additional six characters expected to parse unicode surrogate pair.\n"
      "See Line 1, Column 10 for detail.\n");
  checkParse("[ \"\\ud801\\d1234\" ]",
             {{2, 16,
               "expecting another \\u token to begin the "
               "second half of a unicode surrogate pair"}},
             "* Line 1, Column 3\n"
             "  expecting another \\u token to begin the "
             "second half of a unicode surrogate pair\n"
             "See Line 1, Column 12 for detail.\n");
  checkParse("[ \"\\ua3t@\" ]",
             {{2, 10,
               "Bad unicode escape sequence in string: "
               "hexadecimal digit expected."}},
             "* Line 1, Column 3\n"
             "  Bad unicode escape sequence in string: "
             "hexadecimal digit expected.\n"
             "See Line 1, Column 9 for detail.\n");
  checkParse(
      "[ \"\\ua3t\" ]",
      {{2, 9, "Bad unicode escape sequence in string: four digits expected."}},
      "* Line 1, Column 3\n"
      "  Bad unicode escape sequence in string: four digits expected.\n"
      "See Line 1, Column 6 for detail.\n");
}

JSONTEST_FIXTURE_LOCAL(ReaderTest, parseComment) {
  checkParse(
      "{ /*commentBeforeValue*/ \"property\" : \"value\" }//commentAfterValue"
      "\n");
  checkParse(" true //comment1\n//comment2\r//comment3\r\n");
}

JSONTEST_FIXTURE_LOCAL(ReaderTest, streamParseWithNoErrors) {
  std::string styled = "{ \"property\" : \"value\" }";
  std::istringstream iss(styled);
  checkParse(iss);
}

JSONTEST_FIXTURE_LOCAL(ReaderTest, parseWithNoErrorsTestingOffsets) {
  checkParse("{"
             " \"property\" : [\"value\", \"value2\"],"
             " \"obj\" : { \"nested\" : -6.2e+15, \"bool\" : true},"
             " \"null\" : null,"
             " \"false\" : false"
             "}");
  auto checkOffsets = [&](const Json::Value& v, int start, int limit) {
    JSONTEST_ASSERT_EQUAL(start, v.getOffsetStart());
    JSONTEST_ASSERT_EQUAL(limit, v.getOffsetLimit());
  };
  checkOffsets(root, 0, 114);
  checkOffsets(root["property"], 15, 34);
  checkOffsets(root["property"][0], 16, 23);
  checkOffsets(root["property"][1], 25, 33);
  checkOffsets(root["obj"], 44, 81);
  checkOffsets(root["obj"]["nested"], 57, 65);
  checkOffsets(root["obj"]["bool"], 76, 80);
  checkOffsets(root["null"], 92, 96);
  checkOffsets(root["false"], 108, 113);
}

JSONTEST_FIXTURE_LOCAL(ReaderTest, parseWithOneError) {
  checkParse("{ \"property\" :: \"value\" }",
             {{14, 15, "Syntax error: value, object or array expected."}},
             "* Line 1, Column 15\n  Syntax error: value, object or array "
             "expected.\n");
  checkParse("s", {{0, 1, "Syntax error: value, object or array expected."}},
             "* Line 1, Column 1\n  Syntax error: value, object or array "
             "expected.\n");
}

JSONTEST_FIXTURE_LOCAL(ReaderTest, parseSpecialFloat) {
  checkParse("{ \"a\" : Infi }",
             {{8, 9, "Syntax error: value, object or array expected."}},
             "* Line 1, Column 9\n  Syntax error: value, object or array "
             "expected.\n");
  checkParse("{ \"a\" : Infiniaa }",
             {{8, 9, "Syntax error: value, object or array expected."}},
             "* Line 1, Column 9\n  Syntax error: value, object or array "
             "expected.\n");
}

JSONTEST_FIXTURE_LOCAL(ReaderTest, strictModeParseNumber) {
  setStrictMode();
  checkParse(
      "123",
      {{0, 3,
        "A valid JSON document must be either an array or an object value."}},
      "* Line 1, Column 1\n"
      "  A valid JSON document must be either an array or an object value.\n");
}

JSONTEST_FIXTURE_LOCAL(ReaderTest, parseChineseWithOneError) {
  checkParse("{ \"pr"
             "\xE4\xBD\x90\xE8\x97\xA4" // U+4F50 U+85E4, "Sato"
             "erty\" :: \"value\" }",
             {{18, 19, "Syntax error: value, object or array expected."}},
             "* Line 1, Column 19\n  Syntax error: value, object or array "
             "expected.\n");
}

JSONTEST_FIXTURE_LOCAL(ReaderTest, parseWithDetailError) {
  checkParse("{ \"property\" : \"v\\alue\" }",
             {{15, 23, "Bad escape sequence in string"}},
             "* Line 1, Column 16\n"
             "  Bad escape sequence in string\n"
             "See Line 1, Column 20 for detail.\n");
}

JSONTEST_FIXTURE_LOCAL(ReaderTest, pushErrorTest) {
  checkParse("{ \"AUTHOR\" : 123 }");
  if (!root["AUTHOR"].isString()) {
    JSONTEST_ASSERT(
        reader->pushError(root["AUTHOR"], "AUTHOR must be a string"));
  }
  JSONTEST_ASSERT_STRING_EQUAL(reader->getFormattedErrorMessages(),
                               "* Line 1, Column 14\n"
                               "  AUTHOR must be a string\n");

  checkParse("{ \"AUTHOR\" : 123 }");
  if (!root["AUTHOR"].isString()) {
    JSONTEST_ASSERT(reader->pushError(root["AUTHOR"], "AUTHOR must be a string",
                                      root["AUTHOR"]));
  }
  JSONTEST_ASSERT_STRING_EQUAL(reader->getFormattedErrorMessages(),
                               "* Line 1, Column 14\n"
                               "  AUTHOR must be a string\n"
                               "See Line 1, Column 14 for detail.\n");
}

JSONTEST_FIXTURE_LOCAL(ReaderTest, allowNumericKeysTest) {
  Json::Features features;
  features.allowNumericKeys_ = true;
  setFeatures(features);
  checkParse("{ 123 : \"abc\" }");
}
#endif // JSONCPP_CXX_STD_11

// Reader::parse(std::istream&) is plain C++03; its regression test must run
// on every compiler gate, so it lives outside the C++11-only ReaderTest
// fixture (which holds a std::unique_ptr member).
struct ReaderStreamTest : JsonTest::TestCase {};

// Regression test for Reader::parse(std::istream&) (upstream #1288, #1665):
// 0xFF inside a string must not end the document, and error messages must
// stay valid after parse() returns. See the comment on Reader::parse(istream).
JSONTEST_FIXTURE_LOCAL(ReaderStreamTest, parseStreamWithFFByte) {
  Json::Reader reader;
  // 0xFF after a complete value: trailing bytes are still ignored.
  {
    std::string doc = "[1]";
    doc += static_cast<char>(0xFF);
    doc += " garbage";
    std::istringstream iss(doc);
    Json::Value root;
    JSONTEST_ASSERT(reader.parse(iss, root));
    JSONTEST_ASSERT(root.isArray());
    JSONTEST_ASSERT_EQUAL(Json::Value(1), root[0]);
  }
  // 0xFF inside a string is no longer a delimiter: the whole document is read
  // and the raw byte is kept. Error messages must also remain readable after
  // parse() returns (they used to walk a dangling begin_/end_).
  {
    std::string doc = "[\"a";
    doc += static_cast<char>(0xFF);
    doc += "b\"]";
    std::istringstream iss(doc);
    Json::Value root;
    JSONTEST_ASSERT(reader.parse(iss, root));
    JSONTEST_ASSERT_STRING_EQUAL(doc.substr(2, 3), root[0].asString());
  }
  {
    // Malformed document, then format errors after parse() has returned.
    std::string doc = "[1, 2, ";
    std::istringstream iss(doc);
    Json::Value root;
    JSONTEST_ASSERT(!reader.parse(iss, root));
    JSONTEST_ASSERT(reader.getFormattedErrorMessages().find("Line 1") !=
                    Json::String::npos);
  }
}

struct CharReaderTest : JsonTest::TestCase {};

JSONTEST_FIXTURE_LOCAL(CharReaderTest, parseWithNoErrors) {
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::String errs;
  Json::Value root;
  char const doc[] = "{ \"property\" : \"value\" }";
  bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
  JSONTEST_ASSERT(ok);
  JSONTEST_ASSERT(errs.empty());
  delete reader;
}

JSONTEST_FIXTURE_LOCAL(CharReaderTest, parseWithNoErrorsTestingOffsets) {
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::String errs;
  Json::Value root;
  // "+123" used to be accepted here; a leading '+' is not JSON and is now
  // rejected (see parseNumberRejectsNonJsonGrammar).
  char const doc[] = "{ \"property\" : [\"value\", \"value2\"], \"obj\" : "
                     "{ \"nested\" : -6.2e+15, \"num\" : 123, \"bool\" : "
                     "true}, \"null\" : null, \"false\" : false }";
  bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
  JSONTEST_ASSERT(ok);
  JSONTEST_ASSERT(errs.empty());
  delete reader;
}

JSONTEST_FIXTURE_LOCAL(CharReaderTest, parseNumber) {
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::String errs;
  Json::Value root;
  {
    // if intvalue > threshold, treat the number as a double.
    // 21 digits
    char const doc[] = "[111111111111111111111]";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT(errs.empty());
    JSONTEST_ASSERT_EQUAL(1.1111111111111111e+020, root[0]);
  }
  delete reader;
}

JSONTEST_FIXTURE_LOCAL(CharReaderTest, parseString) {
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;
  {
    char const doc[] = "[\"\"]";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT(errs.empty());
    JSONTEST_ASSERT_EQUAL("", root[0]);
  }
  {
    char const doc[] = "[\"\\u8A2a\"]";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT(errs.empty());
    // Explicit UTF-8 bytes: a narrow \u escape would be converted to the
    // execution character set on MSVC without /utf-8 (VS2005 has none), and
    // u8 literals change to char8_t in C++20.
    JSONTEST_ASSERT_EQUAL("\xE8\xA8\xAA", root[0].asString()); // U+8A2A
  }
  {
    char const doc[] = "[ \"\\uD801\" ]";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok);
    JSONTEST_ASSERT(errs == "* Line 1, Column 3\n"
                            "  additional six characters expected to "
                            "parse unicode surrogate pair.\n"
                            "See Line 1, Column 10 for detail.\n");
  }
  {
    char const doc[] = "[ \"\\uD801\\d1234\" ]";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok);
    JSONTEST_ASSERT(errs == "* Line 1, Column 3\n"
                            "  expecting another \\u token to begin the "
                            "second half of a unicode surrogate pair\n"
                            "See Line 1, Column 12 for detail.\n");
  }
  {
    char const doc[] = "[ \"\\ua3t@\" ]";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok);
    JSONTEST_ASSERT(errs == "* Line 1, Column 3\n"
                            "  Bad unicode escape sequence in string: "
                            "hexadecimal digit expected.\n"
                            "See Line 1, Column 9 for detail.\n");
  }
  {
    char const doc[] = "[ \"\\ua3t\" ]";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok);
    JSONTEST_ASSERT(
        errs ==
        "* Line 1, Column 3\n"
        "  Bad unicode escape sequence in string: four digits expected.\n"
        "See Line 1, Column 6 for detail.\n");
  }
  delete reader;
  {
    b.settings_["allowSingleQuotes"] = true;
    CharReaderPtr charReader(b.newCharReader());
    char const doc[] = "{'a': 'x\\ty', \"b\":'x\\\\y'}";
    bool ok = charReader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT_STRING_EQUAL("", errs);
    JSONTEST_ASSERT_EQUAL(2u, root.size());
    JSONTEST_ASSERT_STRING_EQUAL("x\ty", root["a"].asString());
    JSONTEST_ASSERT_STRING_EQUAL("x\\y", root["b"].asString());
    delete charReader;
  }
}

JSONTEST_FIXTURE_LOCAL(CharReaderTest, parseComment) {
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;
  {
    char const doc[] = "//comment1\n { //comment2\n \"property\" :"
                       " \"value\" //comment3\n } //comment4\n";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT(errs.empty());
    JSONTEST_ASSERT_EQUAL("value", root["property"]);
  }
  {
    char const doc[] = "{ \"property\" //comment\n : \"value\" }";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok);
    JSONTEST_ASSERT(errs == "* Line 1, Column 14\n"
                            "  Missing ':' after object member name\n");
  }
  {
    char const doc[] = "//comment1\n [ //comment2\n \"value\" //comment3\n,"
                       " //comment4\n true //comment5\n ] //comment6\n";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT(errs.empty());
    JSONTEST_ASSERT_EQUAL("value", root[0]);
    JSONTEST_ASSERT_EQUAL(true, root[1]);
  }
  delete reader;
}

JSONTEST_FIXTURE_LOCAL(CharReaderTest, parseObjectWithErrors) {
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;
  {
    char const doc[] = "{ \"property\" : \"value\" ";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok);
    JSONTEST_ASSERT(errs == "* Line 1, Column 24\n"
                            "  Missing ',' or '}' in object declaration\n");
    JSONTEST_ASSERT_EQUAL("value", root["property"]);
  }
  {
    char const doc[] = "{ \"property\" : \"value\" ,";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok);
    JSONTEST_ASSERT(errs == "* Line 1, Column 25\n"
                            "  Missing '}' or object member name\n");
    JSONTEST_ASSERT_EQUAL("value", root["property"]);
  }
  delete reader;
}

JSONTEST_FIXTURE_LOCAL(CharReaderTest, parseArrayWithErrors) {
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;
  {
    char const doc[] = "[ \"value\" ";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok);
    JSONTEST_ASSERT(errs == "* Line 1, Column 11\n"
                            "  Missing ',' or ']' in array declaration\n");
    JSONTEST_ASSERT_EQUAL("value", root[0]);
  }
  {
    char const doc[] = "[ \"value1\" \"value2\" ]";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok);
    JSONTEST_ASSERT(errs == "* Line 1, Column 12\n"
                            "  Missing ',' or ']' in array declaration\n");
    JSONTEST_ASSERT_EQUAL("value1", root[0]);
  }
  delete reader;
}

JSONTEST_FIXTURE_LOCAL(CharReaderTest, parseWithOneError) {
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::String errs;
  Json::Value root;
  char const doc[] = "{ \"property\" :: \"value\" }";
  bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
  JSONTEST_ASSERT(!ok);
  JSONTEST_ASSERT(errs ==
                  "* Line 1, Column 15\n  Syntax error: value, object or array "
                  "expected.\n");
  delete reader;
}

// Regression test for upstream #1500: trailing commas and comments are both
// allowed by default, so they must compose -- a comment between a trailing
// comma and the closing ']' must not turn a valid document into a parse
// error. (Objects already handled this; arrays did not.)
// Note: this test relies on this fork's defaults allowComments=true and
// allowTrailingCommas=true; upstream defaults allowTrailingCommas to
// false.
JSONTEST_FIXTURE_LOCAL(CharReaderTest, parseTrailingCommaWithComment) {
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;

  static const char* const docs[] = {
      "[1,2,\n// trailing\n]",     // line comment after trailing comma
      "[1,2,/* trailing */]",      // block comment after trailing comma
      "[{},\n// trailing\n]",      // trailing comma after a nested value
      "[\n// only a comment\n]",   // empty array containing a comment
      "{\"a\":1,\n// trailing\n}", // object form (guard the existing case)
  };
  for (unsigned d = 0; d < sizeof(docs) / sizeof(docs[0]); ++d) {
    const char* doc = docs[d];
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT(errs.empty());
  }

  // A comment before a real (non-closing) element is still attached to it.
  {
    char const doc[] = "[1,\n// before two\n2]";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT_EQUAL(2u, root.size());
    JSONTEST_ASSERT_EQUAL(2, root[1]);
    JSONTEST_ASSERT(root[1].hasComment(Json::commentBefore));
  }
  delete reader;
}

// Regression test for upstream #1502 (two halves).
//  (a) allowComments == false must reject comments everywhere, not only in the
//      positions whose parser path happened to check the flag.
//  (b) a comment must never be mistaken for a missing comma: a comment
//      followed by another token inside an object is an error.
JSONTEST_FIXTURE_LOCAL(CharReaderTest, strictModeRejectsComments) {
  Json::CharReaderBuilder b;
  b.settings_["allowComments"] = false;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;
  static const char* const docs[] = {
      "{\n  \"a\": \"aaa\",\n  \"b\": \"bbb\" // c\n}",
      "{\n  \"a\": \"aaa\", // c\n  \"b\": \"bbb\"\n}",
      "{\n  \"array\": [1, 2, 3 /* c */]\n}",
      "[1, /* c */ 2]",
      "[1 /* c */, 2]",
      "[1, 2 /* c */]",
      "/* c */ [1]",
      "[1, 2, /* c */]",
  };
  for (unsigned d = 0; d < sizeof(docs) / sizeof(docs[0]); ++d) {
    const char* doc = docs[d];
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok) << "doc #" << d << " must be rejected in strict mode";
    JSONTEST_ASSERT(!errs.empty());
  }
  delete reader;

  // In this test allowComments is false, so a comment after the root value
  // comes back as a token and is reported only when failIfExtra is also
  // set. (When comments are allowed, readTokenSkippingComments swallows it
  // and failIfExtra never fires -- upstream behaves the same way.)
  b.settings_["failIfExtra"] = true;
  CharReaderPtr strictTail(b.newCharReader());
  char const tailDoc[] = "[1] /* c */";
  JSONTEST_ASSERT(!strictTail->parse(tailDoc, tailDoc + std::strlen(tailDoc),
                                     &root, &errs));
  delete strictTail;
}

JSONTEST_FIXTURE_LOCAL(CharReaderTest, commentIsNotAComma) {
  // Comments are allowed here; the document is still missing a ',' between
  // the two members and fails either way. Kept as a guard for the
  // comment-skipping refactor: the comment must be skipped, and the '{'
  // after it must be reported as "Missing ',' or '}'" instead of being
  // silently consumed.
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;
  char const doc[] = "{\"one\": 1 /* } */ { \"two\" : 2 }";
  JSONTEST_ASSERT(!reader->parse(doc, doc + std::strlen(doc), &root, &errs));
  JSONTEST_ASSERT(errs.find("Missing ',' or '}'") != Json::String::npos);
  delete reader;
}

// Local fix (not in upstream): the token text must follow the RFC 8259
// number grammar before any conversion. iostream extraction accepted
// "+5", "-.5" and "1.", and a bare "-" decoded to integer 0.
JSONTEST_FIXTURE_LOCAL(CharReaderTest, parseNumberRejectsNonJsonGrammar) {
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;
  // "[.5]" is rejected by the tokenizer already ("value ... expected"), so
  // it is not listed here; these all reach decodeNumber.
  static const char* const bad[] = {
      "[-]",   "[+5]",  "[-.5]",    "[1.]",        "[1e]",      "[1e+]",
      "[--1]", "[-+1]", "[1 ,-.5]", "{\"a\": 1.}", "{\"a\": -}"};
  for (unsigned d = 0; d < sizeof(bad) / sizeof(bad[0]); ++d) {
    const char* doc = bad[d];
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok) << "doc #" << d << " must be rejected";
    JSONTEST_ASSERT(errs.find("is not a number") != Json::String::npos);
  }
  static const char* const good[] = {
      "[0]",       "[-0]",
      "[1]",       "[-1]",
      "[1.5]",     "[-1.5]",
      "[1e5]",     "[1E+10]",
      "[-1.5e-3]", "[123456789012345678901234567890]",
      "[0.0]",     "[1e0]"};
  for (unsigned d = 0; d < sizeof(good) / sizeof(good[0]); ++d) {
    const char* doc = good[d];
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok) << "doc #" << d << " must be accepted";
    JSONTEST_ASSERT(root.isArray());
    JSONTEST_ASSERT(root[0].isNumeric());
  }
  delete reader;
}

// Local fix (not in upstream): the second half of a surrogate pair must be a
// low surrogate, and a lone low surrogate is an error. Both used to be
// accepted and emitted as invalid UTF-8.
JSONTEST_FIXTURE_LOCAL(CharReaderTest, parseStringRejectsBadSurrogates) {
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;
  static const char* const bad[] = {
      "[\"\\uD800\\u0041\"]", // high surrogate followed by a non-low escape
      "[\"\\uD800\\uD800\"]", // high surrogate followed by another high one
      "[\"\\uDC00\"]",        // lone low surrogate
      "[\"a\\uDBFFb\"]",      // lone high surrogate (no pair)
  };
  for (unsigned d = 0; d < sizeof(bad) / sizeof(bad[0]); ++d) {
    const char* doc = bad[d];
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok) << "doc #" << d << " must be rejected";
    JSONTEST_ASSERT(errs.find("surrogate") != Json::String::npos);
  }
  // A well-formed pair still decodes to the supplementary code point
  // (U+10000 = F0 90 80 80 in UTF-8).
  char const doc[] = "[\"\\uD800\\uDC00\"]";
  JSONTEST_ASSERT(reader->parse(doc, doc + std::strlen(doc), &root, &errs));
  JSONTEST_ASSERT_STRING_EQUAL("\xF0\x90\x80\x80", root[0].asString());
  delete reader;
}

JSONTEST_FIXTURE_LOCAL(CharReaderTest, parseChineseWithOneError) {
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::String errs;
  Json::Value root;
  char const doc[] = "{ \"pr佐藤erty\" :: \"value\" }";
  bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
  JSONTEST_ASSERT(!ok);
  JSONTEST_ASSERT(errs ==
                  "* Line 1, Column 19\n  Syntax error: value, object or array "
                  "expected.\n");
  delete reader;
}

JSONTEST_FIXTURE_LOCAL(CharReaderTest, parseWithDetailError) {
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::String errs;
  Json::Value root;
  char const doc[] = "{ \"property\" : \"v\\alue\" }";
  bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
  JSONTEST_ASSERT(!ok);
  JSONTEST_ASSERT(errs ==
                  "* Line 1, Column 16\n  Bad escape sequence in string\nSee "
                  "Line 1, Column 20 for detail.\n");
  delete reader;
}

JSONTEST_FIXTURE_LOCAL(CharReaderTest, parseWithStackLimit) {
  Json::CharReaderBuilder b;
  Json::Value root;
  char const doc[] = "{ \"property\" : \"value\" }";
  {
    b.settings_["stackLimit"] = 2;
    CharReaderPtr reader(b.newCharReader());
    Json::String errs;
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT(errs.empty());
    JSONTEST_ASSERT_EQUAL("value", root["property"]);
    delete reader;
  }
  {
    b.settings_["stackLimit"] = 1;
    CharReaderPtr reader(b.newCharReader());
    Json::String errs;
#if JSON_USE_EXCEPTION
    JSONTEST_ASSERT_THROWS(
        reader->parse(doc, doc + std::strlen(doc), &root, &errs));
#else
    JSONTEST_ASSERT(!reader->parse(doc, doc + std::strlen(doc), &root, &errs));
    JSONTEST_ASSERT(errs.find("Exceeded stackLimit in readValue().") !=
                    Json::String::npos);
#endif
    delete reader;
  }
}

JSONTEST_FIXTURE_LOCAL(CharReaderTest, testOperator) {
  const std::string styled = "{ \"property\" : \"value\" }";
  std::istringstream iss(styled);
  Json::Value root;
  iss >> root;
  JSONTEST_ASSERT_EQUAL("value", root["property"]);
}

struct CharReaderStrictModeTest : JsonTest::TestCase {};

JSONTEST_FIXTURE_LOCAL(CharReaderStrictModeTest, dupKeys) {
  Json::CharReaderBuilder b;
  Json::Value root;
  char const doc[] =
      "{ \"property\" : \"value\", \"key\" : \"val1\", \"key\" : \"val2\" }";
  {
    b.strictMode(&b.settings_);
    CharReaderPtr reader(b.newCharReader());
    Json::String errs;
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok);
    JSONTEST_ASSERT_STRING_EQUAL("* Line 1, Column 41\n"
                                 "  Duplicate key: 'key'\n",
                                 errs);
    JSONTEST_ASSERT_EQUAL("val1", root["key"]); // so far
    delete reader;
  }
}
struct CharReaderFailIfExtraTest : JsonTest::TestCase {};

JSONTEST_FIXTURE_LOCAL(CharReaderFailIfExtraTest, issue164) {
  // This is interpreted as a string value followed by a colon.
  Json::CharReaderBuilder b;
  Json::Value root;
  char const doc[] = " \"property\" : \"value\" }";
  {
    b.settings_["failIfExtra"] = false;
    CharReaderPtr reader(b.newCharReader());
    Json::String errs;
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT(errs.empty());
    JSONTEST_ASSERT_EQUAL("property", root);
    delete reader;
  }
  {
    b.settings_["failIfExtra"] = true;
    CharReaderPtr reader(b.newCharReader());
    Json::String errs;
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok);
    JSONTEST_ASSERT_STRING_EQUAL("* Line 1, Column 13\n"
                                 "  Extra non-whitespace after JSON value.\n",
                                 errs);
    JSONTEST_ASSERT_EQUAL("property", root);
    delete reader;
  }
  {
    b.strictMode(&b.settings_);
    CharReaderPtr reader(b.newCharReader());
    Json::String errs;
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok);
    JSONTEST_ASSERT_STRING_EQUAL("* Line 1, Column 13\n"
                                 "  Extra non-whitespace after JSON value.\n",
                                 errs);
    JSONTEST_ASSERT_EQUAL("property", root);
    delete reader;
  }
  {
    b.strictMode(&b.settings_);
    b.settings_["failIfExtra"] = false;
    CharReaderPtr reader(b.newCharReader());
    Json::String errs;
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok);
    JSONTEST_ASSERT_STRING_EQUAL(
        "* Line 1, Column 1\n"
        "  A valid JSON document must be either an array or an object value.\n",
        errs);
    JSONTEST_ASSERT_EQUAL("property", root);
    delete reader;
  }
}

JSONTEST_FIXTURE_LOCAL(CharReaderFailIfExtraTest, issue107) {
  // This is interpreted as an int value followed by a colon.
  Json::CharReaderBuilder b;
  Json::Value root;
  char const doc[] = "1:2:3";
  b.settings_["failIfExtra"] = true;
  CharReaderPtr reader(b.newCharReader());
  Json::String errs;
  bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
  JSONTEST_ASSERT(!ok);
  JSONTEST_ASSERT_STRING_EQUAL("* Line 1, Column 2\n"
                               "  Extra non-whitespace after JSON value.\n",
                               errs);
  JSONTEST_ASSERT_EQUAL(1, root.asInt());
  delete reader;
}
JSONTEST_FIXTURE_LOCAL(CharReaderFailIfExtraTest, commentAfterObject) {
  Json::CharReaderBuilder b;
  Json::Value root;
  {
    char const doc[] = "{ \"property\" : \"value\" } //trailing\n//comment\n";
    b.settings_["failIfExtra"] = true;
    CharReaderPtr reader(b.newCharReader());
    Json::String errs;
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT_STRING_EQUAL("", errs);
    JSONTEST_ASSERT_EQUAL("value", root["property"]);
    delete reader;
  }
}
JSONTEST_FIXTURE_LOCAL(CharReaderFailIfExtraTest, commentAfterArray) {
  Json::CharReaderBuilder b;
  Json::Value root;
  char const doc[] = "[ \"property\" , \"value\" ] //trailing\n//comment\n";
  b.settings_["failIfExtra"] = true;
  CharReaderPtr reader(b.newCharReader());
  Json::String errs;
  bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
  JSONTEST_ASSERT(ok);
  JSONTEST_ASSERT_STRING_EQUAL("", errs);
  JSONTEST_ASSERT_EQUAL("value", root[1u]);
  delete reader;
}
JSONTEST_FIXTURE_LOCAL(CharReaderFailIfExtraTest, commentAfterBool) {
  Json::CharReaderBuilder b;
  Json::Value root;
  char const doc[] = " true /*trailing\ncomment*/";
  b.settings_["failIfExtra"] = true;
  CharReaderPtr reader(b.newCharReader());
  Json::String errs;
  bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
  JSONTEST_ASSERT(ok);
  JSONTEST_ASSERT_STRING_EQUAL("", errs);
  JSONTEST_ASSERT_EQUAL(true, root.asBool());
  delete reader;
}

JSONTEST_FIXTURE_LOCAL(CharReaderFailIfExtraTest, parseComment) {
  Json::CharReaderBuilder b;
  b.settings_["failIfExtra"] = true;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;
  {
    char const doc[] = " true //comment1\n//comment2\r//comment3\r\n";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT_STRING_EQUAL("", errs);
    JSONTEST_ASSERT_EQUAL(true, root.asBool());
  }
  {
    char const doc[] = " true //com\rment";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok);
    JSONTEST_ASSERT_STRING_EQUAL("* Line 2, Column 1\n"
                                 "  Extra non-whitespace after JSON value.\n",
                                 errs);
    JSONTEST_ASSERT_EQUAL(true, root.asBool());
  }
  {
    char const doc[] = " true //com\nment";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok);
    JSONTEST_ASSERT_STRING_EQUAL("* Line 2, Column 1\n"
                                 "  Extra non-whitespace after JSON value.\n",
                                 errs);
    JSONTEST_ASSERT_EQUAL(true, root.asBool());
  }
  delete reader;
}
#if JSONCPP_CXX_STD_11
struct CharReaderAllowDropNullTest : JsonTest::TestCase {
  typedef Json::Value Value;
  typedef std::function<void(const Value&)> ValueCheck;

  Value nullValue = Value{Json::nullValue};
  Value emptyArray = Value{Json::arrayValue};

  ValueCheck checkEq(const Value& v) {
    return [=](const Value& root) { JSONTEST_ASSERT_EQUAL(root, v); };
  }

  ValueCheck objGetAnd(Json::String idx, ValueCheck f) {
    return [=](const Value& root) { f(root.get(idx, true)); };
  }

  ValueCheck arrGetAnd(int idx, ValueCheck f) {
    return [=](const Value& root) { f(root[idx]); };
  }
};

JSONTEST_FIXTURE_LOCAL(CharReaderAllowDropNullTest, issue178) {
  struct TestSpec {
    int line;
    std::string doc;
    size_t rootSize;
    ValueCheck onRoot;
  };
  const TestSpec specs[] = {
      {__LINE__, "{\"a\":,\"b\":true}", 2, objGetAnd("a", checkEq(nullValue))},
      {__LINE__, "{\"a\":,\"b\":true}", 2, objGetAnd("a", checkEq(nullValue))},
      {__LINE__, "{\"a\":}", 1, objGetAnd("a", checkEq(nullValue))},
      {__LINE__, "[]", 0, checkEq(emptyArray)},
      {__LINE__, "[null]", 1, JSONCPP_NULL},
      {__LINE__, "[,]", 2, JSONCPP_NULL},
      {__LINE__, "[,,,]", 4, JSONCPP_NULL},
      {__LINE__, "[null,]", 2, JSONCPP_NULL},
      {__LINE__, "[,null]", 2, JSONCPP_NULL},
      {__LINE__, "[,,]", 3, JSONCPP_NULL},
      {__LINE__, "[null,,]", 3, JSONCPP_NULL},
      {__LINE__, "[,null,]", 3, JSONCPP_NULL},
      {__LINE__, "[,,null]", 3, JSONCPP_NULL},
      {__LINE__, "[[],,,]", 4, arrGetAnd(0, checkEq(emptyArray))},
      {__LINE__, "[,[],,]", 4, arrGetAnd(1, checkEq(emptyArray))},
      {__LINE__, "[,,,[]]", 4, arrGetAnd(3, checkEq(emptyArray))},
  };
  for (const auto& spec : specs) {
    Json::CharReaderBuilder b;
    b.settings_["allowDroppedNullPlaceholders"] = true;
    std::unique_ptr<Json::CharReader> reader(b.newCharReader());

    Json::Value root;
    Json::String errs;
    bool ok = reader->parse(spec.doc.data(), spec.doc.data() + spec.doc.size(),
                            &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT_STRING_EQUAL(errs, "");
    if (spec.onRoot) {
      spec.onRoot(root);
    }
  }
}
#endif // JSONCPP_CXX_STD_11
struct CharReaderAllowNumericKeysTest : JsonTest::TestCase {};

JSONTEST_FIXTURE_LOCAL(CharReaderAllowNumericKeysTest, allowNumericKeys) {
  Json::CharReaderBuilder b;
  b.settings_["allowNumericKeys"] = true;
  Json::Value root;
  Json::String errs;
  CharReaderPtr reader(b.newCharReader());
  char const doc[] = "{15:true,-16:true,12.01:true}";
  bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
  JSONTEST_ASSERT(ok);
  JSONTEST_ASSERT_STRING_EQUAL("", errs);
  JSONTEST_ASSERT_EQUAL(3u, root.size());
  JSONTEST_ASSERT_EQUAL(true, root.get("15", false));
  JSONTEST_ASSERT_EQUAL(true, root.get("-16", false));
  JSONTEST_ASSERT_EQUAL(true, root.get("12.01", false));
  delete reader;
}

struct CharReaderAllowSingleQuotesTest : JsonTest::TestCase {};

JSONTEST_FIXTURE_LOCAL(CharReaderAllowSingleQuotesTest, issue182) {
  Json::CharReaderBuilder b;
  b.settings_["allowSingleQuotes"] = true;
  Json::Value root;
  Json::String errs;
  CharReaderPtr reader(b.newCharReader());
  {
    char const doc[] = "{'a':true,\"b\":true}";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT_STRING_EQUAL("", errs);
    JSONTEST_ASSERT_EQUAL(2u, root.size());
    JSONTEST_ASSERT_EQUAL(true, root.get("a", false));
    JSONTEST_ASSERT_EQUAL(true, root.get("b", false));
  }
  {
    char const doc[] = "{'a': 'x', \"b\":'y'}";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT_STRING_EQUAL("", errs);
    JSONTEST_ASSERT_EQUAL(2u, root.size());
    JSONTEST_ASSERT_STRING_EQUAL("x", root["a"].asString());
    JSONTEST_ASSERT_STRING_EQUAL("y", root["b"].asString());
  }
  delete reader;
}

struct CharReaderAllowZeroesTest : JsonTest::TestCase {};

JSONTEST_FIXTURE_LOCAL(CharReaderAllowZeroesTest, issue176) {
  Json::CharReaderBuilder b;
  b.settings_["allowSingleQuotes"] = true;
  Json::Value root;
  Json::String errs;
  CharReaderPtr reader(b.newCharReader());
  {
    char const doc[] = "{'a':true,\"b\":true}";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT_STRING_EQUAL("", errs);
    JSONTEST_ASSERT_EQUAL(2u, root.size());
    JSONTEST_ASSERT_EQUAL(true, root.get("a", false));
    JSONTEST_ASSERT_EQUAL(true, root.get("b", false));
  }
  {
    char const doc[] = "{'a': 'x', \"b\":'y'}";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT_STRING_EQUAL("", errs);
    JSONTEST_ASSERT_EQUAL(2u, root.size());
    JSONTEST_ASSERT_STRING_EQUAL("x", root["a"].asString());
    JSONTEST_ASSERT_STRING_EQUAL("y", root["b"].asString());
  }
  delete reader;
}

struct CharReaderAllowSpecialFloatsTest : JsonTest::TestCase {};

JSONTEST_FIXTURE_LOCAL(CharReaderAllowSpecialFloatsTest, specialFloat) {
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;
  {
    char const doc[] = "{\"a\": NaN}";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok);
    JSONTEST_ASSERT_STRING_EQUAL(
        "* Line 1, Column 7\n"
        "  Syntax error: value, object or array expected.\n",
        errs);
  }
  {
    char const doc[] = "{\"a\": Infinity}";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(!ok);
    JSONTEST_ASSERT_STRING_EQUAL(
        "* Line 1, Column 7\n"
        "  Syntax error: value, object or array expected.\n",
        errs);
  }
  delete reader;
}

JSONTEST_FIXTURE_LOCAL(CharReaderAllowSpecialFloatsTest, issue209) {
  Json::CharReaderBuilder b;
  b.settings_["allowSpecialFloats"] = true;
  Json::Value root;
  Json::String errs;
  CharReaderPtr reader(b.newCharReader());
  {
    char const doc[] =
        "{\"a\":NaN,\"b\":Infinity,\"c\":-Infinity,\"d\":+Infinity}";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT_STRING_EQUAL("", errs);
    JSONTEST_ASSERT_EQUAL(4u, root.size());
    double n = root["a"].asDouble();
    // n != n instead of std::isnan(): not available in C++98 / MSVC 8.
    JSONTEST_ASSERT(n != n);
    JSONTEST_ASSERT_EQUAL(std::numeric_limits<double>::infinity(),
                          root.get("b", 0.0));
    JSONTEST_ASSERT_EQUAL(-std::numeric_limits<double>::infinity(),
                          root.get("c", 0.0));
    JSONTEST_ASSERT_EQUAL(std::numeric_limits<double>::infinity(),
                          root.get("d", 0.0));
  }

  struct TestData {
    int line;
    bool ok;
    Json::String in;
  };
  const TestData test_data[] = {
      {__LINE__, true, "{\"a\":9}"},          //
      {__LINE__, false, "{\"a\":0Infinity}"}, //
      {__LINE__, false, "{\"a\":1Infinity}"}, //
      {__LINE__, false, "{\"a\":9Infinity}"}, //
      {__LINE__, false, "{\"a\":0nfinity}"},  //
      {__LINE__, false, "{\"a\":1nfinity}"},  //
      {__LINE__, false, "{\"a\":9nfinity}"},  //
      {__LINE__, false, "{\"a\":nfinity}"},   //
      {__LINE__, false, "{\"a\":.nfinity}"},  //
      {__LINE__, false, "{\"a\":9nfinity}"},  //
      {__LINE__, false, "{\"a\":-nfinity}"},  //
      {__LINE__, true, "{\"a\":Infinity}"},   //
      {__LINE__, false, "{\"a\":.Infinity}"}, //
      {__LINE__, false, "{\"a\":_Infinity}"}, //
      {__LINE__, false, "{\"a\":_nfinity}"},  //
      {__LINE__, true, "{\"a\":-Infinity}"},  //
      {__LINE__, true, "{\"a\":+Infinity}"}   //
  };
  for (unsigned int index = 0; index < sizeof(test_data) / sizeof(test_data[0]);
       ++index) {
    const struct TestData td = test_data[index];
    bool ok = reader->parse(&*td.in.begin(), &*td.in.begin() + td.in.size(),
                            &root, &errs);
    JSONTEST_ASSERT(td.ok == ok) << "line:" << td.line << "\n"
                                 << "  expected: {"
                                 << "ok:" << td.ok << ", in:\'" << td.in << "\'"
                                 << "}\n"
                                 << "  actual: {"
                                 << "ok:" << ok << "}\n";
  }

  {
    char const doc[] = "{\"posInf\": +Infinity, \"NegInf\": -Infinity}";
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT_STRING_EQUAL("", errs);
    JSONTEST_ASSERT_EQUAL(2u, root.size());
    JSONTEST_ASSERT_EQUAL(std::numeric_limits<double>::infinity(),
                          root["posInf"].asDouble());
    JSONTEST_ASSERT_EQUAL(-std::numeric_limits<double>::infinity(),
                          root["NegInf"].asDouble());
  }
  delete reader;
}

struct EscapeSequenceTest : JsonTest::TestCase {};

JSONTEST_FIXTURE_LOCAL(EscapeSequenceTest, readerParseEscapeSequence) {
  Json::Reader reader;
  Json::Value root;
  bool ok = reader.parse("[\"\\\"\",\"\\/\",\"\\\\\",\"\\b\","
                         "\"\\f\",\"\\n\",\"\\r\",\"\\t\","
                         "\"\\u0278\",\"\\ud852\\udf62\"]\n",
                         root);
  JSONTEST_ASSERT(ok);
  JSONTEST_ASSERT(reader.getFormattedErrorMessages().empty());
  JSONTEST_ASSERT(reader.getStructuredErrors().empty());
}

JSONTEST_FIXTURE_LOCAL(EscapeSequenceTest, charReaderParseEscapeSequence) {
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;
  char const doc[] = "[\"\\\"\",\"\\/\",\"\\\\\",\"\\b\","
                     "\"\\f\",\"\\n\",\"\\r\",\"\\t\","
                     "\"\\u0278\",\"\\ud852\\udf62\"]";
  bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
  JSONTEST_ASSERT(ok);
  JSONTEST_ASSERT(errs.empty());
  delete reader;
}

JSONTEST_FIXTURE_LOCAL(EscapeSequenceTest, writeEscapeSequence) {
  Json::FastWriter writer;
  const Json::String expected("[\"\\\"\",\"\\\\\",\"\\b\","
                              "\"\\f\",\"\\n\",\"\\r\",\"\\t\","
                              "\"\\u0278\",\"\\ud852\\udf62\"]\n");
  Json::Value root;
  root[0] = "\"";
  root[1] = "\\";
  root[2] = "\b";
  root[3] = "\f";
  root[4] = "\n";
  root[5] = "\r";
  root[6] = "\t";
  root[7] = "ɸ";
  root[8] = "𤭢";
  const Json::String result = writer.write(root);
  JSONTEST_ASSERT_STRING_EQUAL(expected, result);
}

struct BuilderTest : JsonTest::TestCase {};

JSONTEST_FIXTURE_LOCAL(BuilderTest, settings) {
  {
    Json::Value errs;
    Json::CharReaderBuilder rb;
    JSONTEST_ASSERT_EQUAL(false, rb.settings_.isMember("foo"));
    JSONTEST_ASSERT_EQUAL(true, rb.validate(&errs));
    rb["foo"] = "bar";
    JSONTEST_ASSERT_EQUAL(true, rb.settings_.isMember("foo"));
    JSONTEST_ASSERT_EQUAL(false, rb.validate(&errs));
  }
  {
    Json::Value errs;
    Json::StreamWriterBuilder wb;
    JSONTEST_ASSERT_EQUAL(false, wb.settings_.isMember("foo"));
    JSONTEST_ASSERT_EQUAL(true, wb.validate(&errs));
    wb["foo"] = "bar";
    JSONTEST_ASSERT_EQUAL(true, wb.settings_.isMember("foo"));
    JSONTEST_ASSERT_EQUAL(false, wb.validate(&errs));
  }
}

struct BomTest : JsonTest::TestCase {};

JSONTEST_FIXTURE_LOCAL(BomTest, skipBom) {
  const std::string with_bom = "\xEF\xBB\xBF{\"key\" : \"value\"}";
  Json::Value root;
  JSONCPP_STRING errs;
  std::istringstream iss(with_bom);
  bool ok = parseFromStream(Json::CharReaderBuilder(), iss, &root, &errs);
  // The default behavior is to skip the BOM, so we can parse it normally.
  JSONTEST_ASSERT(ok);
  JSONTEST_ASSERT(errs.empty());
  JSONTEST_ASSERT_STRING_EQUAL(root["key"].asString(), "value");
}
JSONTEST_FIXTURE_LOCAL(BomTest, notSkipBom) {
  const std::string with_bom = "\xEF\xBB\xBF{\"key\" : \"value\"}";
  Json::Value root;
  JSONCPP_STRING errs;
  std::istringstream iss(with_bom);
  Json::CharReaderBuilder b;
  b.settings_["skipBom"] = false;
  bool ok = parseFromStream(b, iss, &root, &errs);
  // Detect the BOM, and failed on it.
  JSONTEST_ASSERT(!ok);
  JSONTEST_ASSERT(!errs.empty());
}

struct IteratorTest : JsonTest::TestCase {};

JSONTEST_FIXTURE_LOCAL(IteratorTest, convert) {
  Json::Value j;
  const Json::Value& cj = j;
  Json::Value::const_iterator it = j.begin();
  Json::Value::const_iterator cit;
  cit = it;
  JSONTEST_ASSERT(cit == cj.begin());
}

JSONTEST_FIXTURE_LOCAL(IteratorTest, decrement) {
  Json::Value json;
  json["k1"] = "a";
  json["k2"] = "b";
  std::vector<Json::String> values;
  std::vector<Json::String> expected;
  expected.push_back("b");
  expected.push_back("a");
  for (Json::Value::const_iterator it = json.end(); it != json.begin();) {
    --it;
    values.push_back(it->asString());
  }
  JSONTEST_ASSERT(values.size() == expected.size());
  for (unsigned int i = 0; i < expected.size(); i++) {
    JSONTEST_ASSERT(values.at(i) == expected.at(i));
  }
}

JSONTEST_FIXTURE_LOCAL(IteratorTest, reverseIterator) {
  Json::Value json;
  json["k1"] = "a";
  json["k2"] = "b";
  std::vector<Json::String> values;
  typedef Json::Value::const_iterator Iter;
  std::reverse_iterator<Iter> re = std::reverse_iterator<Iter>(json.begin());
  for (std::reverse_iterator<Iter> it = std::reverse_iterator<Iter>(json.end());
       it != re; ++it) {
    values.push_back(it->asString());
  }
  std::vector<Json::String> expected;
  expected.push_back("b");
  expected.push_back("a");
  JSONTEST_ASSERT(values.size() == expected.size());
  for (unsigned int i = 0; i < expected.size(); i++) {
    JSONTEST_ASSERT(values.at(i) == expected.at(i));
  }
}

JSONTEST_FIXTURE_LOCAL(IteratorTest, distance) {
  {
    Json::Value json;
    json["k1"] = "a";
    json["k2"] = "b";
    int i = 0;
    Json::Value::const_iterator it = json.begin();
    for (;; ++it, ++i) {
      Json::ValueIteratorBase::difference_type dist = it - json.begin();
      JSONTEST_ASSERT_EQUAL(i, dist);
      if (it == json.end())
        break;
    }
  }
  {
    Json::Value empty;
    JSONTEST_ASSERT_EQUAL(0, empty.end() - empty.end());
    JSONTEST_ASSERT_EQUAL(0, empty.end() - empty.begin());
  }
}

JSONTEST_FIXTURE_LOCAL(IteratorTest, nullValues) {
  {
    Json::Value json;
    Json::Value::const_iterator end = json.end();
    Json::Value::const_iterator endCopy = end;
    JSONTEST_ASSERT(endCopy == end);
    endCopy = end;
    JSONTEST_ASSERT(endCopy == end);
  }
  {
    // Same test, now with const Value.
    const Json::Value json;
    Json::Value::const_iterator end = json.end();
    Json::Value::const_iterator endCopy = end;
    JSONTEST_ASSERT(endCopy == end);
    endCopy = end;
    JSONTEST_ASSERT(endCopy == end);
  }
}

JSONTEST_FIXTURE_LOCAL(IteratorTest, staticStringKey) {
  Json::Value json;
  json[Json::StaticString("k1")] = "a";
  JSONTEST_ASSERT_EQUAL(Json::Value("k1"), json.begin().key());
}

JSONTEST_FIXTURE_LOCAL(IteratorTest, names) {
  Json::Value json;
  json["k1"] = "a";
  json["k2"] = "b";
  Json::ValueIterator it = json.begin();
  JSONTEST_ASSERT(it != json.end());
  JSONTEST_ASSERT_EQUAL(Json::Value("k1"), it.key());
  JSONTEST_ASSERT_STRING_EQUAL("k1", it.name());
  JSONTEST_ASSERT_STRING_EQUAL("k1", it.memberName());
  JSONTEST_ASSERT_EQUAL(-1, it.index());
  ++it;
  JSONTEST_ASSERT(it != json.end());
  JSONTEST_ASSERT_EQUAL(Json::Value("k2"), it.key());
  JSONTEST_ASSERT_STRING_EQUAL("k2", it.name());
  JSONTEST_ASSERT_STRING_EQUAL("k2", it.memberName());
  JSONTEST_ASSERT_EQUAL(-1, it.index());
  ++it;
  JSONTEST_ASSERT(it == json.end());
}

JSONTEST_FIXTURE_LOCAL(IteratorTest, indexes) {
  Json::Value json;
  json[0] = "a";
  json[1] = "b";
  Json::ValueIterator it = json.begin();
  JSONTEST_ASSERT(it != json.end());
  JSONTEST_ASSERT_EQUAL(Json::Value(Json::ArrayIndex(0)), it.key());
  JSONTEST_ASSERT_STRING_EQUAL("", it.name());
  JSONTEST_ASSERT_EQUAL(0, it.index());
  ++it;
  JSONTEST_ASSERT(it != json.end());
  JSONTEST_ASSERT_EQUAL(Json::Value(Json::ArrayIndex(1)), it.key());
  JSONTEST_ASSERT_STRING_EQUAL("", it.name());
  JSONTEST_ASSERT_EQUAL(1, it.index());
  ++it;
  JSONTEST_ASSERT(it == json.end());
}

JSONTEST_FIXTURE_LOCAL(IteratorTest, constness) {
  Json::Value const v;
#if JSON_USE_EXCEPTION
  JSONTEST_ASSERT_THROWS(
      Json::Value::iterator it(v.begin())); // Compile, but throw.
#endif

  Json::Value value;

  for (int i = 9; i < 12; ++i) {
    Json::OStringStream out;
    out << std::setw(2) << i;
    Json::String str = out.str();
    value[str] = str;
  }

  Json::OStringStream out;
  // in old code, this will get a compile error
  Json::Value::const_iterator iter = value.begin();
  for (; iter != value.end(); ++iter) {
    out << *iter << ',';
  }
  Json::String expected = "\" 9\",\"10\",\"11\",";
  JSONTEST_ASSERT_STRING_EQUAL(expected, out.str());
}
#if JSONCPP_CXX_STD_11
struct RValueTest : JsonTest::TestCase {};

JSONTEST_FIXTURE_LOCAL(RValueTest, moveConstruction) {
  Json::Value json;
  json["key"] = "value";
  Json::Value moved = std::move(json);
  JSONTEST_ASSERT(moved != json); // Possibly not nullValue; definitely not
                                  // equal.
  JSONTEST_ASSERT_EQUAL(Json::objectValue, moved.type());
  JSONTEST_ASSERT_EQUAL(Json::stringValue, moved["key"].type());
}
#endif // JSONCPP_CXX_STD_11
struct FuzzTest : JsonTest::TestCase {};

// Build and run the fuzz test without any fuzzer, so that it's guaranteed not
// go out of date, even if it's never run as an actual fuzz test.
JSONTEST_FIXTURE_LOCAL(FuzzTest, fuzzDoesntCrash) {
  const std::string example = "{}";
  JSONTEST_ASSERT_EQUAL(
      0,
      LLVMFuzzerTestOneInput(reinterpret_cast<const uint8_t*>(example.c_str()),
                             example.size()));
}

// ---------------------------------------------------------------------------
// Boundary tests for the strictness/robustness changes that are aligned with
// upstream master: default stackLimit 256, missing-comma rejection, raw
// control-character rejection, locale::classic() number parsing, overflow ->
// +/-inf, and subnormal preservation (see jsoncpp issue #1427).
// ---------------------------------------------------------------------------

// Raw control characters (U+0000..U+001F) inside a string must be rejected;
// RFC 8257 requires them to be escaped.
JSONTEST_FIXTURE_LOCAL(CharReaderTest, rejectRawControlCharInString) {
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;
  Json::String doc;
  doc.push_back('"');
  doc.push_back('a');
  doc.push_back('\x01'); // raw control character
  doc.push_back('b');
  doc.push_back('"');
  bool ok = reader->parse(doc.data(), doc.data() + doc.size(), &root, &errs);
  JSONTEST_ASSERT(!ok);
  JSONTEST_ASSERT(errs.find("Control character in string") !=
                  Json::String::npos);
  delete reader;
}

// What a stream's operator>> stores on numeric overflow is
// implementation-defined, and even varies between MSVC builds: libstdc++
// and libc++ clamp to +/-DBL_MAX (which the reader converts to +/-inf,
// aligned with upstream master, issue #1427); MSVC/Dinkumware stores +inf
// in recent STL versions but 0.0 in older ones, and with /MD which one
// applies depends on the target machine's VC++ Redistributable. Accept
// both outcomes, but pin down that each is self-consistent: success must
// yield +inf, failure must report "is not a number" - in particular
// "1e999" must never silently parse to 0.
JSONTEST_FIXTURE_LOCAL(CharReaderTest, numericOverflowHandling) {
  Json::CharReaderBuilder b; // default: allowSpecialFloats = false
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;
  char const doc[] = "1e999";
  bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
  if (ok) {
    JSONTEST_ASSERT_EQUAL(std::numeric_limits<double>::infinity(),
                          root.asDouble());
    JSONTEST_ASSERT_STRING_EQUAL("", errs);
  } else {
    JSONTEST_ASSERT(errs.find("is not a number") != Json::String::npos);
  }
  delete reader;
}

// Subnormal (underflow) results must be kept, not rejected, so that numbers
// jsoncpp itself serializes still round-trip (upstream master, issue #1427).
JSONTEST_FIXTURE_LOCAL(CharReaderTest, subnormalIsPreserved) {
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;
  char const doc[] = "5e-324"; // DBL_TRUE_MIN, a positive subnormal
  bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
  JSONTEST_ASSERT(ok);
  JSONTEST_ASSERT_STRING_EQUAL("", errs);
  JSONTEST_ASSERT(root.isDouble());
  // A positive subnormal is strictly between 0 and the smallest normal.
  JSONTEST_ASSERT(root.asDouble() > 0.0);
  JSONTEST_ASSERT(root.asDouble() < std::numeric_limits<double>::min());
  delete reader;
}

// Legacy Reader: same platform-dependent overflow behaviour as the
// CharReader above; accept +inf on success or an "is not a number" failure.
// The ReaderTest fixture itself is C++11-only (it owns a unique_ptr).
#if JSONCPP_CXX_STD_11
JSONTEST_FIXTURE_LOCAL(ReaderTest, legacyNumericOverflowHandling) {
  bool ok = reader->parse("1e999", root);
  if (ok) {
    JSONTEST_ASSERT_EQUAL(std::numeric_limits<double>::infinity(),
                          root.asDouble());
  } else {
    JSONTEST_ASSERT(reader->getFormattedErrorMessages().find(
                        "is not a number") != Json::String::npos);
  }
}

// Local fix: both readers validate through isValidJsonNumber, so a bare "-"
// must not decode to 0 through the deprecated Reader either.
JSONTEST_FIXTURE_LOCAL(ReaderTest, bareMinusIsNotANumber) {
  checkParse("[-]", {{1, 2, "'-' is not a number."}},
             "* Line 1, Column 2\n  '-' is not a number.\n");
}
#endif // JSONCPP_CXX_STD_11

// Local fix: the zero-allocation fast path must stay bit-exact with strtod.
// These literals are chosen to be sensitive to double rounding (x87 excess
// precision), to mantissa-accumulator overflow (JSON_NO_INT64) and to the
// exactness boundary (15 significant digits, |exp10| <= 22).
JSONTEST_FIXTURE_LOCAL(CharReaderTest, parseDoubleIsExactlyRounded) {
  struct Case {
    const char* literal;
  };
  static const Case cases[] = {
      {"208387165.702482"},
      {"85002827051722500000000000000"},
      {"561712594.424447"},
      {"0.002877"},
      {"1.038165114"},
      {"-00.00052745"},
      {"123456789012345.6"},
      {"0.0001"},
      {"1e22"},
      {"1e-22"},
  };
  Json::CharReaderBuilder b;
  for (unsigned int c = 0; c < sizeof(cases) / sizeof(cases[0]); ++c) {
    Json::Value root;
    Json::String errs;
    CharReaderPtr reader(b.newCharReader());
    char const* lit = cases[c].literal;
    bool ok = reader->parse(lit, lit + std::strlen(lit), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT(errs.empty());
    // Unqualified: C++98-era libstdc++ does not put strtod in namespace std.
    double const expected = strtod(lit, JSONCPP_NULL);
    JSONTEST_ASSERT_EQUAL(expected, root.asDouble());
    delete reader;
  }
}

// Total underflow to zero ("1e-999") is rejected uniformly on every CRT even
// though libstdc++'s iostream used to accept it as 0.0. Subnormals stay
// accepted (see subnormalIsPreserved above).
JSONTEST_FIXTURE_LOCAL(CharReaderTest, totalUnderflowIsRejected) {
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;
  char const doc[] = "[-9.0e-400]";
  bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
  JSONTEST_ASSERT(!ok);
  JSONTEST_ASSERT(errs.find("is not a number") != Json::String::npos);
  delete reader;
}

// An empty key followed by a trailing comma used to be accepted by the
// deprecated Reader because "no member yet" was detected via name.empty().
// With allowTrailingCommas disabled it must be rejected.
JSONTEST_FIXTURE_LOCAL(CharReaderTest, emptyKeyTrailingCommaRejected) {
  Json::CharReaderBuilder b;
  b.settings_["allowTrailingCommas"] = false;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;
  char const doc[] = "{\"\":1,}";
  bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
  JSONTEST_ASSERT(!ok);
  delete reader;
}

// With rejectDupKeys the duplicate-key error keeps its original position and
// message even when the document also has a syntax error right after the key.
JSONTEST_FIXTURE_LOCAL(CharReaderTest, rejectDupKeysErrorPrecedesColonError) {
  Json::CharReaderBuilder b;
  b.strictMode(&b.settings_);
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;
  char const doc[] = "{\"a\":1,\"a\"}";
  bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
  JSONTEST_ASSERT(!ok);
  JSONTEST_ASSERT(errs.find("Duplicate key: 'a'") != Json::String::npos);
  delete reader;
}

// Default stackLimit is 256. N nested objects make nodes_.size() reach N+1
// (parse() pushes the root once) and the limit check uses ">", so 255 levels
// pass (max nodes 256) while 256 levels exceed it (max nodes 257).
JSONTEST_FIXTURE_LOCAL(CharReaderTest, defaultStackLimitIs256) {
  Json::CharReaderBuilder b; // default stackLimit = 256
  Json::Value root;
  Json::String errs;
  Json::String prefix;
  Json::String suffix;
  for (int i = 0; i < 255; ++i)
    prefix += "{\"a\":";
  for (int i = 0; i < 255; ++i)
    suffix += "}";
  Json::String okDoc = prefix + "1" + suffix;
  {
    CharReaderPtr reader(b.newCharReader());
    JSONTEST_ASSERT(
        reader->parse(okDoc.data(), okDoc.data() + okDoc.size(), &root, &errs));
    delete reader;
  }
  prefix.clear();
  suffix.clear();
  for (int i = 0; i < 256; ++i)
    prefix += "{\"a\":";
  for (int i = 0; i < 256; ++i)
    suffix += "}";
  Json::String deepDoc = prefix + "1" + suffix;
  {
    CharReaderPtr reader(b.newCharReader());
#if JSON_USE_EXCEPTION
    JSONTEST_ASSERT_THROWS(reader->parse(
        deepDoc.data(), deepDoc.data() + deepDoc.size(), &root, &errs));
#else
    errs.clear();
    JSONTEST_ASSERT(!reader->parse(
        deepDoc.data(), deepDoc.data() + deepDoc.size(), &root, &errs));
    JSONTEST_ASSERT(errs.find("Exceeded stackLimit in readValue().") !=
                    Json::String::npos);
#endif
    delete reader;
  }
}

// Regression guard for the CZString move-assignment leak fix. Exercises Value
// move-assign / swap on objects holding duplicate-policy keys; a regression
// (not releasing the previously owned string) is surfaced by the CRT leak
// checker enabled in main() under _DEBUG.
#if JSONCPP_CXX_STD_11
JSONTEST_FIXTURE_LOCAL(ValueTest, czStringMoveAssignNoLeak) {
  Json::Value b(Json::objectValue);
  for (int iter = 0; iter < 200; ++iter) {
    Json::Value a(Json::objectValue);
    a["key_a_0"] = "value";
    a["key_a_1"] = "value";
    b = Json::Value(Json::objectValue);
    b["key_b_0"] = "old";
    b["key_b_1"] = "old";
    b = std::move(a);
    a = Json::Value(Json::objectValue);
    a["x"] = "y";
    b = std::move(a);
  }
  JSONTEST_ASSERT_EQUAL(1u, b.size());
  JSONTEST_ASSERT_EQUAL("y", b["x"].asString());
}
#endif // JSONCPP_CXX_STD_11

JSONTEST_FIXTURE_LOCAL(ValueTest, findTypedMembers) {
  Json::Value obj(Json::objectValue);
  obj["null"] = Json::Value::nullSingleton();
  obj["bool"] = true;
  obj["neg"] = -7;
  obj["pos"] = Json::UInt(42);
#if defined(JSON_HAS_INT64)
  obj["i64"] = -(Json::Int64(1) << 40);
  obj["u64"] = (Json::UInt64(1) << 63) + 5;
#endif
  obj["real"] = 3.5;
  obj["str"] = "abc";
  obj["arr"] = Json::Value(Json::arrayValue);
  obj["arr"].append(1);
  obj["obj"] = Json::Value(Json::objectValue);
  obj["obj"]["nested"] = 9;
  Json::String nulKey("a\0b", 3);
  obj[nulKey] = "nulval";

  JSONTEST_ASSERT(obj.find(Json::String("str")) != JSONCPP_NULL);
  JSONTEST_ASSERT_STRING_EQUAL("abc",
                               obj.find(Json::String("str"))->asString());
  JSONTEST_ASSERT(obj.find(nulKey) != JSONCPP_NULL);
  JSONTEST_ASSERT_STRING_EQUAL("nulval", obj.find(nulKey)->asString());
  JSONTEST_ASSERT(obj.find(Json::String("missing")) == JSONCPP_NULL);

  JSONTEST_ASSERT(obj.findNull("null") != JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findNull("bool") == JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findBool("bool") != JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findBool("neg") == JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findInt("neg") != JSONCPP_NULL);
  JSONTEST_ASSERT_EQUAL(-7, obj.findInt("neg")->asInt());
  JSONTEST_ASSERT(obj.findInt("str") == JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findUInt("pos") != JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findUInt("neg") == JSONCPP_NULL);
#if defined(JSON_HAS_INT64)
  JSONTEST_ASSERT(obj.findInt64("i64") != JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findInt64("u64") == JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findUInt64("u64") != JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findUInt64("i64") == JSONCPP_NULL);
#endif
  JSONTEST_ASSERT(obj.findIntegral("neg") != JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findIntegral("real") == JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findDouble("real") != JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findDouble("str") == JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findNumeric("pos") != JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findNumeric("bool") == JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findString("str") != JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findString("arr") == JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findArray("arr") != JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findArray("obj") == JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findObject("obj") != JSONCPP_NULL);
  JSONTEST_ASSERT(obj.findObject("null") == JSONCPP_NULL);

  Json::Value emptyNull;
  JSONTEST_ASSERT(emptyNull.find(Json::String("x")) == JSONCPP_NULL);
  JSONTEST_ASSERT(emptyNull.findString("x") == JSONCPP_NULL);
}

JSONTEST_FIXTURE_LOCAL(ValueTest, frontAndBack) {
  Json::Value arr(Json::arrayValue);
  arr.append(10);
  arr.append(20);
  arr.append(30);
  JSONTEST_ASSERT_EQUAL(10, arr.front().asInt());
  JSONTEST_ASSERT_EQUAL(30, arr.back().asInt());
  arr.front() = 11;
  arr.back() = 33;
  const Json::Value& carr = arr;
  JSONTEST_ASSERT_EQUAL(11, carr.front().asInt());
  JSONTEST_ASSERT_EQUAL(33, carr.back().asInt());

  Json::Value obj(Json::objectValue);
  obj["a"] = "first";
  obj["z"] = "last";
  JSONTEST_ASSERT_STRING_EQUAL("first", obj.front().asString());
  JSONTEST_ASSERT_STRING_EQUAL("last", obj.back().asString());
  obj.back() = "updated";
  const Json::Value& cobj = obj;
  JSONTEST_ASSERT_STRING_EQUAL("first", cobj.front().asString());
  JSONTEST_ASSERT_STRING_EQUAL("updated", cobj.back().asString());
}

JSONTEST_FIXTURE_LOCAL(ValueTest, membersView) {
  Json::Value obj(Json::objectValue);
  obj["a"] = 1;
  obj["b"] = 2;
  obj["c"] = 3;

  // C++03-compatible explicit iterator walk + mutation through proxy reference
  Json::ValueMembersView view = obj.members();
  int sum = 0;
  Json::String keys;
  for (Json::ValueMembersIterator it = view.begin(); it != view.end(); ++it) {
    Json::MemberProxy m = *it;
    keys += m.name;
    sum += m.value.asInt();
    m.value = m.value.asInt() * 10;
  }
  JSONTEST_ASSERT_STRING_EQUAL("abc", keys);
  JSONTEST_ASSERT_EQUAL(6, sum);

  const Json::Value& cobj = obj;
  Json::ValueConstMembersView cview = cobj.members();
  int csum = 0;
  for (Json::ValueConstMembersIterator it = cview.begin(); it != cview.end();
       it++) {
    Json::ConstMemberProxy m = *it;
    csum += m.value.asInt();
  }
  JSONTEST_ASSERT_EQUAL(60, csum);

#if JSONCPP_CXX_STD_11
  int rsum = 0;
  for (auto m : cobj.members()) {
    rsum += m.value.asInt();
  }
  JSONTEST_ASSERT_EQUAL(60, rsum);
#endif
#if defined(JSONCPP_HAS_STRING_VIEW) && JSONCPP_HAS_STRING_VIEW
  Json::String sbKeys;
  int sbSum = 0;
  for (auto [k, v] : obj.members()) {
    sbKeys += k;
    sbSum += v.asInt();
  }
  JSONTEST_ASSERT_STRING_EQUAL("abc", sbKeys);
  JSONTEST_ASSERT_EQUAL(60, sbSum);
#endif

  Json::Value emptyObj(Json::objectValue);
  JSONTEST_ASSERT(emptyObj.members().begin() == emptyObj.members().end());
}

#if defined(JSONCPP_HAS_STRING_VIEW) && JSONCPP_HAS_STRING_VIEW
JSONTEST_FIXTURE_LOCAL(ValueTest, stringViewOverloads) {
  std::string_view emptySv;
  Json::Value vEmpty(emptySv);
  JSONTEST_ASSERT(vEmpty.isString());
  JSONTEST_ASSERT_STRING_EQUAL("", vEmpty.asString());

  const char rawWithNul[] = {'h', 'i', '\0', '!'};
  std::string_view nulSv(rawWithNul, sizeof(rawWithNul));
  Json::Value vNul(nulSv);
  std::string_view outSv;
  JSONTEST_ASSERT(vNul.getString(&outSv));
  JSONTEST_ASSERT_EQUAL(sizeof(rawWithNul), outSv.size());
  JSONTEST_ASSERT(outSv == nulSv);

  Json::Value nonStr(42);
  JSONTEST_ASSERT(!nonStr.getString(&outSv));

  Json::Value obj(Json::objectValue);
  std::string_view kAlpha("alpha");
  obj[kAlpha] = 100;
  obj[emptySv] = 7;
  const Json::Value& cobj = obj;
  JSONTEST_ASSERT(cobj.isMember(kAlpha));
  JSONTEST_ASSERT(cobj.isMember(emptySv));
  JSONTEST_ASSERT_EQUAL(100, cobj[kAlpha].asInt());
  JSONTEST_ASSERT_EQUAL(7, cobj[emptySv].asInt());
  JSONTEST_ASSERT(cobj[std::string_view("absent")].isNull());
  JSONTEST_ASSERT_EQUAL(100, cobj.get(kAlpha, -1).asInt());
  JSONTEST_ASSERT_EQUAL(-1, cobj.get(std::string_view("absent"), -1).asInt());

  Json::Value removed;
  JSONTEST_ASSERT(obj.removeMember(kAlpha, &removed));
  JSONTEST_ASSERT_EQUAL(100, removed.asInt());
  JSONTEST_ASSERT(!obj.isMember(kAlpha));
  obj.removeMember(emptySv);
  JSONTEST_ASSERT(!obj.isMember(emptySv));

#if JSON_USE_EXCEPTION
  // void removeMember(std::string_view) must enforce the same object/null
  // precondition as void removeMember(const String&) and
  // removeMember(const char*).
  Json::Value nonObj(42);
  JSONTEST_ASSERT_THROWS(nonObj.removeMember(std::string_view("alpha")));
#endif
}
#endif

JSONTEST_FIXTURE_LOCAL(ValueTest, versionAndQuotedStringLength) {
  JSONTEST_ASSERT_STRING_EQUAL(JSONCPP_VERSION_STRING, Json::version());

  const char withNul[] = {'a', '\0', 'b'};
  JSONTEST_ASSERT_STRING_EQUAL(
      "\"a\\u0000b\"", Json::valueToQuotedString(withNul, sizeof(withNul)));
  JSONTEST_ASSERT_STRING_EQUAL("", Json::valueToQuotedString(JSONCPP_NULL, 0));
}

JSONTEST_FIXTURE_LOCAL(CharReaderTest, ecma404Mode) {
  Json::CharReaderBuilder b;
  Json::CharReaderBuilder::ecma404Mode(&b.settings_);
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;

  // Top-level scalar allowed (strictRoot=false).
  char const scalarDoc[] = "42";
  JSONTEST_ASSERT(reader->parse(scalarDoc, scalarDoc + std::strlen(scalarDoc),
                                &root, &errs));
  JSONTEST_ASSERT_EQUAL(42, root.asInt());

  // Duplicate keys allowed (rejectDupKeys=false).
  char const dupDoc[] = "{\"a\":1,\"a\":2}";
  JSONTEST_ASSERT(
      reader->parse(dupDoc, dupDoc + std::strlen(dupDoc), &root, &errs));
  JSONTEST_ASSERT_EQUAL(2, root["a"].asInt());

  // Comments rejected.
  char const commentDoc[] = "/* c */ 1";
  JSONTEST_ASSERT(!reader->parse(
      commentDoc, commentDoc + std::strlen(commentDoc), &root, &errs));

  // Trailing comma rejected.
  char const trailingComma[] = "[1,]";
  JSONTEST_ASSERT(!reader->parse(
      trailingComma, trailingComma + std::strlen(trailingComma), &root, &errs));

  // Trailing garbage rejected (failIfExtra=true).
  char const extraDoc[] = "{} 1";
  JSONTEST_ASSERT(
      !reader->parse(extraDoc, extraDoc + std::strlen(extraDoc), &root, &errs));

  // UTF-8 BOM rejected (skipBom=false).
  char const bomDoc[] = "\xEF\xBB\xBF{}";
  JSONTEST_ASSERT(
      !reader->parse(bomDoc, bomDoc + std::strlen(bomDoc), &root, &errs));

  delete reader;
}

JSONTEST_FIXTURE_LOCAL(CharReaderTest, getStructuredErrors) {
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;

  char const badDoc[] = "{\"a\": }";
  JSONTEST_ASSERT(
      !reader->parse(badDoc, badDoc + std::strlen(badDoc), &root, &errs));
  std::vector<Json::CharReader::StructuredError> se =
      reader->getStructuredErrors();
  JSONTEST_ASSERT(!se.empty());
  JSONTEST_ASSERT_EQUAL(6, se[0].offset_start);
  JSONTEST_ASSERT_EQUAL(7, se[0].offset_limit);
  JSONTEST_ASSERT(!se[0].message.empty());

  // Subsequent successful parse resets stored structured errors.
  char const goodDoc[] = "{\"a\": 1}";
  JSONTEST_ASSERT(
      reader->parse(goodDoc, goodDoc + std::strlen(goodDoc), &root, &errs));
  JSONTEST_ASSERT(reader->getStructuredErrors().empty());
  delete reader;

  // Custom CharReader subclass inherits default empty getStructuredErrors().
  struct DummyCharReader : Json::CharReader {
    bool parse(char const*, char const*, Json::Value*,
               Json::String*) JSONCPP_OVERRIDE {
      return true;
    }
  };
  DummyCharReader dummy;
  JSONTEST_ASSERT(dummy.getStructuredErrors().empty());
}

// ---------------------------------------------------------------------------
// Tests carried over from upstream master (b5ab350..93acc7b and earlier
// fixtures this fork did not have), 2026-12-05. Written for C++03 unless a
// test needs move semantics or range-for, in which case it is gated.
// ---------------------------------------------------------------------------

// Bytes walked by containsNewLine(); lets a test assert linear comment
// handling without wall-clock timing. Not part of the supported public API.
namespace Json {
size_t& newlineScanByteCountForTesting();
}

JSONTEST_FIXTURE_LOCAL(CharReaderTest, parseCommentsAfterValueScansLinearly) {
  // A value, then a comment whose only newline is at its end, then many
  // trailing comments. Comment handling must scan the value->comment gap a
  // bounded number of times, not once per trailing comment (upstream #1689).
  const int kFiller = 256;
  const int kComments = 1000;
  std::string doc = "[0 /*";
  doc.append(kFiller, 'a');
  doc += "\n*/";
  for (int i = 0; i < kComments; ++i)
    doc += "/*c*/";
  doc += "]";

  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;

  Json::newlineScanByteCountForTesting() = 0;
  const bool ok =
      reader->parse(doc.data(), doc.data() + doc.size(), &root, &errs);
  const size_t scanned = Json::newlineScanByteCountForTesting();
  delete reader;

  JSONTEST_ASSERT(ok);
  JSONTEST_ASSERT_STRING_EQUAL("", errs);
  JSONTEST_ASSERT_EQUAL(0, root[0]);
  // Linear scans ~O(input); the bug scanned ~kComments * kFiller.
  JSONTEST_ASSERT(scanned < 4 * doc.size());
}

JSONTEST_FIXTURE_LOCAL(CharReaderTest, legacyCommentsAfterValueScanLinearly) {
  // The deprecated Json::Reader has its own copy of the comment logic; unless
  // the scan start advances past each same-line comment it rescans the whole
  // prefix for every comment (measured quadratic: 80k comments -> 4.4 s).
  const int kComments = 1000;
  std::string doc = "1";
  for (int i = 0; i < kComments; ++i)
    doc += "/*c*/";

  Json::Value root;
  Json::newlineScanByteCountForTesting() = 0;
  Json::Reader reader;
  const bool ok = reader.parse(doc, root, true);
  const size_t scanned = Json::newlineScanByteCountForTesting();

  JSONTEST_ASSERT(ok);
  JSONTEST_ASSERT(scanned < 4 * doc.size());
  // Placement is unchanged: the comments follow the value on its line.
  JSONTEST_ASSERT_STRING_EQUAL("/*c*/",
                               root.getComment(Json::commentAfterOnSameLine));

  // A newline inside the comment still sends it to the next value's
  // commentBefore, as before (the Reader ignores trailing content, so the
  // second value has to live inside an array).
  Json::Value root2;
  const std::string withNewline = "[1 /*x\ny*/, 2]";
  JSONTEST_ASSERT(reader.parse(withNewline, root2, true));
  JSONTEST_ASSERT_STRING_EQUAL(
      "", root2[0].getComment(Json::commentAfterOnSameLine));
  JSONTEST_ASSERT_STRING_EQUAL("/*x\ny*/",
                               root2[1].getComment(Json::commentBefore));
}

JSONTEST_FIXTURE_LOCAL(CharReaderTest, parseSubnormal) {
  // Regression test for #1427: subnormal doubles used to fail to parse.
  Json::CharReaderBuilder b;
  CharReaderPtr reader(b.newCharReader());
  Json::String errs;

  const char* const docs[] = {"[3.2114e-312]", "[-1e-320]", "[4.9e-324]"};
  const double expected[] = {3.2114e-312, -1e-320, 4.9e-324};
  for (int i = 0; i < 3; ++i) {
    Json::Value root;
    const char* doc = docs[i];
    bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT_STRING_EQUAL("", errs);
    JSONTEST_ASSERT_EQUAL(expected[i], root[0].asDouble());
  }

  // A subnormal also round-trips through the writer.
  {
    const Json::String doc = Json::writeString(Json::StreamWriterBuilder(),
                                               Json::Value(3.2114e-312));
    Json::Value root;
    bool ok = reader->parse(doc.data(), doc.data() + doc.size(), &root, &errs);
    JSONTEST_ASSERT(ok);
    JSONTEST_ASSERT_EQUAL(3.2114e-312, root.asDouble());
  }

  // Malformed numbers and non-numbers are still rejected.
  const char* const bad[] = {"[1abc]", "[0e]", "[0e+]"};
  for (int i = 0; i < 3; ++i) {
    Json::Value root;
    const char* doc = bad[i];
    JSONTEST_ASSERT(!reader->parse(doc, doc + std::strlen(doc), &root, &errs));
  }
  delete reader;
}

#if JSONCPP_CXX_STD_11
// The ReaderTest fixture owns a unique_ptr, so it only exists under C++11.
JSONTEST_FIXTURE_LOCAL(ReaderTest, allowDroppedNullPlaceholders) {
  Json::Features features;
  features.allowDroppedNullPlaceholders_ = true;
  setFeatures(features);
  checkParse("[1,,2]");
  JSONTEST_ASSERT_EQUAL(3u, root.size());
  JSONTEST_ASSERT_EQUAL(1, root[0].asInt());
  JSONTEST_ASSERT(root[1].isNull());
  JSONTEST_ASSERT_EQUAL(2, root[2].asInt());
}
#endif // JSONCPP_CXX_STD_11

JSONTEST_FIXTURE_LOCAL(StreamWriterTest, quotedStringHonorsLength) {
  // valueToQuotedString(value, length) must quote exactly `length` bytes and
  // not walk off the end of a buffer that is not NUL-terminated there.
  JSONTEST_ASSERT_STRING_EQUAL("\"hello\"",
                               Json::valueToQuotedString("hello world", 5));
  JSONTEST_ASSERT_STRING_EQUAL("\"\"", Json::valueToQuotedString("abc", 0));
}

JSONTEST_FIXTURE_LOCAL(StreamWriterTest, escapeControlCharacters) {
  Json::StreamWriterBuilder b;
  const bool emitModes[] = {true, false};
  for (int m = 0; m < 2; ++m) {
    const bool emitUTF8 = emitModes[m];
    b.settings_["emitUTF8"] = emitUTF8;

    for (unsigned i = 0; i != 0x100; ++i) {
      if (!emitUTF8 && i >= 0x80)
        break; // The algorithm would try to parse UTF-8, so stop here.

      Json::String raw(1, static_cast<char>(i));
      // Control characters come from the shared table; of the printable
      // bytes only the quote and the backslash need an escape.
      Json::String esc = raw;
      if (i < 0x20)
        esc = kControlCharEscapes[i];
      else if (i == '"')
        esc = "\\\"";
      else if (i == '\\')
        esc = "\\\\";

      Json::Value root;
      root["test"] = raw;
      JSONTEST_ASSERT_STRING_EQUAL(Json::String("{\n\t\"test\" : \"") + esc +
                                       "\"\n}",
                                   Json::writeString(b, root))
          << ", emit=" << emitUTF8 << ", i=" << i;
    }
  }
}

JSONTEST_FIXTURE_LOCAL(StreamWriterTest, escapeTabCharacterWindows) {
  // isprint() is locale-specific; a tab must be escaped whatever the locale.
  const char* const currentLocaleC = setlocale(LC_ALL, NULL);
  const std::string currentLocale = currentLocaleC ? currentLocaleC : "";
  setlocale(LC_ALL, "English_United States.1252");

  Json::Value root;
  root["test"] = "\tTabTesting\t";

  Json::StreamWriterBuilder b;

  JSONTEST_ASSERT(Json::writeString(b, root) ==
                  "{\n\t\"test\" : \"\\tTabTesting\\t\"\n}");

  b.settings_["emitUTF8"] = true;
  JSONTEST_ASSERT(Json::writeString(b, root) ==
                  "{\n\t\"test\" : \"\\tTabTesting\\t\"\n}");

  b.settings_["emitUTF8"] = false;
  JSONTEST_ASSERT(Json::writeString(b, root) ==
                  "{\n\t\"test\" : \"\\tTabTesting\\t\"\n}");

  if (!currentLocale.empty())
    setlocale(LC_ALL, currentLocale.c_str());
}

JSONTEST_FIXTURE_LOCAL(StreamWriterTest, strayContinuationByteIsReplaced) {
  // 0x80-0xBF is not a UTF-8 lead byte: emit one U+FFFD for it and keep the
  // next character (which used to be swallowed as its continuation byte).
  JSONTEST_ASSERT_STRING_EQUAL("\"\\ufffdA\"",
                               Json::valueToQuotedString("\x80\x41", 2));
  JSONTEST_ASSERT_STRING_EQUAL("\"\\ufffd\"",
                               Json::valueToQuotedString("\xbf", 1));
  // A well-formed 2-byte sequence is still decoded.
  JSONTEST_ASSERT_STRING_EQUAL("\"\\u00e9\"",
                               Json::valueToQuotedString("\xC3\xA9", 2));
}

JSONTEST_FIXTURE_LOCAL(StreamWriterTest, invalidUtf8EncodingIsReplaced) {
  // Valid maximum Unicode scalar U+10FFFF encodes to a valid surrogate pair.
  JSONTEST_ASSERT_STRING_EQUAL(
      "\"\\udbff\\udfff\"", Json::valueToQuotedString("\xF4\x8F\xBF\xBF", 4));

  // Code points > U+10FFFF (e.g. U+110000, U+1FFFFF) are invalid UTF-8 and must
  // become U+FFFD rather than overflowing surrogate-pair arithmetic into
  // invalid low+low surrogates.
  const Json::String over110000 =
      Json::valueToQuotedString("\xF4\x90\x80\x80", 4);
  const Json::String over1fffff =
      Json::valueToQuotedString("\xF7\xBF\xBF\xBF", 4);
  JSONTEST_ASSERT_STRING_EQUAL("\"\\ufffd\"", over110000);
  JSONTEST_ASSERT_STRING_EQUAL("\"\\ufffd\"", over1fffff);

  struct ReaderGuard {
    CharReaderPtr r;
    explicit ReaderGuard(CharReaderPtr p) : r(p) {}
    ~ReaderGuard() { delete r; }
  };
  Json::CharReaderBuilder rb;
  ReaderGuard guard(rb.newCharReader());
  Json::Value parsed;
  Json::String errs;
  JSONTEST_ASSERT(guard.r->parse(over110000.data(),
                                 over110000.data() + over110000.size(), &parsed,
                                 &errs));
  JSONTEST_ASSERT(guard.r->parse(over1fffff.data(),
                                 over1fffff.data() + over1fffff.size(), &parsed,
                                 &errs));

  // Multi-byte lead bytes followed by non-continuation bytes must not swallow
  // the following valid ASCII or UTF-8 bytes.
  JSONTEST_ASSERT_STRING_EQUAL("\"\\ufffdA\"", Json::valueToQuotedString("\xC2"
                                                                         "A",
                                                                         2));
  JSONTEST_ASSERT_STRING_EQUAL("\"\\ufffd\\\"\"",
                               Json::valueToQuotedString("\xC2\"", 2));
  JSONTEST_ASSERT_STRING_EQUAL("\"\\ufffdAB\"", Json::valueToQuotedString("\xE2"
                                                                          "AB",
                                                                          3));
  JSONTEST_ASSERT_STRING_EQUAL("\"\\ufffd\\u00e9\"",
                               Json::valueToQuotedString("\xE2\xC3\xA9", 3));
  JSONTEST_ASSERT_STRING_EQUAL("\"\\ufffdABC\"",
                               Json::valueToQuotedString("\xF0"
                                                         "ABC",
                                                         4));

  // Truncated 3-byte and 4-byte prefixes followed by 'A' must preserve 'A'.
  const Json::String trunc3 = Json::valueToQuotedString("\xE2\x80"
                                                        "A",
                                                        3);
  JSONTEST_ASSERT(trunc3.find("\\ufffd") != Json::String::npos);
  JSONTEST_ASSERT(trunc3.size() >= 2 && trunc3[trunc3.size() - 2] == 'A' &&
                  trunc3[trunc3.size() - 1] == '"');

  const Json::String trunc4 = Json::valueToQuotedString("\xF0\x90\x80"
                                                        "A",
                                                        4);
  JSONTEST_ASSERT(trunc4.find("\\ufffd") != Json::String::npos);
  JSONTEST_ASSERT(trunc4.size() >= 2 && trunc4[trunc4.size() - 2] == 'A' &&
                  trunc4[trunc4.size() - 1] == '"');
}

JSONTEST_FIXTURE_LOCAL(StreamWriterTest, precisionIsValidated) {
  Json::StreamWriterBuilder b;
  JSONTEST_ASSERT(b.validate(JSONCPP_NULL));

  const Json::UInt good[] = {1, 9, 17};
  for (int i = 0; i < 3; ++i) {
    b.settings_["precision"] = good[i];
    Json::Value invalid;
    JSONTEST_ASSERT(b.validate(&invalid));
    JSONTEST_ASSERT(invalid.empty());
  }

  // printf treats 0 as 1 significant digit: "123456.789" became "1e+05".
  const Json::Int bad[] = {0, -1, 18, 100};
  for (int i = 0; i < 4; ++i) {
    b.settings_["precision"] = bad[i];
    Json::Value invalid;
    JSONTEST_ASSERT(!b.validate(&invalid));
    JSONTEST_ASSERT(invalid.isMember("precision"));
  }
  b.settings_["precision"] = "17";
  JSONTEST_ASSERT(!b.validate(JSONCPP_NULL));
}

JSONTEST_FIXTURE_LOCAL(ValueTest, removeMemberStringWithEmbeddedNul) {
  Json::Value obj(Json::objectValue);
  const Json::String key("a\0b", 3);
  obj[key] = 1;
  obj["a"] = 2;

  obj.removeMember(key);
  JSONTEST_ASSERT(!obj.isMember(key));
  // The c_str() lookup used to stop at the NUL and remove "a" instead.
  JSONTEST_ASSERT(obj.isMember("a"));
  JSONTEST_ASSERT_EQUAL(1u, obj.size());

  Json::Value null;
  null.removeMember(Json::String("a\0b", 3));
  JSONTEST_ASSERT(null.isNull());
}

// The unit tests exercise CZString directly (Value declares ValueTest a
// friend in this translation unit). Cases needing move semantics live in the
// C++11 block below.
//
// CZString is a nested class of Value and its members are not exported from
// the DLL (JSON_DLL is defined for everything linked against jsoncpp_lib), so
// the direct checks only exist in static-library builds. The fixture itself
// stays registered everywhere to keep the test count stable per language
// standard; every run_test*.bat gate links statically and runs the real body.
#if !defined(JSON_DLL)
void ValueTest::runCZStringTests() {
  // 1. Copy Constructor (Index)
  Json::Value::CZString idx1(123);
  Json::Value::CZString idx2(idx1);
  JSONTEST_ASSERT_EQUAL(123u, idx2.index());

  // 4. Copy Constructor (String)
  Json::Value::CZString str1("param", 5,
                             Json::Value::CZString::duplicateOnCopy);
  Json::Value::CZString str2((str1)); // copy makes it duplicate (owning)
  JSONTEST_ASSERT_STRING_EQUAL(str2.data(), "param");

  // 7. Copy Assignment (String), upstream #1706. Copy-assign one owning
  // string over another: the source must stay valid (deep copy) and the
  // destination's old buffer must be released exactly once. A shallow copy
  // aliased the buffer and double-freed it at scope exit.
  Json::Value::CZString str6("alpha", 5,
                             Json::Value::CZString::duplicateOnCopy);
  Json::Value::CZString str7((str6)); // owning "alpha"
  Json::Value::CZString str8("beta", 4, Json::Value::CZString::duplicateOnCopy);
  Json::Value::CZString str9((str8)); // owning "beta"
  str9 = str7;
  JSONTEST_ASSERT_STRING_EQUAL(str9.data(), "alpha");
  JSONTEST_ASSERT_STRING_EQUAL(str7.data(), "alpha");
  JSONTEST_ASSERT(str9.data() != str7.data());
  JSONTEST_ASSERT_STRING_EQUAL("alpha", str6.data());
  str9 = str9; // self-assignment
  JSONTEST_ASSERT_STRING_EQUAL("alpha", str9.data());

  // Copy assignment of an index key.
  Json::Value::CZString idx5(456);
  idx5 = idx2;
  JSONTEST_ASSERT_EQUAL(123u, idx5.index());
#if JSONCPP_CXX_STD_11
  // 2/3/5/6. Move constructor and move assignment, index and owning string.
  Json::Value::CZString idx3(std::move(idx1));
  JSONTEST_ASSERT_EQUAL(123u, idx3.index());
  Json::Value::CZString idx4(456);
  idx4 = std::move(idx3);
  JSONTEST_ASSERT_EQUAL(123u, idx4.index());
  // The move source no longer owns anything: nothing is freed twice.
  JSONTEST_ASSERT(idx3.data() == JSONCPP_NULL);

  Json::Value::CZString str3(std::move(str2));
  JSONTEST_ASSERT_STRING_EQUAL("param", str3.data());
  Json::Value::CZString str4("other", 5,
                             Json::Value::CZString::duplicateOnCopy);
  Json::Value::CZString str5((str4)); // owning "other"
  // Move-assign owning "param" over owning "other": the old buffer is
  // released once and the new one adopted.
  str5 = std::move(str3);
  JSONTEST_ASSERT_STRING_EQUAL("param", str5.data());

  // Self-move-assignment on an owning CZString must not free and null its own
  // buffer (using an alias avoids -Wself-move on newer GCC/Clang).
  Json::Value::CZString selfSrc("keep", 4,
                                Json::Value::CZString::duplicateOnCopy);
  Json::Value::CZString selfOwned((selfSrc)); // owning "keep"
  Json::Value::CZString& selfAlias = selfOwned;
  selfOwned = std::move(selfAlias);
  JSONTEST_ASSERT(selfOwned.data() != JSONCPP_NULL);
  if (selfOwned.data() != JSONCPP_NULL) {
    JSONTEST_ASSERT_EQUAL(4u, selfOwned.length());
    JSONTEST_ASSERT_STRING_EQUAL("keep", selfOwned.data());
  }
#endif
}
#else
void ValueTest::runCZStringTests() {}
#endif // !defined(JSON_DLL)

JSONTEST_FIXTURE_LOCAL(ValueTest, CZStringCoverage) { runCZStringTests(); }

#if JSONCPP_CXX_STD_11
JSONTEST_FIXTURE_LOCAL(ValueTest, copyMoveArray) {
  Json::Value array;
  array.append("item1");
  array.append("item2");

  // Copy constructor (covers CZString(const CZString&) with index)
  Json::Value copy(array);
  JSONTEST_ASSERT_EQUAL(2u, copy.size());
  JSONTEST_ASSERT_EQUAL(Json::Value("item1"), copy[0]);
  JSONTEST_ASSERT_EQUAL(Json::Value("item2"), copy[1]);

  // Move constructor (covers CZString(CZString&&) with index)
  Json::Value moved(std::move(copy));
  JSONTEST_ASSERT_EQUAL(2u, moved.size());
  JSONTEST_ASSERT_EQUAL(Json::Value("item1"), moved[0]);
  JSONTEST_ASSERT_EQUAL(Json::Value("item2"), moved[1]);
}
#endif

JSONTEST_FIXTURE_LOCAL(ValueTest, copyPayloadKeepsCommentsAndOffsets) {
  // copyPayload() builds the copy before releasing the target, so a failing
  // allocation leaves it intact. The allocation failure itself cannot be
  // provoked here; the observable contract is pinned instead.
  Json::Value target(Json::objectValue);
  target["old"] = "x";
  target.setComment("// keep", Json::commentAfter);
  target.setOffsetStart(7);

  Json::Value source;
  source.append(1);
  source.append("two");

  target.copyPayload(source);
  JSONTEST_ASSERT(target.isArray());
  JSONTEST_ASSERT_EQUAL(2u, target.size());
  JSONTEST_ASSERT_EQUAL(Json::Value("two"), target[1]);
  JSONTEST_ASSERT(target.hasComment(Json::commentAfter));
  JSONTEST_ASSERT_EQUAL(7, target.getOffsetStart());
}

#if JSONCPP_CXX_STD_11
JSONTEST_FIXTURE_LOCAL(IteratorTest, members) {
  Json::Value j;
  j["k1"] = "a";
  j["k2"] = "b";

  std::vector<Json::String> keys;
  std::vector<Json::String> values;

  for (const auto& member : j.members()) {
    keys.push_back(member.name);
    values.push_back(member.value.asString());
  }
  JSONTEST_ASSERT((keys == std::vector<Json::String>{"k1", "k2"}));
  JSONTEST_ASSERT((values == std::vector<Json::String>{"a", "b"}));

  // Modification through the value reference
  for (const auto& member : j.members()) {
    member.value = "c";
  }
  JSONTEST_ASSERT(j["k1"].asString() == "c");

  // Const members
  const Json::Value& cj = j;
  keys.clear();
  values.clear();
  for (const auto& member : cj.members()) {
    keys.push_back(member.name);
    values.push_back(member.value.asString());
  }
  JSONTEST_ASSERT((keys == std::vector<Json::String>{"k1", "k2"}));
  JSONTEST_ASSERT((values == std::vector<Json::String>{"c", "c"}));
}
#endif

// No VersionNumbersMatch test: this fork keeps the upstream 00.11.0 tag, whose
// JSONCPP_VERSION_MAJOR is 00 and does not print back as "00.11.0".
class VersionTest : public JsonTest::TestCase {};

JSONTEST_FIXTURE_LOCAL(VersionTest, RuntimeVersionString) {
  JSONTEST_ASSERT_EQUAL(std::string(JSONCPP_VERSION_STRING),
                        std::string(Json::version()));
}

struct ParseWithStructuredErrorsTest : JsonTest::TestCase {
  void testErrors(
      const std::string& doc, bool success,
      const std::vector<Json::CharReader::StructuredError>& expectedErrors) {
    Json::CharReaderBuilder b;
    CharReaderPtr reader(b.newCharReader());
    Json::Value root;
    JSONTEST_ASSERT_EQUAL(success,
                          reader->parse(doc.data(), doc.data() + doc.length(),
                                        &root, JSONCPP_NULL));
    std::vector<Json::CharReader::StructuredError> actualErrors =
        reader->getStructuredErrors();
    delete reader;
    JSONTEST_ASSERT_EQUAL(expectedErrors.size(), actualErrors.size());
    for (std::size_t i = 0;
         i < actualErrors.size() && i < expectedErrors.size(); i++) {
      const Json::CharReader::StructuredError& a = actualErrors[i];
      const Json::CharReader::StructuredError& e = expectedErrors[i];
      JSONTEST_ASSERT_EQUAL(e.offset_start, a.offset_start);
      JSONTEST_ASSERT_EQUAL(e.offset_limit, a.offset_limit);
      JSONTEST_ASSERT_STRING_EQUAL(e.message, a.message);
    }
  }
};

JSONTEST_FIXTURE_LOCAL(ParseWithStructuredErrorsTest, success) {
  testErrors("{}", true, std::vector<Json::CharReader::StructuredError>());
}

JSONTEST_FIXTURE_LOCAL(ParseWithStructuredErrorsTest, singleError) {
  std::vector<Json::CharReader::StructuredError> expected;
  Json::CharReader::StructuredError e;
  e.offset_start = 2;
  e.offset_limit = 3;
  e.message = "Missing '}' or object member name";
  expected.push_back(e);
  testErrors("{ 1 : 2 }", false, expected);
}

// The fuzz entry point must really vary the reader settings: nine keys once
// carried a trailing underscore and were silently ignored (upstream #1730).
// validate() inside the harness now aborts on a misspelled key, and a tiny
// stackLimit makes the depth-limit path reachable.
JSONTEST_FIXTURE_LOCAL(FuzzTest, allSettingsAndSmallStackLimit) {
  // Settings header: bits 0..11 set, stackLimit = 0x0F; payload nests deeper.
  const unsigned char allOn[] = {
      0xFF, 0xFF, 0x0F, 0x00, '[', '[', '[', '[', '[', '[', '[', '[',
      '[',  '[',  '[',  '[',  '[', '[', '[', '[', '1', ']', ']', ']',
      ']',  ']',  ']',  ']',  ']', ']', ']', ']', ']', ']', ']', ']'};
  JSONTEST_ASSERT_EQUAL(
      0, LLVMFuzzerTestOneInput(allOn, sizeof(allOn) / sizeof(allOn[0])));

  // No settings header at all: the input is shorter than the header.
  const unsigned char tiny[] = {'{', '}'};
  JSONTEST_ASSERT_EQUAL(0, LLVMFuzzerTestOneInput(tiny, 2));

  // Single quotes enabled (bit 5) with a double quote inside the string.
  const unsigned char singleQuotes[] = {0x20, 0x00, 0x00, 0x00, '{',
                                        '\'', 'a',  '"',  'b',  '\'',
                                        ':',  '\'', 'c',  '\'', '}'};
  JSONTEST_ASSERT_EQUAL(
      0, LLVMFuzzerTestOneInput(singleQuotes, sizeof(singleQuotes)));
}

JSONTEST_FIXTURE_LOCAL(FuzzTest, writerSettingsSeed) {
  // Header bits 12..15 and 26..27 enable the boolean StreamWriter settings
  // and bits 28..31 select a non-zero precision, so the fuzzer's writer path
  // is exercised even with a short run.
  const unsigned char writerSettings[] = {
      0x00, 0xF0, 0x00, 0xFC, '{', '"', 'a', '"', ':', '[', '1', ',',
      't',  'r',  'u',  'e',  ',', 'n', 'u', 'l', 'l', ']', '}'};
  JSONTEST_ASSERT_EQUAL(
      0, LLVMFuzzerTestOneInput(writerSettings, sizeof(writerSettings)));
}

// ---------------------------------------------------------------------------
// Regression tests for the local fixes made after the 2026-12-05 security
// review. Each one failed before its fix.
// ---------------------------------------------------------------------------

JSONTEST_FIXTURE_LOCAL(CharReaderTest, singleQuotedStringKeepsDoubleQuote) {
  // A '"' is an ordinary character inside '...'. It used to terminate the
  // string, so both the key and the value below were silently truncated.
  Json::CharReaderBuilder b;
  b.settings_["allowSingleQuotes"] = true;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;
  const char doc[] =
      "{'a\"b': 'c\"d', 'x': 'y', 'k\"': 'v\\\"w', 'e': 'f\\\\g'}";
  const bool ok = reader->parse(doc, doc + std::strlen(doc), &root, &errs);
  delete reader;
  JSONTEST_ASSERT(ok);
  JSONTEST_ASSERT_STRING_EQUAL("", errs);
  JSONTEST_ASSERT_EQUAL(4u, root.size());
  JSONTEST_ASSERT_STRING_EQUAL("c\"d", root["a\"b"].asString());
  JSONTEST_ASSERT_STRING_EQUAL("v\"w", root["k\""].asString());
  JSONTEST_ASSERT_STRING_EQUAL("f\\g", root["e"].asString());
  JSONTEST_ASSERT(!root.isMember("a"));
  JSONTEST_ASSERT(!root.isMember("k"));
}

JSONTEST_FIXTURE_LOCAL(CharReaderTest, embeddedNulIsNotEndOfStream) {
  // getNextChar() yields 0 both at the end and for a NUL byte. A NUL inside
  // the buffer used to end the document, hiding everything after it from
  // failIfExtra (former review-report II.5, see UPSTREAM-BACKPORTS.md).
  Json::CharReaderBuilder b;
  b.settings_["failIfExtra"] = true;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;

  const char trailing[] = "{\"a\":1}\0garbage";
  JSONTEST_ASSERT(
      !reader->parse(trailing, trailing + sizeof(trailing) - 1, &root, &errs));
  JSONTEST_ASSERT_STRING_EQUAL(
      "* Line 1, Column 8\n  Extra non-whitespace after JSON value.\n", errs);

  const char trailingNul[] = "{\"a\":1}\0";
  JSONTEST_ASSERT(!reader->parse(
      trailingNul, trailingNul + sizeof(trailingNul) - 1, &root, &errs));

  // Anywhere inside the document it is a plain syntax error, whatever the
  // settings.
  const char inside[] = "{\"a\":1\0, \"b\":2}";
  b.settings_["failIfExtra"] = false;
  CharReaderPtr lenient(b.newCharReader());
  JSONTEST_ASSERT(
      !lenient->parse(inside, inside + sizeof(inside) - 1, &root, &errs));
  JSONTEST_ASSERT_STRING_EQUAL(
      "* Line 1, Column 7\n  Missing ',' or '}' in object declaration\n", errs);
  delete reader;
  delete lenient;

  // The deprecated Reader shares the tokenizer and the fix. It has no
  // failIfExtra and ignores trailing content, so the NUL sits inside.
  const char legacyDoc[] = "{\"a\":1\0, \"b\":2}";
  Json::Reader legacy;
  Json::Value legacyRoot;
  JSONTEST_ASSERT(!legacy.parse(legacyDoc, legacyDoc + sizeof(legacyDoc) - 1,
                                legacyRoot, false));
  JSONTEST_ASSERT(!legacy.getFormattedErrorMessages().empty());
}

JSONTEST_FIXTURE_LOCAL(CharReaderTest, trailingSlashStarSlashIsUnterminated) {
  // "/*/" is "/*" followed by nothing: the final '/' may not close a comment
  // that has no body (former review-report L1, see UPSTREAM-BACKPORTS.md).
  Json::CharReaderBuilder b;
  b.settings_["failIfExtra"] = true;
  CharReaderPtr reader(b.newCharReader());
  Json::Value root;
  Json::String errs;

  const char* const bad[] = {"1 /*/", "/*/", "[1 /*/]", "{\"a\":1 /*/}"};
  for (int i = 0; i < 4; ++i) {
    const char* doc = bad[i];
    errs.clear();
    JSONTEST_ASSERT(!reader->parse(doc, doc + std::strlen(doc), &root, &errs));
    JSONTEST_ASSERT(!errs.empty());
  }
  // A real comment body is still accepted.
  const char* const good[] = {"1 /**/", "1 /*x*/", "1 /*x**/", "[1 /*x*/]"};
  for (int i = 0; i < 4; ++i) {
    const char* doc = good[i];
    JSONTEST_ASSERT(reader->parse(doc, doc + std::strlen(doc), &root, &errs));
    JSONTEST_ASSERT_STRING_EQUAL("", errs);
  }
  delete reader;

  // The deprecated Reader ignores trailing content, so the comment sits
  // inside the array.
  Json::Reader legacy;
  Json::Value legacyRoot;
  JSONTEST_ASSERT(!legacy.parse(std::string("[1 /*/]"), legacyRoot, false));
  JSONTEST_ASSERT(legacy.parse(std::string("[1 /**/]"), legacyRoot, false));
}

// No "comment between key and colon" test: upstream deliberately reports
// "Missing ':'" there (CharReaderTest/parseComment, upstream #1502) and this
// fork keeps that behaviour.

#if JSONCPP_CXX_STD_11
JSONTEST_FIXTURE_LOCAL(ValueTest, insertMoveOfOwnElement) {
  // The moved-from value may be an element of the same array; the shift used
  // to overwrite it before it was stored (former review-report L5, see
  // UPSTREAM-BACKPORTS.md).
  Json::Value array;
  array.append("zero");
  array.append("one");
  array.append("two");
  JSONTEST_ASSERT(array.insert(0, std::move(array[2])));
  JSONTEST_ASSERT_EQUAL(4u, array.size());
  JSONTEST_ASSERT_STRING_EQUAL("two", array[0].asString());
  JSONTEST_ASSERT_STRING_EQUAL("zero", array[1].asString());
  JSONTEST_ASSERT_STRING_EQUAL("one", array[2].asString());
  // The source element was moved from.
  JSONTEST_ASSERT(array[3].isNull());

  Json::Value middle;
  middle.append("a");
  middle.append("b");
  JSONTEST_ASSERT(middle.insert(1, std::move(middle[0])));
  JSONTEST_ASSERT_EQUAL(3u, middle.size());
  JSONTEST_ASSERT(middle[0].isNull());
  JSONTEST_ASSERT_STRING_EQUAL("a", middle[1].asString());
  JSONTEST_ASSERT_STRING_EQUAL("b", middle[2].asString());

  // The lvalue overload still copies and leaves the source in place.
  Json::Value copied;
  copied.append("x");
  copied.append("y");
  JSONTEST_ASSERT(copied.insert(0, copied[1]));
  JSONTEST_ASSERT_EQUAL(3u, copied.size());
  JSONTEST_ASSERT_STRING_EQUAL("y", copied[0].asString());
  JSONTEST_ASSERT_STRING_EQUAL("y", copied[2].asString());

  // An out-of-range index still fails and leaves the array untouched.
  Json::Value untouched(Json::arrayValue);
  untouched.append(1);
  JSONTEST_ASSERT(!untouched.insert(5, std::move(untouched[0])));
  JSONTEST_ASSERT_EQUAL(1u, untouched.size());
  JSONTEST_ASSERT_EQUAL(1, untouched[0].asInt());
}
#endif

JSONTEST_FIXTURE_LOCAL(ValueTest, insertCopyOfOwnElement) {
  // Active in C++03 as well as C++11+: copying an element from the same array
  // must preserve its value even though shifting moves elements upward.
  Json::Value array(Json::arrayValue);
  array.append("zero");
  array.append("one");
  array.append("two");
  JSONTEST_ASSERT(array.insert(0, array[2]));
  JSONTEST_ASSERT_EQUAL(4u, array.size());
  JSONTEST_ASSERT_STRING_EQUAL("two", array[0].asString());
  JSONTEST_ASSERT_STRING_EQUAL("zero", array[1].asString());
  JSONTEST_ASSERT_STRING_EQUAL("one", array[2].asString());
  JSONTEST_ASSERT_STRING_EQUAL("two", array[3].asString());

  Json::Value pair(Json::arrayValue);
  pair.append("x");
  pair.append("y");
  JSONTEST_ASSERT(pair.insert(0, pair[1]));
  JSONTEST_ASSERT_EQUAL(3u, pair.size());
  JSONTEST_ASSERT_STRING_EQUAL("y", pair[0].asString());
  JSONTEST_ASSERT_STRING_EQUAL("x", pair[1].asString());
  JSONTEST_ASSERT_STRING_EQUAL("y", pair[2].asString());

  Json::Value untouched(Json::arrayValue);
  untouched.append(1);
  JSONTEST_ASSERT(!untouched.insert(5, untouched[0]));
  JSONTEST_ASSERT_EQUAL(1u, untouched.size());
  JSONTEST_ASSERT_EQUAL(1, untouched[0].asInt());
}

JSONTEST_FIXTURE_LOCAL(ValueTest, pathIndexOverflowIsOutOfRange) {
  // "4294967296" used to wrap around to 0 and address the first element.
  Json::Value root(Json::arrayValue);
  root.append("zero");
  root.append("one");
  JSONTEST_ASSERT_STRING_EQUAL("one",
                               Json::Path("[1]").resolve(root).asString());
  JSONTEST_ASSERT(Json::Path("[4294967296]").resolve(root).isNull());
  JSONTEST_ASSERT(Json::Path("[4294967297]").resolve(root).isNull());
  JSONTEST_ASSERT_STRING_EQUAL("dflt", Json::Path("[99999999999]")
                                           .resolve(root, Json::Value("dflt"))
                                           .asString());
  // Building such a path must fail instead of materializing 2^32 nulls.
#if JSON_USE_EXCEPTION
  bool threw = false;
  try {
    Json::Path("[4294967296]").make(root);
  } catch (const Json::LogicError&) {
    threw = true;
  }
  JSONTEST_ASSERT(threw);
#endif
  JSONTEST_ASSERT_EQUAL(2u, root.size());
}

#if !JSON_USE_EXCEPTION
namespace {
Json::String noExcProbeExePath;

// Child-side entry for --noexc-abort-probe: run one operation that must abort
// when JSON_USE_EXCEPTION=0. Reaching the final return 0 means it did not
// abort, which fails the parent test.
int runNoExcAbortProbe(const char* name) {
#if defined(_MSC_VER)
  _set_abort_behavior(0, _WRITE_ABORT_MSG);
  _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
  _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
  if (std::strcmp(name, "path-index-overflow") == 0) {
    Json::Value root(Json::arrayValue);
    Json::Path("[4294967296]").make(root);
  } else if (std::strcmp(name, "path-index-on-nonarray") == 0) {
    Json::Value root(42);
    Json::Path("[0]").make(root);
  } else if (std::strcmp(name, "path-key-on-nonobject") == 0) {
    Json::Value root(Json::arrayValue);
    Json::Path(".key").make(root);
  } else if (std::strcmp(name, "istream-syntax-error") == 0) {
    Json::Value root;
    std::istringstream iss("{ bad json");
    iss >> root;
  } else if (std::strcmp(name, "writer-bad-commentstyle") == 0) {
    Json::StreamWriterBuilder b;
    b["commentStyle"] = "Bogus";
    Json::StreamWriter* w = b.newStreamWriter();
    delete w;
  } else if (std::strcmp(name, "int64-out-of-range") == 0) {
    Json::Value v(9223372036854775808.0);
    v.asInt64();
  } else if (std::strcmp(name, "uint64-out-of-range") == 0) {
    Json::Value v(18446744073709551616.0);
    v.asUInt64();
  } else if (std::strcmp(name, "asCString-on-int") == 0) {
    Json::Value v(42);
    v.asCString();
  } else if (std::strcmp(name, "index-array-on-int") == 0) {
    Json::Value v(42);
    v[0];
  }
  return 0;
}
} // namespace

struct NoExceptionsTest : JsonTest::TestCase {
  // Spawns this executable in probe mode with stderr redirected to a file.
  // assert()/abort() failures are checked as a non-zero exit status; stderr
  // content is checked only when expectedStderr is non-null (throwRuntimeError
  // and throwLogicError print their message in every configuration, whereas
  // assert() output disappears under NDEBUG).
  void expectAbort(const char* probe, const char* expectedStderr) {
    const std::string errFile =
        std::string("noexc_probe_stderr_") + probe + ".log";
    std::remove(errFile.c_str());
    std::string cmd = "\"";
    cmd += noExcProbeExePath.c_str();
    cmd += "\" --noexc-abort-probe ";
    cmd += probe;
    cmd += " ";
    cmd += errFile;
#if defined(_WIN32)
    // cmd /c strips the extra outer quotes and keeps the quoted exe path.
    cmd = "\"" + cmd + "\"";
#endif
    const int rc = std::system(cmd.c_str());

    std::ifstream in(errFile.c_str(), std::ios::in | std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    const std::string errText = ss.str();
    in.close();
    std::remove(errFile.c_str());

    JSONTEST_ASSERT(rc != 0)
        << "probe " << probe << " exited normally instead of aborting";
    if (expectedStderr != JSONCPP_NULL) {
      JSONTEST_ASSERT(errText.find(expectedStderr) != std::string::npos)
          << "probe " << probe << " stderr was: " << errText;
    }
  }
};

JSONTEST_FIXTURE_LOCAL(NoExceptionsTest, legacyStackLimitReturnsError) {
  // Reader (legacy) has the same JSON_USE_EXCEPTION=0 branch as CharReader.
  Json::Reader reader;
  Json::Value root;
  Json::String doc;
  for (int i = 0; i < 300; ++i)
    doc += '[';
  for (int i = 0; i < 300; ++i)
    doc += ']';
  JSONTEST_ASSERT(!reader.parse(doc, root, false));
  JSONTEST_ASSERT(reader.getFormattedErrorMessages().find(
                      "Exceeded stackLimit in readValue().") !=
                  std::string::npos);
}

JSONTEST_FIXTURE_LOCAL(NoExceptionsTest, pathMakeErrorsAbort) {
  expectAbort("path-index-overflow", "Path::make: array index out of range");
  expectAbort("path-index-on-nonarray", "non-array node where an array index");
  expectAbort("path-key-on-nonobject", "non-object node where an object key");
}

JSONTEST_FIXTURE_LOCAL(NoExceptionsTest, ioAndWriterErrorsAbort) {
  // operator>>(istream&, Value&) reports parse failure through
  // throwRuntimeError.
  expectAbort("istream-syntax-error", "Missing '}' or object member name");
  expectAbort("writer-bad-commentstyle",
              "commentStyle must be 'All' or 'None'");
}

JSONTEST_FIXTURE_LOCAL(NoExceptionsTest,
                       preconditionFailuresAbortEvenInNDebug) {
  expectAbort("int64-out-of-range", JSONCPP_NULL);
  expectAbort("uint64-out-of-range", JSONCPP_NULL);
  expectAbort("asCString-on-int", JSONCPP_NULL);
  expectAbort("index-array-on-int", JSONCPP_NULL);
}
#endif // !JSON_USE_EXCEPTION

int main(int argc, const char* argv[]) {
#if defined(_MSC_VER) && defined(_DEBUG)
  _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
  _CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_FILE | _CRTDBG_MODE_DEBUG);
  _CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDERR);
#endif
#if !JSON_USE_EXCEPTION
  if (argc >= 4 && std::strcmp(argv[1], "--noexc-abort-probe") == 0) {
    if (!std::freopen(argv[3], "w", stderr))
      return 0; // redirection failure -> report non-abort to parent
    return runNoExcAbortProbe(argv[2]);
  }
  if (argc > 0 && argv[0] != JSONCPP_NULL)
    noExcProbeExePath = argv[0];
#endif
  JsonTest::Runner runner;

  for (unsigned int index = 0; index < local_.size(); ++index) {
    JsonTest::TestCaseFactory local = local_[index];
    runner.add(local);
  }

  return runner.runCommandLine(argc, argv);
}
#if JSONCPP_CXX_STD_11
struct MemberTemplateAs : JsonTest::TestCase {
  template <typename T, typename F>
  JsonTest::TestResult& EqEval(T v, F f) const {
    const Json::Value j = v;
    return JSONTEST_ASSERT_EQUAL(j.as<T>(), f(j));
  }
};

JSONTEST_FIXTURE_LOCAL(MemberTemplateAs, BehavesSameAsNamedAs) {
  const Json::Value jstr = "hello world";
  JSONTEST_ASSERT_STRING_EQUAL(jstr.as<const char*>(), jstr.asCString());
  JSONTEST_ASSERT_STRING_EQUAL(jstr.as<Json::String>(), jstr.asString());
  EqEval(Json::Int(64), [](const Json::Value& j) { return j.asInt(); });
  EqEval(Json::UInt(64), [](const Json::Value& j) { return j.asUInt(); });
#if defined(JSON_HAS_INT64)
  EqEval(Json::Int64(64), [](const Json::Value& j) { return j.asInt64(); });
  EqEval(Json::UInt64(64), [](const Json::Value& j) { return j.asUInt64(); });
#endif // if defined(JSON_HAS_INT64)
  EqEval(Json::LargestInt(64),
         [](const Json::Value& j) { return j.asLargestInt(); });
  EqEval(Json::LargestUInt(64),
         [](const Json::Value& j) { return j.asLargestUInt(); });

  EqEval(69.69f, [](const Json::Value& j) { return j.asFloat(); });
  EqEval(69.69, [](const Json::Value& j) { return j.asDouble(); });
  EqEval(false, [](const Json::Value& j) { return j.asBool(); });
  EqEval(true, [](const Json::Value& j) { return j.asBool(); });
}
#endif // JSONCPP_CXX_STD_11
class MemberTemplateIs : public JsonTest::TestCase {};

JSONTEST_FIXTURE_LOCAL(MemberTemplateIs, BehavesSameAsNamedIs) {
  const Json::Value values[] = {true, 142, 40.63, "hello world"};
  for (size_t index = 0; index < sizeof(values) / sizeof(values[0]); index++) {
    const Json::Value& j = values[index];
    JSONTEST_ASSERT_EQUAL(j.is<bool>(), j.isBool());
    JSONTEST_ASSERT_EQUAL(j.is<Json::Int>(), j.isInt());
    JSONTEST_ASSERT_EQUAL(j.is<Json::Int64>(), j.isInt64());
    JSONTEST_ASSERT_EQUAL(j.is<Json::UInt>(), j.isUInt());
    JSONTEST_ASSERT_EQUAL(j.is<Json::UInt64>(), j.isUInt64());
    JSONTEST_ASSERT_EQUAL(j.is<double>(), j.isDouble());
    JSONTEST_ASSERT_EQUAL(j.is<Json::String>(), j.isString());
  }
}

// ---------------------------------------------------------------------------
// Deterministic property tests: generated JSON values must survive every
// writer/reader path, and random mutations of valid documents must never make
// an accepted value un-serializable. These run under the sanitizer CI jobs and
// under every compatibility gate that compiles the unit test executable.
// ---------------------------------------------------------------------------

static unsigned int propertyNextRandom(unsigned int& state) {
  state = state * 1664525u + 1013904223u;
  return state;
}

static Json::String propertyRandomString(unsigned int& state) {
  const char* const pieces[] = {"",
                                "a",
                                "Z",
                                "hello",
                                " ",
                                "\"",
                                "\\",
                                "/",
                                "\b",
                                "\f",
                                "\n",
                                "\r",
                                "\t",
                                "\x01",
                                "\x1f",
                                "caf\xc3\xa9",
                                "\xe4\xb8\xad\xe6\x96\x87",
                                "\xf0\x9f\x98\x80",
                                "\xe2\x80\xa8",
                                "\xe2\x80\xa9",
                                "<>&"};
  const unsigned int pieceCount =
      static_cast<unsigned int>(sizeof(pieces) / sizeof(pieces[0]));
  Json::String result;
  const unsigned int count = propertyNextRandom(state) % 5u;
  for (unsigned int i = 0; i < count; ++i) {
    result += pieces[propertyNextRandom(state) % pieceCount];
  }
  if ((propertyNextRandom(state) & 7u) == 0u) {
    result.push_back('\0');
    result += "nul";
  }
  return result;
}

static Json::Value propertyRandomNumber(unsigned int& state) {
  const int ints[] = {0, 1, -1, 42, -42, kint32max, kint32min};
  const double doubles[] = {0.0,
                            -0.0,
                            0.1,
                            -2.25,
                            1.5,
                            1234.56789,
                            3.141592653589793,
                            1e22,
                            1e-22,
                            1e300,
                            1e-300,
                            std::numeric_limits<double>::min(),
                            std::numeric_limits<double>::max()};
  switch (propertyNextRandom(state) % 4u) {
  case 0:
    return Json::Value(
        ints[propertyNextRandom(state) % (sizeof(ints) / sizeof(ints[0]))]);
  case 1:
    return Json::Value(doubles[propertyNextRandom(state) %
                               (sizeof(doubles) / sizeof(doubles[0]))]);
#if defined(JSON_HAS_INT64)
  case 2: {
    // Values above maxLargestInt are uintValue in both reader paths.
    const Json::UInt64 uints[] = {Json::UInt64(kint64max) + 1,
                                  Json::UInt64(kint64max) + 2, kuint64max};
    return Json::Value(
        uints[propertyNextRandom(state) % (sizeof(uints) / sizeof(uints[0]))]);
  }
  case 3: {
    // Negative values below minInt are intValue, matching decodeNumber().
    const Json::Int64 ints64[] = {kint64min, -Json::Int64(kint32max) - 2,
                                  -Json::Int64(1000000000) * 1000};
    return Json::Value(ints64[propertyNextRandom(state) %
                              (sizeof(ints64) / sizeof(ints64[0]))]);
  }
#else
  case 2:
  case 3:
    return Json::Value(
        ints[propertyNextRandom(state) % (sizeof(ints) / sizeof(ints[0]))]);
#endif
  }
  return Json::Value(0);
}

static Json::Value propertyRandomValue(unsigned int& state, int depth) {
  const unsigned int maxScalar = 4u;
  const unsigned int choice =
      propertyNextRandom(state) % (depth > 0 ? 7u : maxScalar);
  switch (choice) {
  case 0:
    return Json::Value(Json::nullValue);
  case 1:
    return Json::Value((propertyNextRandom(state) & 1u) != 0u);
  case 2:
    return propertyRandomNumber(state);
  case 3:
    return Json::Value(propertyRandomString(state));
  case 4: {
    Json::Value array(Json::arrayValue);
    const unsigned int count = propertyNextRandom(state) % 4u;
    for (unsigned int i = 0; i < count; ++i) {
      array.append(propertyRandomValue(state, depth - 1));
    }
    return array;
  }
  case 5: {
    const char* const keys[] = {"",
                                "a",
                                "key",
                                "key with space",
                                "quote\"",
                                "back\\slash",
                                "line\nbreak",
                                "caf\xc3\xa9",
                                "\xe4\xb8\xad"};
    const unsigned int keyCount =
        static_cast<unsigned int>(sizeof(keys) / sizeof(keys[0]));
    Json::Value object(Json::objectValue);
    for (unsigned int i = 0; i < keyCount; ++i) {
      if ((propertyNextRandom(state) % 3u) == 0u) {
        object[keys[i]] = propertyRandomValue(state, depth - 1);
      }
    }
    if ((propertyNextRandom(state) & 7u) == 0u) {
      Json::String nulKey("zero");
      nulKey.push_back('\0');
      nulKey += "key";
      object[nulKey] = propertyRandomValue(state, depth - 1);
    }
    return object;
  }
  default: {
    Json::Value array(Json::arrayValue);
    array.append(Json::Value(Json::nullValue));
    array.append(Json::Value("edge"));
    return array;
  }
  }
}

static bool propertyValuesEqual(const Json::Value& left,
                                const Json::Value& right,
                                Json::String& reason) {
  if (left.type() != right.type()) {
    Json::OStringStream oss;
    oss << "type mismatch: " << left.type() << " vs " << right.type();
    reason = oss.str();
    return false;
  }
  switch (left.type()) {
  case Json::nullValue:
    return true;
  case Json::intValue:
    if (left.asLargestInt() != right.asLargestInt()) {
      reason = "int value mismatch";
      return false;
    }
    return true;
  case Json::uintValue:
    if (left.asLargestUInt() != right.asLargestUInt()) {
      reason = "uint value mismatch";
      return false;
    }
    return true;
  case Json::realValue: {
    const double l = left.asDouble();
    const double r = right.asDouble();
    if (l != l && r != r) // both NaN
      return true;
    if (std::memcmp(&l, &r, sizeof(double)) != 0) {
      reason = "double bit mismatch";
      return false;
    }
    return true;
  }
  case Json::booleanValue:
    if (left.asBool() != right.asBool()) {
      reason = "bool value mismatch";
      return false;
    }
    return true;
  case Json::stringValue:
    if (left.asString() != right.asString()) {
      reason = "string value mismatch";
      return false;
    }
    return true;
  case Json::arrayValue: {
    if (left.size() != right.size()) {
      reason = "array size mismatch";
      return false;
    }
    Json::Value::const_iterator lit = left.begin();
    const Json::Value::const_iterator lend = left.end();
    Json::Value::const_iterator rit = right.begin();
    for (; lit != lend; ++lit, ++rit) {
      if (!propertyValuesEqual(*lit, *rit, reason)) {
        reason = "array element differ: " + reason;
        return false;
      }
    }
    return true;
  }
  case Json::objectValue: {
    if (left.size() != right.size()) {
      reason = "object member names mismatch";
      return false;
    }
    Json::Value::const_iterator lit = left.begin();
    const Json::Value::const_iterator lend = left.end();
    Json::Value::const_iterator rit = right.begin();
    const Json::Value::const_iterator rend = right.end();
    for (; lit != lend && rit != rend; ++lit, ++rit) {
      if (lit.name() != rit.name()) {
        reason = "object member names mismatch";
        return false;
      }
      if (!propertyValuesEqual(*lit, *rit, reason)) {
        reason = "object member differ: " + reason;
        return false;
      }
    }
    return true;
  }
  default:
    reason = "unexpected Value type";
    return false;
  }
}

static bool propertyParseWithBuilder(const Json::String& text,
                                     const Json::CharReaderBuilder& builder,
                                     Json::Value& root, Json::String& errs) {
  Json::CharReader* reader = builder.newCharReader();
  bool ok = false;
#if JSON_USE_EXCEPTION
  try {
    ok = reader->parse(text.data(), text.data() + text.size(), &root, &errs);
  } catch (const Json::Exception& e) {
    errs = e.what();
  }
#else
  ok = reader->parse(text.data(), text.data() + text.size(), &root, &errs);
#endif
  delete reader;
  return ok;
}

static bool propertyLegacyParse(const Json::Features& features,
                                const Json::String& text, Json::Value& root,
                                Json::String& errs) {
  Json::Reader reader(features);
  const bool ok =
      reader.parse(text.data(), text.data() + text.size(), root, false);
  if (!ok)
    errs = reader.getFormattedErrorMessages();
  return ok;
}

static void propertyMutateString(Json::String& text, unsigned int& state) {
  const char* const tokens[] = {
      "{",  "}",   "[",        "]",         ",",   ":",    "\"", "\\", "/",
      "//", "/*",  "*/",       "'",         "+",   "-",    "e",  ".",  "0",
      "9",  "NaN", "Infinity", "-Infinity", "\\u", "[1,]", "nul"};
  const unsigned int tokenCount =
      static_cast<unsigned int>(sizeof(tokens) / sizeof(tokens[0]));
  const unsigned int op = propertyNextRandom(state) % 8u;
  if (op == 0 && !text.empty()) {
    const Json::String::size_type pos = propertyNextRandom(state) % text.size();
    text.erase(pos, 1);
  } else if (op == 1) {
    const Json::String::size_type pos =
        propertyNextRandom(state) % (text.size() + 1);
    text.insert(pos, 1, static_cast<char>(propertyNextRandom(state) & 0xFFu));
  } else if (op == 2 && !text.empty()) {
    const Json::String::size_type pos = propertyNextRandom(state) % text.size();
    text[pos] = static_cast<char>(propertyNextRandom(state) & 0xFFu);
  } else if (op == 3 && !text.empty()) {
    text.resize(propertyNextRandom(state) % text.size());
  } else if (op == 4 && !text.empty()) {
    const Json::String::size_type start =
        propertyNextRandom(state) % text.size();
    const Json::String::size_type length =
        propertyNextRandom(state) % (text.size() - start + 1);
    if (length > 0) {
      const Json::String piece = text.substr(start, length);
      const Json::String::size_type pos =
          propertyNextRandom(state) % (text.size() + 1);
      text.insert(pos, piece);
    }
  } else if (op == 5) {
    const Json::String::size_type pos =
        propertyNextRandom(state) % (text.size() + 1);
    text.insert(pos, tokens[propertyNextRandom(state) % tokenCount]);
  } else if (op == 6) {
    const Json::String::size_type pos =
        propertyNextRandom(state) % (text.size() + 1);
    text.insert(pos, 1, '\0');
  } else {
    text.push_back(static_cast<char>(propertyNextRandom(state) & 0xFFu));
  }
  if (text.size() > 4096)
    text.resize(4096);
}

struct PropertyTest : JsonTest::TestCase {};

JSONTEST_FIXTURE_LOCAL(PropertyTest, roundTripRandomValues) {
  unsigned int state = 0x9E3779B9u;
  Json::CharReaderBuilder defaultBuilder;
  defaultBuilder.settings_["collectComments"] = false;
  Json::CharReaderBuilder strictBuilder;
  strictBuilder.strictMode(&strictBuilder.settings_);
  strictBuilder.settings_["collectComments"] = false;
  const char* const labels[4] = {"default", "strict", "legacy",
                                 "legacy strict"};
  for (unsigned int iteration = 0; iteration < 80; ++iteration) {
    const Json::Value original = propertyRandomValue(state, 4);

    Json::String documents[5];
    {
      Json::StreamWriterBuilder builder;
      builder.settings_["indentation"] = "";
      builder.settings_["commentStyle"] = "None";
      documents[0] = Json::writeString(builder, original);
    }
    {
      Json::StreamWriterBuilder builder;
      builder.settings_["indentation"] = "  ";
      builder.settings_["commentStyle"] = "None";
      builder.settings_["emitUTF8"] = true;
      documents[1] = Json::writeString(builder, original);
    }
    {
      Json::StreamWriterBuilder builder;
      documents[2] = Json::writeString(builder, original);
    }
    {
      Json::StyledWriter writer;
      documents[3] = writer.write(original);
    }
    {
      Json::StyledStreamWriter writer;
      Json::OStringStream oss;
      writer.write(oss, original);
      documents[4] = oss.str();
    }

    for (unsigned int d = 0; d < 5; ++d) {
      for (int kind = 0; kind < 4; ++kind) {
        // strict (1) and legacy strict (3) only apply to arrays/objects.
        if ((kind & 1) != 0 && !original.isObject() && !original.isArray()) {
          continue;
        }
        Json::Value parsed;
        Json::String errs;
        bool ok = false;
        if (kind < 2) {
          ok = propertyParseWithBuilder(
              documents[d], kind == 0 ? defaultBuilder : strictBuilder, parsed,
              errs);
        } else {
          ok = propertyLegacyParse(kind == 2 ? Json::Features::all()
                                             : Json::Features::strictMode(),
                                   documents[d], parsed, errs);
        }
        const char* const label = labels[kind];
        JSONTEST_ASSERT(ok) << "iteration " << iteration << " doc " << d << " "
                            << label << " parse failed: " << errs;
        if (ok) {
          Json::String reason;
          const bool same = propertyValuesEqual(original, parsed, reason);
          JSONTEST_ASSERT(same)
              << "iteration " << iteration << " doc " << d << " " << label
              << " roundtrip mismatch: " << reason;
        }
      }
    }
  }
}

JSONTEST_FIXTURE_LOCAL(PropertyTest, mutatedInputsKeepValueInvariants) {
  unsigned int state = 0x5A17C0DEu;
  unsigned int accepted = 0;
  for (unsigned int iteration = 0; iteration < 180; ++iteration) {
    Json::Value seed = propertyRandomValue(state, 3);
    Json::StreamWriterBuilder seedWriter;
    seedWriter.settings_["indentation"] = "";
    seedWriter.settings_["commentStyle"] = "None";
    Json::String input = Json::writeString(seedWriter, seed);
    const unsigned int mutationCount = 1u + propertyNextRandom(state) % 4u;
    for (unsigned int m = 0; m < mutationCount; ++m) {
      propertyMutateString(input, state);
    }

    const unsigned int flags = propertyNextRandom(state);
    Json::CharReaderBuilder readerBuilder;
    readerBuilder.settings_["failIfExtra"] = (flags & (1u << 0)) != 0u;
    readerBuilder.settings_["allowComments"] = (flags & (1u << 1)) != 0u;
    readerBuilder.settings_["strictRoot"] = (flags & (1u << 2)) != 0u;
    readerBuilder.settings_["allowDroppedNullPlaceholders"] =
        (flags & (1u << 3)) != 0u;
    readerBuilder.settings_["allowNumericKeys"] = (flags & (1u << 4)) != 0u;
    readerBuilder.settings_["allowSingleQuotes"] = (flags & (1u << 5)) != 0u;
    readerBuilder.settings_["skipBom"] = (flags & (1u << 6)) != 0u;
    readerBuilder.settings_["rejectDupKeys"] = (flags & (1u << 7)) != 0u;
    readerBuilder.settings_["allowSpecialFloats"] = (flags & (1u << 8)) != 0u;
    readerBuilder.settings_["collectComments"] = (flags & (1u << 9)) != 0u;
    readerBuilder.settings_["allowTrailingCommas"] = (flags & (1u << 10)) != 0u;
    if ((flags & (1u << 11)) != 0u) {
      readerBuilder.settings_["stackLimit"] = 1u + ((flags >> 16) & 0x3Fu);
    }
    JSONTEST_ASSERT(readerBuilder.validate(JSONCPP_NULL));

    Json::Value root;
    Json::String errs;
    const bool ok = propertyParseWithBuilder(input, readerBuilder, root, errs);
    if (ok) {
      ++accepted;
      Json::StreamWriterBuilder writerBuilder;
      writerBuilder.settings_["commentStyle"] = "None";
      writerBuilder.settings_["indentation"] = "";
      writerBuilder.settings_["useSpecialFloats"] = true;
      const Json::String dumped = Json::writeString(writerBuilder, root);
      Json::CharReaderBuilder reparseBuilder;
      reparseBuilder.settings_["allowSpecialFloats"] = true;
      reparseBuilder.settings_["collectComments"] = false;
      Json::Value reparsed;
      Json::String reparsedErrs;
      const bool reparsedOk = propertyParseWithBuilder(dumped, reparseBuilder,
                                                       reparsed, reparsedErrs);
      JSONTEST_ASSERT(reparsedOk)
          << "iteration " << iteration
          << " rewritten accepted value failed to parse: " << reparsedErrs;
    }

    Json::Value legacyRoot;
    Json::String legacyErrs;
    const Json::Features legacyFeatures = ((flags >> 20) & 1u) != 0u
                                              ? Json::Features::strictMode()
                                              : Json::Features::all();
    propertyLegacyParse(legacyFeatures, input, legacyRoot, legacyErrs);
  }
  JSONTEST_ASSERT(accepted > 0);
}

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
