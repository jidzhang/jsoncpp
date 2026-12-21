#include "json/json.h"
#include <cstdlib>
#include <iostream>
#include <memory>
/**
 * \brief Parse a raw string into Value object using the CharReaderBuilder
 * class, or the legacy Reader class.
 * Example Usage:
 * $g++ readFromString.cpp -ljsoncpp -std=c++11 -o readFromString
 * $./readFromString
 * colin
 * 20
 */
int main() {
  const std::string rawJson = "{\"Age\": 20, \"Name\": \"colin\"}";
  const int rawJsonLength = static_cast<int>(rawJson.length());
  JSONCPP_CONST bool shouldUseOldWay = false;
  JSONCPP_STRING err;
  Json::Value root;

  if (shouldUseOldWay) {
    Json::Reader reader;
    reader.parse(rawJson, root);
  } else {
    Json::CharReaderBuilder builder;
    // parse() reports ordinary syntax errors through its return value and
    // `err`, but it throws Json::RuntimeError when the input nests deeper than
    // `stackLimit` (default 256). Untrusted input must not be able to
    // terminate the process, so catch here.
    bool ok = false;
    try {
#if JSONCPP_CXX_STD_11
      std::unique_ptr<Json::CharReader> reader(builder.newCharReader());
#else
      std::auto_ptr<Json::CharReader> reader(builder.newCharReader());
#endif
      ok = reader->parse(rawJson.c_str(), rawJson.c_str() + rawJsonLength,
                         &root, &err);
    } catch (const std::exception& e) {
      std::cout << "error: " << e.what() << std::endl;
      return EXIT_FAILURE;
    }
    if (!ok) {
      std::cout << "error" << std::endl;
      return EXIT_FAILURE;
    }
  }
  const Json::String name = root["Name"].asString();
  const int age = root["Age"].asInt();

  std::cout << name << std::endl;
  std::cout << age << std::endl;
  return EXIT_SUCCESS;
}
