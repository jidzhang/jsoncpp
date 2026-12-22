// Copyright 2007-2019 The JsonCpp Authors
// Distributed under MIT license, or public domain if desired and
// recognized in your jurisdiction.
// See file LICENSE for detail or copy at http://jsoncpp.sourceforge.net/LICENSE

// Helper for test/rundifferential.py. Reads a manifest listing input files and
// writes, for each line, either the compact JSON produced by JsonCpp to
// <output-dir>/<line-index>.out or an "ERR: ..." line. Callers should run this
// with a temporary working directory and pass relative ASCII paths so that
// narrow file APIs never see non-ANSI directory prefixes.

#include <json/json.h>

#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

static bool writeFile(const std::string& path, const Json::String& contents) {
  std::ofstream output(path.c_str(), std::ios::out | std::ios::binary);
  if (!output)
    return false;
  output.write(contents.data(), static_cast<std::streamsize>(contents.size()));
  return output.good();
}

int main(int argc, char* argv[]) {
  if (argc != 3) {
    std::cerr << "usage: " << (argc > 0 ? argv[0] : "jsoncpp_diff_dump")
              << " <manifest> <output-dir>" << std::endl;
    return 2;
  }
  std::ifstream manifest(argv[1]);
  if (!manifest) {
    std::cerr << "cannot open manifest: " << argv[1] << std::endl;
    return 2;
  }
  const std::string outputDir = argv[2];
  Json::CharReaderBuilder builder;
  builder.settings_["collectComments"] = false;
  Json::StreamWriterBuilder writer;
  writer.settings_["indentation"] = "";
  writer.settings_["commentStyle"] = "None";
  writer.settings_["emitUTF8"] = true;

  std::string path;
  unsigned int index = 0;
  while (std::getline(manifest, path)) {
    if (!path.empty() && path[path.size() - 1] == '\r')
      path.erase(path.size() - 1);
    if (path.empty())
      continue;

    Json::String output;
    std::ifstream input(path.c_str(), std::ios::in | std::ios::binary);
    if (!input) {
      output = "ERR: cannot read input file";
    } else {
      Json::Value root;
      Json::String errors;
      bool ok = false;
#if JSON_USE_EXCEPTION
      try {
        ok = Json::parseFromStream(builder, input, &root, &errors);
      } catch (const Json::Exception& e) {
        errors = e.what();
      }
#else
      ok = Json::parseFromStream(builder, input, &root, &errors);
#endif
      if (!ok) {
        output = "ERR: " + errors;
      } else {
        output = Json::writeString(writer, root);
      }
    }

    std::ostringstream name;
    name << outputDir << "/" << index << ".out";
    if (!writeFile(name.str(), output)) {
      std::cerr << "cannot write output file: " << name.str() << std::endl;
      return 2;
    }
    ++index;
  }
  return 0;
}
