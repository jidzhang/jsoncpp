// High-frequency microbenchmark for jsoncpp-00.11.0 (C++03 compatible).
// Covers parsing, DOM construction/lookup/iteration/copy, and serialization.

#include <json/json.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static double nowSeconds() {
  static double invFreq = 0.0;
  if (invFreq == 0.0) {
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    invFreq = 1.0 / static_cast<double>(freq.QuadPart);
  }
  LARGE_INTEGER counter;
  QueryPerformanceCounter(&counter);
  return static_cast<double>(counter.QuadPart) * invFreq;
}
#else
#include <ctime>
static double nowSeconds() {
  return static_cast<double>(std::clock()) / static_cast<double>(CLOCKS_PER_SEC);
}
#endif

static volatile size_t g_sink = 0;

static std::string buildMixedJson(int records) {
  std::string out;
  out.reserve(static_cast<size_t>(records) * 280);
  out += "{\"version\":2,\"service\":\"order-gateway\",\"ok\":true,\"meta\":{\"region\":\"cn-east\",\"node\":42},\"items\":[";
  char buf[256];
  for (int i = 0; i < records; ++i) {
    if (i > 0) out += ',';
    std::sprintf(
        buf,
#if defined(_MSC_VER) && _MSC_VER < 1900
        "{\"id\":%d,\"uid\":%I64d,\"price\":%.4f,\"qty\":%d,\"discount\":%.6f,"
#else
        "{\"id\":%d,\"uid\":%lld,\"price\":%.4f,\"qty\":%d,\"discount\":%.6f,"
#endif
        "\"active\":%s,\"note\":%s,\"sku\":\"SKU-%06d-ABCD\",\"tags\":[\"fast\",\"hot\",\"v%d\"],"
        "\"metrics\":{\"lat\":%.3f,\"score\":%.5f,\"retry\":%d}}",
        i + 100000,
        static_cast<Json::Int64>(i) * static_cast<Json::Int64>(1000003) +
            static_cast<Json::Int64>(900000000) * static_cast<Json::Int64>(10),
        12.3456 + (i % 97) * 0.75,
        (i % 20) + 1,
        (i % 100) * 0.0025,
        (i & 1) ? "true" : "false",
        (i % 5 == 0) ? "null" : "\"normal order payload text\"",
        i,
        i % 7,
        0.125 + (i % 50) * 0.375,
        98.76543 - (i % 40) * 0.12345,
        i % 4);
    out += buf;
  }
  out += "]}";
  return out;
}

static std::string buildFloatArrayJson(int count) {
  std::string out;
  out.reserve(static_cast<size_t>(count) * 18);
  out += '[';
  char buf[64];
  for (int i = 0; i < count; ++i) {
    if (i > 0) out += ',';
    int kind = i % 5;
    if (kind == 0)
      std::sprintf(buf, "%.6f", (i - count / 2) * 0.123456);
    else if (kind == 1)
      std::sprintf(buf, "%.12g", 1.0 / static_cast<double>(i + 3));
    else if (kind == 2)
      std::sprintf(buf, "%.4e", (i + 1) * 1.25e-7);
    else if (kind == 3)
      std::sprintf(buf, "%.2f", static_cast<double>(i % 10000) + 0.25);
    else
      std::sprintf(buf, "-%.8f", static_cast<double>(i % 500) * 3.14159265);
    out += buf;
  }
  out += ']';
  return out;
}

static std::string buildStringsJson(int count) {
  std::string out;
  out.reserve(static_cast<size_t>(count) * 96);
  out += "{\"plain\":[";
  char buf[128];
  for (int i = 0; i < count; ++i) {
    if (i > 0) out += ',';
    std::sprintf(buf, "\"plain_ascii_string_value_number_%05d_payload\"", i);
    out += buf;
  }
  out += "],\"escaped\":[";
  for (int i = 0; i < count / 2; ++i) {
    if (i > 0) out += ',';
    std::sprintf(buf, "\"line1\\nline2\\t\\\"quoted\\\"\\\\path\\\\u4e2d\\u6587_%d\"", i);
    out += buf;
  }
  out += "],\"utf8\":[";
  for (int i = 0; i < count / 2; ++i) {
    if (i > 0) out += ',';
    // Explicit UTF-8 bytes for Chinese text so VS2005 compiles cleanly without /utf-8.
    std::sprintf(buf, "\"\xE9\xAB\x98\xE9\xA2\x91\xE6\xB5\x8B\xE8\xAF\x95\xE6\x95\xB0\xE6\x8D\xAE_%04d\"", i);
    out += buf;
  }
  out += "]}";
  return out;
}

static std::string buildBigObjectJson(int keys) {
  std::string out;
  out.reserve(static_cast<size_t>(keys) * 28);
  out += '{';
  char buf[64];
  for (int i = 0; i < keys; ++i) {
    if (i > 0) out += ',';
    std::sprintf(buf, "\"field_%05d\":%d", i, i * 3);
    out += buf;
  }
  out += '}';
  return out;
}

struct BenchResult {
  const char* name;
  double medMs;
  double runMs[3];
  double throughput;
  const char* unit;
};

template <typename Fn>
static BenchResult runBench(const char* name, int iters, double workPerIter,
                            const char* unit, Fn fn) {
  // Warmup
  fn();

  BenchResult res;
  res.name = name;
  res.unit = unit;
  for (int r = 0; r < 3; ++r) {
    double t0 = nowSeconds();
    for (int i = 0; i < iters; ++i) {
      fn();
    }
    double t1 = nowSeconds();
    res.runMs[r] = (t1 - t0) * 1000.0;
  }
  // Median of 3
  double a = res.runMs[0], b = res.runMs[1], c = res.runMs[2];
  if (a > b) { double t = a; a = b; b = t; }
  if (b > c) { double t = b; b = c; c = t; }
  if (a > b) { double t = a; a = b; b = t; }
  res.medMs = b;
  double totalSec = res.medMs / 1000.0;
  res.throughput = (totalSec > 0.0) ? (workPerIter * iters / totalSec) : 0.0;
  return res;
}

struct ParseRunner {
  Json::CharReader* reader;
  const std::string* doc;
  void operator()() const {
    Json::Value root;
    Json::String errs;
    bool ok = reader->parse(doc->data(), doc->data() + doc->size(), &root, &errs);
    if (!ok) {
      std::fprintf(stderr, "PARSE FAILED: %s\n", errs.c_str());
      std::exit(1);
    }
    g_sink += root.size();
  }
};

struct DomBuildLookupRunner {
  int count;
  void operator()() const {
    Json::Value root(Json::objectValue);
    root["version"] = 2;
    root["ok"] = true;
    root["name"] = "benchmark-service";
    Json::Value& arr = root["items"];
    for (int i = 0; i < count; ++i) {
      Json::Value item(Json::objectValue);
      item["id"] = i;
      item["val"] = static_cast<double>(i) * 1.5;
      item["flag"] = (i & 1) != 0;
      item["tag"] = "short_tag";
      arr.append(item);
    }
    size_t acc = 0;
    for (Json::Value::const_iterator it = root.begin(); it != root.end(); ++it) {
      acc += it.key().asString().size();
      acc += it->size();
    }
    for (Json::ArrayIndex i = 0; i < arr.size(); ++i) {
      const Json::Value& item = arr[i];
      acc += static_cast<size_t>(item["id"].asInt());
    }
    g_sink += acc;
  }
};

struct ValueCopySwapRunner {
  const Json::Value* src;
  void operator()() const {
    Json::Value a(*src);
    Json::Value b;
    b = a;
    a.swap(b);
    g_sink += a.size();
  }
};

struct FastWriterRunner {
  const Json::Value* root;
  mutable size_t outBytes;
  void operator()() const {
    Json::FastWriter w;
    w.omitEndingLineFeed();
    Json::String s = w.write(*root);
    outBytes = s.size();
    g_sink += s.size();
  }
};

struct StreamWriteRunner {
  const Json::StreamWriterBuilder* builder;
  const Json::Value* root;
  mutable size_t outBytes;
  void operator()() const {
    Json::String s = Json::writeString(*builder, *root);
    outBytes = s.size();
    g_sink += s.size();
  }
};

struct StreamWriteReuseRunner {
  Json::StreamWriter* writer;
  const Json::Value* root;
  mutable size_t outBytes;
  void operator()() const {
    Json::OStringStream oss;
    writer->write(*root, &oss);
    Json::String s = oss.str();
    outBytes = s.size();
    g_sink += s.size();
  }
};

// Serialization throughput is reported against the size of the text actually
// written, not the input document size (the two differ: e.g. doubles are
// re-emitted with %.17g and styled output adds indentation).
static double mbOf(size_t bytes) {
  return static_cast<double>(bytes) / (1024.0 * 1024.0);
}

int main() {
  std::printf("sizeof(Json::Value) = %u bytes\n",
              static_cast<unsigned>(sizeof(Json::Value)));
#if JSONCPP_CXX_STD_11
  std::printf("JSONCPP_CXX_STD_11  = 1\n");
#else
  std::printf("JSONCPP_CXX_STD_11  = 0\n");
#endif

  const std::string mixedJson = buildMixedJson(400);
  const std::string floatJson = buildFloatArrayJson(8000);
  const std::string stringsJson = buildStringsJson(1200);
  const std::string bigObjJson = buildBigObjectJson(2000);

  Json::CharReaderBuilder defaultReaderBuilder;
  defaultReaderBuilder["collectComments"] = false;
  Json::CharReader* defaultReader = defaultReaderBuilder.newCharReader();

  Json::CharReaderBuilder strictReaderBuilder;
  Json::CharReaderBuilder::strictMode(&strictReaderBuilder.settings_);
  strictReaderBuilder["collectComments"] = false;
  Json::CharReader* strictReader = strictReaderBuilder.newCharReader();

  // Pre-parse DOMs for write/copy benchmarks
  Json::Value mixedRoot;
  Json::Value stringsRoot;
  Json::Value floatRoot;
  Json::String errs;
  if (!defaultReader->parse(mixedJson.data(), mixedJson.data() + mixedJson.size(),
                            &mixedRoot, &errs) ||
      !defaultReader->parse(stringsJson.data(), stringsJson.data() + stringsJson.size(),
                            &stringsRoot, &errs) ||
      !defaultReader->parse(floatJson.data(), floatJson.data() + floatJson.size(),
                            &floatRoot, &errs)) {
    std::fprintf(stderr, "Setup parse failed: %s\n", errs.c_str());
    return 1;
  }

  Json::StreamWriterBuilder compactUtf8Builder;
  compactUtf8Builder["indentation"] = "";
  compactUtf8Builder["commentStyle"] = "None";
  compactUtf8Builder["emitUTF8"] = true;

  Json::StreamWriterBuilder styledBuilder;
  styledBuilder["indentation"] = "  ";
  styledBuilder["commentStyle"] = "None";

  Json::StreamWriter* compactWriter = compactUtf8Builder.newStreamWriter();

  std::vector<BenchResult> results;

  {
    ParseRunner r = {defaultReader, &mixedJson};
    results.push_back(runBench("B1_Parse_Mixed", 120,
                               static_cast<double>(mixedJson.size()) / (1024.0 * 1024.0),
                               "MB/s", r));
  }
  {
    ParseRunner r = {defaultReader, &floatJson};
    results.push_back(runBench("B2_Parse_FloatArray", 80,
                               static_cast<double>(floatJson.size()) / (1024.0 * 1024.0),
                               "MB/s", r));
  }
  {
    ParseRunner r = {defaultReader, &stringsJson};
    results.push_back(runBench("B3_Parse_Strings", 120,
                               static_cast<double>(stringsJson.size()) / (1024.0 * 1024.0),
                               "MB/s", r));
  }
  {
    ParseRunner r = {strictReader, &bigObjJson};
    results.push_back(runBench("B4_Parse_RejectDupKeys", 200,
                               static_cast<double>(bigObjJson.size()) / (1024.0 * 1024.0),
                               "MB/s", r));
  }
  {
    DomBuildLookupRunner r = {400};
    results.push_back(runBench("B5_DOM_BuildLookup", 150, 400.0, "items/s", r));
  }
  {
    ValueCopySwapRunner r = {&mixedRoot};
    results.push_back(runBench("B6_Value_CopySwap", 120, 1.0, "ops/s", r));
  }
  {
    FastWriterRunner r = {&mixedRoot, 0};
    r();
    results.push_back(runBench("B7_Write_FastWriter", 150, mbOf(r.outBytes),
                               "MB/s", r));
  }
  {
    StreamWriteRunner r = {&compactUtf8Builder, &stringsRoot, 0};
    r();
    results.push_back(runBench("B8_Write_CompactUTF8", 120, mbOf(r.outBytes),
                               "MB/s", r));
  }
  {
    StreamWriteRunner r = {&compactUtf8Builder, &floatRoot, 0};
    r();
    results.push_back(runBench("B9_Write_FloatCompact", 60, mbOf(r.outBytes),
                               "MB/s", r));
  }
  {
    StreamWriteRunner r = {&styledBuilder, &mixedRoot, 0};
    r();
    results.push_back(runBench("B10_Write_Styled", 100, mbOf(r.outBytes),
                               "MB/s", r));
  }
  {
    StreamWriteReuseRunner r = {compactWriter, &mixedRoot, 0};
    r();
    results.push_back(runBench("B11_Write_ReuseStream", 150, mbOf(r.outBytes),
                               "MB/s", r));
  }

  std::printf("\n%-24s %10s %14s   (3 runs ms)\n", "Benchmark", "Median ms", "Throughput");
  std::printf("------------------------------------------------------------------------\n");
  bool sane = true;
  for (size_t i = 0; i < results.size(); ++i) {
    const BenchResult& r = results[i];
    std::printf("%-24s %10.2f %10.2f %-4s  (%.2f / %.2f / %.2f)\n",
                r.name, r.medMs, r.throughput, r.unit,
                r.runMs[0], r.runMs[1], r.runMs[2]);
    // Smoke assertions: a zero or non-finite number means the harness (or the
    // library) is broken, not that the machine is slow.
    if (!(r.medMs > 0.0) || !(r.throughput > 0.0)) {
      std::fprintf(stderr, "BENCH SANITY FAILED: %s produced no measurement\n",
                   r.name);
      sane = false;
    }
  }
  std::printf("sink=%lu\n", static_cast<unsigned long>(g_sink));
  if (g_sink == 0) {
    std::fprintf(stderr, "BENCH SANITY FAILED: sink is zero (no work observed)\n");
    sane = false;
  }

  delete compactWriter;
  delete strictReader;
  delete defaultReader;
  return sane ? 0 : 1;
}
