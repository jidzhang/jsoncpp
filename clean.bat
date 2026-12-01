@echo off
REM ===========================================================================
REM  Removes temporary output produced by the test scripts (run_test*.bat, build_all.bat).
REM  The build/ directory is the CMake build tree; it is not touched.
REM ===========================================================================
setlocal
cd /d "%~dp0"

if exist "_test"         (rmdir /s /q "_test"         & echo removed _test\)
if exist "_test_dist"    (rmdir /s /q "_test_dist"    & echo removed _test_dist\)
if exist "_test_flat"    (rmdir /s /q "_test_flat"    & echo removed _test_flat\)
if exist "_test_vs2005"  (rmdir /s /q "_test_vs2005"  & echo removed _test_vs2005\)
if exist "_test_oldgcc"  (rmdir /s /q "_test_oldgcc"  & echo removed _test_oldgcc\)
if exist "src-flat"      (rmdir /s /q "src-flat"      & echo removed src-flat\)
if exist "dist\json"     (rmdir /s /q "dist\json"     & echo removed dist\json\)
if exist "dist\jsoncpp.cpp" (del /q "dist\jsoncpp.cpp" & echo removed dist\jsoncpp.cpp)
if exist "build-log.txt"      (del /q "build-log.txt"      & echo removed build-log.txt)
if exist "build-log-incr.txt" (del /q "build-log-incr.txt" & echo removed build-log-incr.txt)

echo [OK] clean done
