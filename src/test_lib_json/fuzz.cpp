// Copyright 2007-2019 The JsonCpp Authors
// Distributed under MIT license, or public domain if desired and
// recognized in your jurisdiction.
// See file LICENSE for detail or copy at http://jsoncpp.sourceforge.net/LICENSE

#include "fuzz.h"

#include <cstdlib>
#include <json/config.h>
#include <json/json.h>
#include <memory>
#include <string>

namespace Json {
class Exception;
}

static void exerciseWriter(const Json::Value& root, uint32_t hash_settings) {
  Json::StreamWriterBuilder writer;
  writer.settings_["emitUTF8"] = (hash_settings & (1u << 12)) != 0u;
  writer.settings_["useSpecialFloats"] = (hash_settings & (1u << 13)) != 0u;
  writer.settings_["commentStyle"] =
      (hash_settings & (1u << 14)) != 0u ? "All" : "None";
  writer.settings_["indentation"] =
      (hash_settings & (1u << 15)) != 0u ? "\t" : "";
  writer.settings_["enableYAMLCompatibility"] =
      (hash_settings & (1u << 26)) != 0u;
  writer.settings_["dropNullPlaceholders"] = (hash_settings & (1u << 27)) != 0u;
  // Bits 28..31 select precision: 0 keeps the default (17, maxRealPrecision),
  // 1..15 map directly. precisionType uses a decorrelated high bit of a hash
  // mix of the header so it is not coupled to any single reader switch bit.
  const uint32_t precisionCode = (hash_settings >> 28) & 0xFu;
  writer.settings_["precision"] = precisionCode == 0u ? 17u : precisionCode;
  writer.settings_["precisionType"] =
      ((hash_settings * 2654435761u) >> 31) != 0u ? "decimal" : "significant";
#if JSON_USE_EXCEPTION
  try {
#endif
    (void)Json::writeString(writer, root);
#if JSON_USE_EXCEPTION
  } catch (Json::Exception const&) {
  }
#endif
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  if (size < sizeof(uint32_t)) {
    return 0;
  }

  Json::CharReaderBuilder builder;
  const uint32_t hash_settings = static_cast<uint32_t>(data[0]) |
                                 (static_cast<uint32_t>(data[1]) << 8) |
                                 (static_cast<uint32_t>(data[2]) << 16) |
                                 (static_cast<uint32_t>(data[3]) << 24);
  data += sizeof(uint32_t);
  size -= sizeof(uint32_t);

  builder.settings_["failIfExtra"] = (hash_settings & (1 << 0)) != 0;
  builder.settings_["allowComments"] = (hash_settings & (1 << 1)) != 0;
  builder.settings_["strictRoot"] = (hash_settings & (1 << 2)) != 0;
  builder.settings_["allowDroppedNullPlaceholders"] =
      (hash_settings & (1 << 3)) != 0;
  builder.settings_["allowNumericKeys"] = (hash_settings & (1 << 4)) != 0;
  builder.settings_["allowSingleQuotes"] = (hash_settings & (1 << 5)) != 0;
  builder.settings_["skipBom"] = (hash_settings & (1 << 6)) != 0;
  builder.settings_["rejectDupKeys"] = (hash_settings & (1 << 7)) != 0;
  builder.settings_["allowSpecialFloats"] = (hash_settings & (1 << 8)) != 0;
  builder.settings_["collectComments"] = (hash_settings & (1 << 9)) != 0;
  builder.settings_["allowTrailingCommas"] = (hash_settings & (1 << 10)) != 0;
  // Bit 11 selects a small stack limit taken from the upper 16 bits, so that
  // the depth-limit error paths are reachable without huge inputs.
  if (hash_settings & (1 << 11)) {
    builder.settings_["stackLimit"] = (hash_settings >> 16) & 0x3FF;
  }

  // An unknown key is silently ignored by newCharReader(), so a typo here
  // would quietly stop the fuzzer from exercising that setting. This exact
  // mistake shipped once: nine keys carried a trailing underscore
  // (upstream #1730).
  if (!builder.validate(JSONCPP_NULL)) {
    std::abort();
  }

  Json::CharReader* reader(builder.newCharReader());
  Json::Value root;
  const char* data_str = reinterpret_cast<const char*>(data);
  bool parsed = false;
#if JSON_USE_EXCEPTION
  try {
    parsed = reader->parse(data_str, data_str + size, &root, JSONCPP_NULL);
  } catch (Json::Exception const&) {
  }
#else
  parsed = reader->parse(data_str, data_str + size, &root, JSONCPP_NULL);
#endif
  delete reader;
  if (parsed)
    exerciseWriter(root, hash_settings);
  // Whether it succeeded or not doesn't matter.
  return 0;
}
