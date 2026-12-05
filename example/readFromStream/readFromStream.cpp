#include "json/json.h"
#include <cstdlib>
#include <fstream>
#include <iostream>
/** \brief Parse from stream, collect comments and capture error info.
 * Example Usage:
 * $g++ readFromStream.cpp -ljsoncpp -std=c++11 -o readFromStream
 * $./readFromStream errorFormat.json
 * // comment head
 * {
 *    // comment before
 *    "key" : "value"
 * }
 * // comment after
 * // comment tail
 */
int main(int argc, char* argv[]) {
  if (argc < 2) {
    std::cerr << "Usage: " << argv[0] << " <json-file>" << std::endl;
    return EXIT_FAILURE;
  }
  Json::Value root;
  std::ifstream ifs;
  ifs.open(argv[1]);

  Json::CharReaderBuilder builder;
  builder["collectComments"] = true;
  JSONCPP_STRING errs;
  // parse() reports ordinary syntax errors through `ok`/`errs`, but it throws
  // Json::RuntimeError when the input nests deeper than `stackLimit`
  // (default 256). Untrusted input must not be able to terminate the process,
  // so catch here.
  bool ok = false;
  try {
    ok = parseFromStream(builder, ifs, &root, &errs);
  } catch (const std::exception& e) {
    std::cerr << "Failed to parse " << argv[1] << ": " << e.what() << std::endl;
    return EXIT_FAILURE;
  }
  if (!ok) {
    std::cout << errs << std::endl;
    return EXIT_FAILURE;
  }
  std::cout << root << std::endl;
  return EXIT_SUCCESS;
}
