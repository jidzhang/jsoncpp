#!/bin/sh
# ===========================================================================
#  Old-compiler compatibility gate (same matrix as run_test_oldgcc.bat).
#  [1]-[3] compile the three library copies with -std=c++98 (C++03 gate);
#  [4] compiles the amalgamation with -std=c++11;
#  [5] full C++11 build of src/lib_json + official tests, then runs them.
#  Override the compiler with: OLDGCC_GXX=<path-to-g++> ./run_test_oldgcc.sh
# ===========================================================================
cd "$(dirname "$0")" || exit 1
ROOT=$(pwd)
OUT=$ROOT/_test_oldgcc
GXX=${OLDGCC_GXX:-g++}
FLAGS="-Wall -Wconversion -Wshadow -Wextra"

command -v "$GXX" >/dev/null 2>&1 || { echo "[ERROR] g++ not found: $GXX"; exit 1; }
echo "compiler: $($GXX --version | head -1)"

rm -rf "$OUT"
mkdir -p "$OUT/c98-src" "$OUT/c98-dist" "$OUT/c98-flat" "$OUT/c11-dist" || exit 1

fail() { echo "[FAILED] see $1"; cat "$1"; exit 1; }

echo "[1/5] c++98 gate: src/lib_json"
(cd "$OUT/c98-src" && "$GXX" -std=c++98 $FLAGS -I "$ROOT/include" -c \
  "$ROOT/src/lib_json/json_reader.cpp" \
  "$ROOT/src/lib_json/json_value.cpp" \
  "$ROOT/src/lib_json/json_writer.cpp" > build.log 2>&1) \
  || fail "$OUT/c98-src/build.log"
echo "[OK]"

echo "[2/5] c++98 gate: dist/jsoncpp.cpp"
(cd "$OUT/c98-dist" && "$GXX" -std=c++98 $FLAGS -I "$ROOT/dist" -I "$ROOT/include" -c \
  "$ROOT/dist/jsoncpp.cpp" > build.log 2>&1) \
  || fail "$OUT/c98-dist/build.log"
echo "[OK]"

echo "[3/5] c++98 gate: src-flat/json"
(cd "$OUT/c98-flat" && "$GXX" -std=c++98 $FLAGS -I "$ROOT/src-flat/json" -c \
  "$ROOT/src-flat/json/json_reader.cpp" \
  "$ROOT/src-flat/json/json_value.cpp" \
  "$ROOT/src-flat/json/json_writer.cpp" > build.log 2>&1) \
  || fail "$OUT/c98-flat/build.log"
echo "[OK]"

echo "[4/5] c++11 gate: dist/jsoncpp.cpp"
(cd "$OUT/c11-dist" && "$GXX" -std=c++11 $FLAGS -I "$ROOT/dist" -I "$ROOT/include" -c \
  "$ROOT/dist/jsoncpp.cpp" > build.log 2>&1) \
  || fail "$OUT/c11-dist/build.log"
echo "[OK]"

echo "[5/5] c++11 full build + unit tests: src/lib_json"
(cd "$OUT" && "$GXX" -std=c++11 $FLAGS -I "$ROOT/include" -I "$ROOT/src/test_lib_json" \
  "$ROOT/src/lib_json/json_reader.cpp" \
  "$ROOT/src/lib_json/json_value.cpp" \
  "$ROOT/src/lib_json/json_writer.cpp" \
  "$ROOT/src/test_lib_json/main.cpp" \
  "$ROOT/src/test_lib_json/jsontest.cpp" \
  "$ROOT/src/test_lib_json/fuzz.cpp" -o test_lib > build5.log 2>&1) \
  || fail "$OUT/build5.log"
echo "[OK] build done"

"$OUT/test_lib"
echo "TEST_EXIT=$?"
