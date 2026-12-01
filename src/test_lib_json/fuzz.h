// Copyright 2007-2010 The JsonCpp Authors
// Distributed under MIT license, or public domain if desired and
// recognized in your jurisdiction.
// See file LICENSE for detail or copy at http://jsoncpp.sourceforge.net/LICENSE

#ifndef FUZZ_H_INCLUDED
#define FUZZ_H_INCLUDED

#include <cstddef>
// VS2005/VS2008 ship no <stdint.h>. The fuzzer entry point needs the two
// fixed-width integers below; both spellings are exact on every supported
// target (MSVC 8+ has __int32 / unsigned __int32).
#if defined(_MSC_VER) && _MSC_VER < 1600
typedef unsigned __int8 uint8_t;
typedef unsigned __int32 uint32_t;
#else
#include <stdint.h>
#endif

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size);

#endif // ifndef FUZZ_H_INCLUDED
