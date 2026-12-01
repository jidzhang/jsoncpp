// Gate: the library must behave correctly when built with JSON_NO_INT64.
//
// In that configuration Json::LargestUInt is 32 bits, so any code that
// accumulates more than 32 bits (for example the floating-point mantissa) must
// not silently wrap. The full unit-test suite does not build in this
// configuration (its fixtures use Json::Int64 unconditionally), so this
// focused program is the runtime gate; the three library copies are compiled
// by the calling script.

#include <json/json.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

static int failures = 0;

static void expectTrue(bool value, const char* what) {
  if (!value) {
    std::printf("FAIL %s\n", what);
    ++failures;
  }
}

static void parseInto(const char* literal, Json::Value& root) {
  Json::CharReaderBuilder builder;
  builder["collectComments"] = false;
  Json::CharReader* reader = builder.newCharReader();
  Json::String errs;
  bool ok = reader->parse(literal, literal + std::strlen(literal), &root, &errs);
  delete reader;
  if (!ok) {
    std::printf("FAIL parse %s : %s\n", literal, errs.c_str());
    ++failures;
  }
}

static void expectReal(const char* literal, double expected) {
  Json::Value root;
  parseInto(literal, root);
  expectTrue(root.isDouble(), literal);
  if (root.isDouble() && root.asDouble() != expected) {
    std::printf("FAIL %s got=%.17g want=%.17g\n", literal, root.asDouble(),
                expected);
    ++failures;
  }
}

static void expectInt(const char* literal, int expected) {
  Json::Value root;
  parseInto(literal, root);
  expectTrue(root.isInt(), literal);
  if (root.isInt()) {
    if (root.asInt() != expected) {
      std::printf("FAIL %s got=%d want=%d\n", literal, root.asInt(), expected);
      ++failures;
    }
  }
}

int main() {
  // The configuration this gate exists for must actually be active.
#if defined(JSON_HAS_INT64)
  std::printf("FAIL JSON_HAS_INT64 must be undefined under JSON_NO_INT64\n");
  ++failures;
#endif
  expectTrue(sizeof(Json::LargestUInt) == 4,
             "LargestUInt must be 32 bits under JSON_NO_INT64");

  // Values up to 15 significant digits must not be mangled by a 32-bit
  // mantissa accumulator (this is the regression that motivated the gate).
  expectReal("3.14159265358979", 3.14159265358979);
  expectReal("12345678901.5", 12345678901.5);
  expectReal("999999999999999", 999999999999999.0);
  expectReal("0.123456789012345", 0.123456789012345);
  expectReal("1.5", 1.5);
  expectReal("0.0001", 0.0001);
  expectReal("1e22", 1e22);
  expectReal("1e-22", 1e-22);
  expectReal("-208387165.702482", -208387165.702482);

  // Values beyond 32-bit range but inside the integer grammar fall through to
  // the double path; they must land on the right magnitude, never 0.
  expectReal("4294967296", 4294967296.0);
  expectReal("1234567890123", 1234567890123.0);

  // Plain 32-bit integers must still take the integer path.
  expectInt("0", 0);
  expectInt("42", 42);
  expectInt("-42", -42);
  expectInt("2147483647", 2147483647);
  expectInt("-2147483648", -2147483647 - 1);

  // Serialization must round-trip within the reduced integer support.
  {
    Json::Value root;
    parseInto("{\"a\":2147483647,\"b\":-2147483648,\"c\":1.25}", root);
    expectTrue(root["a"].asInt() == 2147483647, "round-trip int max");
    expectTrue(root["b"].asInt() == -2147483647 - 1, "round-trip int min");
    expectTrue(root["c"].asDouble() == 1.25, "round-trip real");
    std::string text = Json::writeString(Json::StreamWriterBuilder(), root);
    expectTrue(text.find("2147483647") != std::string::npos,
               "serialized int max");
    expectTrue(text.find("-2147483648") != std::string::npos,
               "serialized int min");
  }

  // Numbers outside the representable range must still fail loudly rather than
  // wrap into a bogus small value.
  {
    Json::Value root;
    parseInto("{\"v\":999999999999999999999999}", root);
    expectTrue(root["v"].isDouble(), "huge integer becomes a double");
    if (root["v"].isDouble()) {
      expectTrue(root["v"].asDouble() > 9.9e23, "huge integer keeps magnitude");
    }
  }

  if (failures != 0) {
    std::printf("JSON_NO_INT64 gate FAILED (%d failures)\n", failures);
    return 1;
  }
  std::printf("JSON_NO_INT64 gate PASSED\n");
  return 0;
}
