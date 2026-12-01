// Gate: floating-point parsing must be bit-exact with strtod().
//
// Compiles on every supported toolchain (C++98 / VS2005 included). The
// literals below are chosen to be sensitive to
//  - x87 double rounding (__FLT_EVAL_METHOD__ == 2): 13-15 significant digits
//  - the exactness boundary of the mantissa fast path (15 digits, |exp10| <= 22)
//  - subnormal and boundary values
// Exit code 0 means every literal parsed to the same bits as strtod().

#include <json/json.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static int failures = 0;

static void checkLiteral(const char* literal) {
  Json::CharReaderBuilder builder;
  builder["collectComments"] = false;
  Json::CharReader* reader = builder.newCharReader();
  Json::Value root;
  Json::String errs;
  bool ok = reader->parse(literal, literal + std::strlen(literal), &root, &errs);
  delete reader;

  if (!ok) {
    std::printf("FAIL parse   %-32s %s\n", literal, errs.c_str());
    ++failures;
    return;
  }

  // Unqualified strtod: C++98-era libstdc++ does not declare it in namespace std.
  double expected = strtod(literal, 0);
  double actual = root.asDouble();
  if (std::memcmp(&expected, &actual, sizeof(double)) != 0) {
    char expBits[32];
    char actBits[32];
    unsigned long long e;
    unsigned long long a;
    std::memcpy(&e, &expected, sizeof(double));
    std::memcpy(&a, &actual, sizeof(double));
    std::sprintf(expBits, "0x%016llx", e);
    std::sprintf(actBits, "0x%016llx", a);
    std::printf("FAIL value   %-32s got=%s want=%s (%.17g)\n", literal,
                actBits, expBits, expected);
    ++failures;
  }
}

int main() {
  // Layout of the double result must be visible to asDouble().
  static const char* const literals[] = {
      // x87 double-rounding sensitive (13-15 significant digits)
      "208387165.702482",
      "561712594.424447",
      "0.002877",
      "1.038165114",
      "85002827051722500000000000000",
      "-00.00052745",
      "123456789012345.6",
      // exactness boundary of the mantissa fast path
      "1234567890123456",
      "0.0001",
      "1e22",
      "1e-22",
      "1e23",
      "1e-23",
      "9007199254740993",
      // subnormals and extremes
      "5e-324",
      "2.2250738585072011e-308",
      "1.7976931348623157e308",
      // integers that cross the double/integer paths
      "2147483647",
      "2147483648",
      "4294967295",
      "4294967296",
      "9223372036854775807",
      "-9223372036854775808",
      // zero forms
      // NOTE: "-0" is deliberately absent: it takes the INTEGER path, where
      // jsoncpp has always produced integer 0 (asDouble() == +0.0), while
      // strtod would give -0.0. JSON integers carry no sign-of-zero
      // distinction, so this is intentional. "-0.0" and "-0e0" do go through
      // the double path and must keep the sign bit.
      "0",
      "0.0",
      "-0.0",
      "0e0",
      "-0e0",
  };
  const unsigned int count = sizeof(literals) / sizeof(literals[0]);
  for (unsigned int i = 0; i < count; ++i) {
    checkLiteral(literals[i]);
  }

  if (failures != 0) {
    std::printf("float-exact gate FAILED (%d of %u literals)\n", failures, count);
    return 1;
  }
  std::printf("float-exact gate PASSED (%u literals bit-exact)\n", count);
  return 0;
}
