// Small-payload and allocation-tracking microbenchmark for jsoncpp-00.11.0.
// C++03 compatible (builds on VS2005..VS2022 and upstream 1.9.x alike).
//
// Complements jsoncpp_bench.cpp (40-100 KB documents with reused handles) by
// covering 33 B - 1.1 KB payloads, per-call Builder construction vs handle
// reuse, default collectComments=true, legacy Reader/FastWriter/StyledWriter,
// parseFromStream, toStyledString, field lookup, and C++ operator new counts
// and byte totals (including peak single-block size).

#if defined(_MSC_VER)
#pragma warning(disable : 4996)
#endif

#include <json/json.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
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

// ---------------------------------------------------------------------------
// Global C++ operator new tracker.
// Captures C++ allocations (std::map nodes, ObjectValues, std::string heap
// buffers, OStringStream, OurCharReader, BuiltStyledStreamWriter, etc.).
// Note: json_value.cpp uses C malloc() directly for CZString keys and string
// payloads, which are intentionally outside operator new.
// ---------------------------------------------------------------------------
static bool g_trackAlloc = false;
static unsigned long g_newCount = 0;
static unsigned long g_newBytes = 0;
static unsigned long g_maxSingleAlloc = 0;

static void* trackedAlloc(std::size_t sz) {
  if (g_trackAlloc) {
    ++g_newCount;
    g_newBytes += static_cast<unsigned long>(sz);
    if (static_cast<unsigned long>(sz) > g_maxSingleAlloc) {
      g_maxSingleAlloc = static_cast<unsigned long>(sz);
    }
  }
  void* p = std::malloc(sz ? sz : 1);
  if (!p) {
    throw std::bad_alloc();
  }
  return p;
}

#if defined(_MSC_VER) && _MSC_VER < 1900
#define BENCH_NOEXCEPT throw()
#else
#define BENCH_NOEXCEPT noexcept
#endif

void* operator new(std::size_t sz) { return trackedAlloc(sz); }
void* operator new[](std::size_t sz) { return trackedAlloc(sz); }
void operator delete(void* p) BENCH_NOEXCEPT { std::free(p); }
void operator delete[](void* p) BENCH_NOEXCEPT { std::free(p); }

#if (defined(__cpp_sized_deallocation) && __cpp_sized_deallocation >= 201309L) || \
    (defined(_MSC_VER) && _MSC_VER >= 1900)
void operator delete(void* p, std::size_t) BENCH_NOEXCEPT { std::free(p); }
void operator delete[](void* p, std::size_t) BENCH_NOEXCEPT { std::free(p); }
#endif

static volatile size_t g_sink = 0;

// ---------------------------------------------------------------------------
// Small test payloads (explicit UTF-8 byte escapes for VS2005 compatibility).
// ---------------------------------------------------------------------------
static std::string buildTinyJson() {
  return "{\"ok\":true,\"code\":0,\"msg\":\"done\"}";
}

static std::string buildSmall200Json() {
  return "{\"method\":\"METHOD_ON_KEY_DOWN\",\"seqNum\":1042,"
         "\"clientId\":\"pipe-0001\","
         "\"keyEvent\":{\"charCode\":97,\"keyCode\":65,\"repeatCount\":1,"
         "\"scanCode\":30,\"isExtended\":false},\"ts\":1733100000.125}";
}

static std::string buildIntArray256Json() {
  std::string out;
  out.reserve(720);
  out += "{\"method\":\"METHOD_FILTER_KEY_UP\",\"seqNum\":2,"
         "\"clientId\":\"pipe-0001\","
         "\"keyEvent\":{\"charCode\":97,\"keyCode\":65,\"repeatCount\":1,"
         "\"scanCode\":0,\"isExtended\":false,\"keyStates\":[";
  for (int i = 0; i < 256; ++i) {
    if (i > 0) out += ',';
    out += '0';
  }
  out += "]}}";
  return out;
}

static Json::Value buildRpcRespDom() {
  Json::Value resp(Json::objectValue);
  resp["success"] = true;
  resp["seqNum"] = 1042;
  resp["returnValue"] = 1;
  resp["clientId"] = "pipe-0001";
  resp["compositionString"] = "zhong'wen";
  resp["compositionCursor"] = 9;
  resp["showCandidates"] = true;
  resp["candidateCursor"] = 0;
  Json::Value entries(Json::arrayValue);
  static const char* const kTexts[7] = {
      "\xE4\xB8\xAD\xE6\x96\x87",
      "\xE4\xB8\xAD\xE6\x96\x87\xE8\xBE\x93\xE5\x85\xA5\xE6\xB3\x95",
      "\xE4\xB8\xAD\xE6\x96\x87\xE7\x89\x88",
      "\xE4\xB8\xAD\xE6\x96\x87\xE7\xBD\x91",
      "\xE4\xB8\xAD\xE9\x97\xB4",
      "\xE9\x87\x8D\xE6\x96\x87",
      "\xE5\xBF\xA0\xE6\x96\x87"
  };
  static const char* const kComments[7] = {
      "", "zw", "", "zw", "zj", "", ""
  };
  for (int i = 0; i < 7; ++i) {
    Json::Value item;
    item["text"] = kTexts[i];
    if (kComments[i][0] != '\0') {
      item["comment"] = kComments[i];
    }
    entries.append(item);
  }
  resp["candidateEntries"] = entries;
  return resp;
}

static Json::Value buildSmall1KBDom() {
  Json::Value resp(Json::objectValue);
  resp["success"] = true;
  resp["seqNum"] = 1042;
  resp["returnValue"] = 1;
  resp["clientId"] = "pipe-0001";
  resp["compositionString"] = "zhong'wen'shu'ru'fa";
  resp["compositionCursor"] = 18;
  resp["showCandidates"] = true;
  resp["candidateCursor"] = 0;
  resp["score"] = 0.9875;
  Json::Value entries(Json::arrayValue);
  static const char* const kTexts[10] = {
      "\xE4\xB8\xAD\xE6\x96\x87\xE8\xBE\x93\xE5\x85\xA5\xE6\xB3\x95",
      "\xE4\xB8\xAD\xE6\x96\x87\xE8\xBE\x93\xE5\x85\xA5",
      "\xE4\xB8\xAD\xE6\x96\x87\xE7\x89\x88\xE6\x9C\xAC",
      "\xE4\xB8\xAD\xE6\x96\x87\xE7\xBD\x91\xE7\xAB\x99",
      "\xE4\xB8\xAD\xE9\x97\xB4\xE4\xBB\xB6",
      "\xE9\x87\x8D\xE6\x96\x87\xE6\xA3\x80\xE6\xB5\x8B",
      "\xE5\xBF\xA0\xE6\x96\x87\xE8\xAE\xB0",
      "\xE7\xBB\x88\xE6\x96\x87\xE6\xA1\xA3",
      "\xE9\x92\x9F\xE6\x96\x87\xE6\x98\x8E",
      "\xE4\xB8\xAD\xE6\x96\x87"
  };
  static const char* const kComments[10] = {
      "zwsrf", "zwsr", "zwbb", "zwwz", "zjj",
      "zwjc", "zwj", "zwd", "zwm", "zw"
  };
  for (int i = 0; i < 10; ++i) {
    Json::Value item(Json::objectValue);
    item["text"] = kTexts[i];
    item["comment"] = kComments[i];
    item["index"] = i;
    item["freq"] = 1000 - i * 37;
    item["weight"] = 1.0 / static_cast<double>(i + 2);
    entries.append(item);
  }
  resp["candidateEntries"] = entries;
  return resp;
}

// ---------------------------------------------------------------------------
// Harness
// ---------------------------------------------------------------------------
struct SmallResult {
  const char* name;
  double medUs;
  double runUs[5];
  unsigned long newCount;
  unsigned long newBytes;
  unsigned long maxSingleAlloc;
};

template <typename Fn>
static SmallResult runSmallBench(const char* name, int iters, Fn fn) {
  for (int w = 0; w < 200; ++w) {
    fn();
  }

  // Capture exact C++ operator new counts for a single op outside the timed loop.
  g_newCount = 0;
  g_newBytes = 0;
  g_maxSingleAlloc = 0;
  g_trackAlloc = true;
  fn();
  g_trackAlloc = false;

  SmallResult res;
  res.name = name;
  res.newCount = g_newCount;
  res.newBytes = g_newBytes;
  res.maxSingleAlloc = g_maxSingleAlloc;

  for (int r = 0; r < 5; ++r) {
    double t0 = nowSeconds();
    for (int i = 0; i < iters; ++i) {
      fn();
    }
    double t1 = nowSeconds();
    res.runUs[r] = (t1 - t0) * 1e6 / static_cast<double>(iters);
  }

  double sorted[5];
  for (int i = 0; i < 5; ++i) sorted[i] = res.runUs[i];
  for (int i = 0; i < 5; ++i) {
    for (int j = i + 1; j < 5; ++j) {
      if (sorted[j] < sorted[i]) {
        double tmp = sorted[i];
        sorted[i] = sorted[j];
        sorted[j] = tmp;
      }
    }
  }
  res.medUs = sorted[2];
  return res;
}

// ---------------------------------------------------------------------------
// Benchmark functors (C++03 compatible)
// ---------------------------------------------------------------------------
struct ParsePerCallBuilderFn {
  const std::string* doc;
  void operator()() const {
    Json::Value v;
    Json::CharReaderBuilder b;
    Json::String e;
    Json::CharReader* r = b.newCharReader();
    bool ok = r->parse(doc->data(), doc->data() + doc->size(), &v, &e);
    delete r;
    if (!ok) {
      std::fprintf(stderr, "PARSE FAILED: %s\n", e.c_str());
      std::exit(1);
    }
    g_sink += v.size();
  }
};

struct ParseReusedReaderFn {
  Json::CharReader* reader;
  const std::string* doc;
  void operator()() const {
    Json::Value v;
    Json::String e;
    bool ok = reader->parse(doc->data(), doc->data() + doc->size(), &v, &e);
    if (!ok) {
      std::fprintf(stderr, "PARSE FAILED: %s\n", e.c_str());
      std::exit(1);
    }
    g_sink += v.size();
  }
};

struct ParseLegacyReaderFn {
  const std::string* doc;
  void operator()() const {
    Json::Value v;
    Json::Reader r;
    if (!r.parse(*doc, v, false)) {
      std::fprintf(stderr, "LEGACY PARSE FAILED\n");
      std::exit(1);
    }
    g_sink += v.size();
  }
};

struct ParseFromStreamFn {
  const std::string* doc;
  void operator()() const {
    Json::Value v;
    Json::CharReaderBuilder b;
    Json::String e;
    std::istringstream iss(*doc);
    if (!Json::parseFromStream(b, iss, &v, &e)) {
      std::fprintf(stderr, "STREAM PARSE FAILED: %s\n", e.c_str());
      std::exit(1);
    }
    g_sink += v.size();
  }
};

struct WritePerCallBuilderFn {
  const Json::Value* root;
  void operator()() const {
    Json::StreamWriterBuilder b;
    b["commentStyle"] = "None";
    b["indentation"] = "";
    Json::String s = Json::writeString(b, *root);
    g_sink += s.size();
  }
};

struct WriteReusedBuilderFn {
  const Json::StreamWriterBuilder* builder;
  const Json::Value* root;
  void operator()() const {
    Json::String s = Json::writeString(*builder, *root);
    g_sink += s.size();
  }
};

struct WriteReusedWriterFn {
  Json::StreamWriter* writer;
  const Json::Value* root;
  void operator()() const {
    Json::OStringStream oss;
    writer->write(*root, &oss);
    Json::String s = oss.str();
    g_sink += s.size();
  }
};

struct WriteFastWriterFn {
  const Json::Value* root;
  void operator()() const {
    Json::FastWriter w;
    w.omitEndingLineFeed();
    Json::String s = w.write(*root);
    g_sink += s.size();
  }
};

struct WriteStyledWriterFn {
  const Json::Value* root;
  void operator()() const {
    Json::StyledWriter w;
    Json::String s = w.write(*root);
    g_sink += s.size();
  }
};

struct WriteToStyledStringFn {
  const Json::Value* root;
  void operator()() const {
    Json::String s = root->toStyledString();
    g_sink += s.size();
  }
};

struct LookupFieldsFn {
  const Json::Value* root;
  void operator()() const {
    size_t acc = 0;
    if (root->isObject()) {
      acc += root->get("method", "").asString().size();
      acc += static_cast<size_t>(root->get("seqNum", 0).asInt());
      acc += root->get("clientId", "").asString().size();
      const Json::Value& ke = (*root)["keyEvent"];
      if (ke.isObject()) {
        acc += ke.get("keyCode", 0).asUInt();
        acc += ke.get("charCode", 0).asUInt();
        acc += ke.get("scanCode", 0).asUInt();
        acc += ke.get("isExtended", false).asBool() ? 1 : 0;
      }
      acc += static_cast<size_t>((*root)["ts"].asDouble());
    }
    g_sink += acc;
  }
};

struct TinyDomBuildFn {
  void operator()() const {
    Json::Value v(Json::objectValue);
    v["ok"] = true;
    v["code"] = 0;
    v["msg"] = "done";
    g_sink += v.size();
  }
};

struct Small1KBDomBuildFn {
  void operator()() const {
    Json::Value v = buildSmall1KBDom();
    g_sink += v.size();
  }
};

struct RpcRoundtripPerCallFn {
  const std::string* reqDoc;
  void operator()() const {
    Json::Value req;
    {
      Json::CharReaderBuilder rb;
      Json::String e;
      Json::CharReader* r = rb.newCharReader();
      bool ok = r->parse(reqDoc->data(), reqDoc->data() + reqDoc->size(), &req, &e);
      delete r;
      if (!ok) {
        std::fprintf(stderr, "RPC PARSE FAILED: %s\n", e.c_str());
        std::exit(1);
      }
    }
    Json::String method = req.get("method", "").asString();
    int seq = req.get("seqNum", 0).asInt();
    Json::Value resp = buildRpcRespDom();
    resp["seqNum"] = seq;
    Json::String out;
    {
      Json::StreamWriterBuilder wb;
      wb["commentStyle"] = "None";
      wb["indentation"] = "";
      out = Json::writeString(wb, resp);
    }
    g_sink += out.size() + method.size();
  }
};

int main() {
  std::printf("sizeof(Json::Value) = %u bytes\n",
              static_cast<unsigned>(sizeof(Json::Value)));
#if defined(JSONCPP_CXX_STD_11) && JSONCPP_CXX_STD_11
  std::printf("JSONCPP_CXX_STD_11  = 1\n");
#else
  std::printf("JSONCPP_CXX_STD_11  = 0\n");
#endif
#if defined(_CPPRTTI) || defined(__GXX_RTTI)
  std::printf("RTTI                = ON\n");
#else
  std::printf("RTTI                = OFF\n");
#endif

  const std::string tinyJson = buildTinyJson();
  const std::string small200Json = buildSmall200Json();
  const std::string intArr256Json = buildIntArray256Json();
  const Json::Value small1KBDom = buildSmall1KBDom();

  Json::CharReaderBuilder defaultRb;
  Json::CharReaderBuilder noCommentRb;
  noCommentRb["collectComments"] = false;
  Json::CharReader* defaultReader = defaultRb.newCharReader();
  Json::CharReader* noCommentReader = noCommentRb.newCharReader();

  Json::Value tinyDom;
  Json::Value small200Dom;
  Json::String errs;
  if (!defaultReader->parse(tinyJson.data(), tinyJson.data() + tinyJson.size(),
                            &tinyDom, &errs) ||
      !defaultReader->parse(small200Json.data(),
                            small200Json.data() + small200Json.size(),
                            &small200Dom, &errs)) {
    std::fprintf(stderr, "Setup parse failed: %s\n", errs.c_str());
    return 1;
  }

  Json::StreamWriterBuilder compactWb;
  compactWb["commentStyle"] = "None";
  compactWb["indentation"] = "";

  Json::StreamWriterBuilder compactUtf8Wb;
  compactUtf8Wb["commentStyle"] = "None";
  compactUtf8Wb["indentation"] = "";
  compactUtf8Wb["emitUTF8"] = true;

  Json::StreamWriterBuilder styledWb;
  styledWb["commentStyle"] = "None";
  styledWb["indentation"] = "  ";

  const std::string small1KBJson = Json::writeString(compactUtf8Wb, small1KBDom);
  Json::StreamWriter* reusedCompactWriter = compactWb.newStreamWriter();

  std::printf("payloads: tiny=%u B, small200=%u B, intArr256=%u B, small1KB=%u B\n",
              static_cast<unsigned>(tinyJson.size()),
              static_cast<unsigned>(small200Json.size()),
              static_cast<unsigned>(intArr256Json.size()),
              static_cast<unsigned>(small1KBJson.size()));

  const int N = 10000;
  std::vector<SmallResult> results;

  // --- Tiny (33 B) ---
  { ParsePerCallBuilderFn f = {&tinyJson};
    results.push_back(runSmallBench("S01_Tiny_Parse_PerCallBld", N, f)); }
  { ParseReusedReaderFn f = {defaultReader, &tinyJson};
    results.push_back(runSmallBench("S02_Tiny_Parse_ReusedDef", N * 3, f)); }
  { ParseReusedReaderFn f = {noCommentReader, &tinyJson};
    results.push_back(runSmallBench("S03_Tiny_Parse_NoComment", N * 3, f)); }
  { ParseLegacyReaderFn f = {&tinyJson};
    results.push_back(runSmallBench("S04_Tiny_Parse_LegacyRdr", N * 2, f)); }
  { ParseFromStreamFn f = {&tinyJson};
    results.push_back(runSmallBench("S05_Tiny_Parse_Stream", N, f)); }
  { WritePerCallBuilderFn f = {&tinyDom};
    results.push_back(runSmallBench("S06_Tiny_Write_PerCallBld", N, f)); }
  { WriteReusedBuilderFn f = {&compactWb, &tinyDom};
    results.push_back(runSmallBench("S07_Tiny_Write_ReusedBld", N * 2, f)); }
  { WriteReusedWriterFn f = {reusedCompactWriter, &tinyDom};
    results.push_back(runSmallBench("S08_Tiny_Write_ReusedWtr", N * 2, f)); }
  { WriteFastWriterFn f = {&tinyDom};
    results.push_back(runSmallBench("S09_Tiny_Write_FastWriter", N * 2, f)); }
  { WriteStyledWriterFn f = {&tinyDom};
    results.push_back(runSmallBench("S10_Tiny_Write_StyledWtr", N * 2, f)); }
  { WriteToStyledStringFn f = {&tinyDom};
    results.push_back(runSmallBench("S11_Tiny_Write_ToStyled", N, f)); }

  // --- Small RPC (177 B & 680 B int array) ---
  { ParsePerCallBuilderFn f = {&small200Json};
    results.push_back(runSmallBench("S12_200B_Parse_PerCallBld", N, f)); }
  { ParseReusedReaderFn f = {defaultReader, &small200Json};
    results.push_back(runSmallBench("S13_200B_Parse_ReusedDef", N * 2, f)); }
  { ParseReusedReaderFn f = {defaultReader, &intArr256Json};
    results.push_back(runSmallBench("S14_680B_Parse_IntArr256", N / 2, f)); }
  { WritePerCallBuilderFn f = {&small200Dom};
    results.push_back(runSmallBench("S15_200B_Write_PerCallBld", N, f)); }
  { WriteReusedBuilderFn f = {&compactWb, &small200Dom};
    results.push_back(runSmallBench("S16_200B_Write_ReusedBld", N * 2, f)); }
  { LookupFieldsFn f = {&small200Dom};
    results.push_back(runSmallBench("S17_200B_Lookup_8Fields", N * 4, f)); }

  // --- Small 1 KB response ---
  { ParsePerCallBuilderFn f = {&small1KBJson};
    results.push_back(runSmallBench("S18_1KB_Parse_PerCallBld", N / 2, f)); }
  { ParseReusedReaderFn f = {defaultReader, &small1KBJson};
    results.push_back(runSmallBench("S19_1KB_Parse_ReusedDef", N / 2, f)); }
  { WriteReusedBuilderFn f = {&compactWb, &small1KBDom};
    results.push_back(runSmallBench("S20_1KB_Write_CompactEsc", N / 2, f)); }
  { WriteReusedBuilderFn f = {&compactUtf8Wb, &small1KBDom};
    results.push_back(runSmallBench("S21_1KB_Write_CompactUTF8", N / 2, f)); }
  { WriteReusedBuilderFn f = {&styledWb, &small1KBDom};
    results.push_back(runSmallBench("S22_1KB_Write_Styled", N / 2, f)); }

  // --- DOM build/destroy & full small RPC cycle ---
  { TinyDomBuildFn f;
    results.push_back(runSmallBench("S23_Tiny_DOM_BuildDestroy", N * 3, f)); }
  { Small1KBDomBuildFn f;
    results.push_back(runSmallBench("S24_1KB_DOM_BuildDestroy", N / 2, f)); }
  { RpcRoundtripPerCallFn f = {&small200Json};
    results.push_back(runSmallBench("S25_RPC_Roundtrip_PerCall", N / 2, f)); }

  std::printf("\n%-26s %9s | %4s %7s %6s | (5 runs us)\n",
              "Benchmark", "Median us", "new#", "new B", "max B");
  std::printf("---------------------------------------------------------------------------------------\n");
  bool sane = true;
  for (size_t i = 0; i < results.size(); ++i) {
    const SmallResult& r = results[i];
    std::printf("%-26s %9.3f | %4lu %7lu %6lu | (%.2f / %.2f / %.2f / %.2f / %.2f)\n",
                r.name, r.medUs, r.newCount, r.newBytes, r.maxSingleAlloc,
                r.runUs[0], r.runUs[1], r.runUs[2], r.runUs[3], r.runUs[4]);
    if (!(r.medUs > 0.0)) {
      std::fprintf(stderr, "BENCH SANITY FAILED: %s produced non-positive timing\n",
                   r.name);
      sane = false;
    }
  }
  std::printf("sink=%lu\n", static_cast<unsigned long>(g_sink));
  if (g_sink == 0) {
    std::fprintf(stderr, "BENCH SANITY FAILED: sink is zero (no work observed)\n");
    sane = false;
  }

  delete reusedCompactWriter;
  delete noCommentReader;
  delete defaultReader;
  return sane ? 0 : 1;
}
