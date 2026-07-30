@echo off
REM ===========================================================================
REM  清理测试脚本(run_test*.bat、build_all.bat)产生的临时输出。
REM  build/ 目录是 CMake 构建目录,不在清理范围内。
REM ===========================================================================
setlocal
cd /d "%~dp0"

if exist "_test"      (rmdir /s /q "_test"      & echo removed _test\)
if exist "_test_dist" (rmdir /s /q "_test_dist" & echo removed _test_dist\)
if exist "_test_flat" (rmdir /s /q "_test_flat" & echo removed _test_flat\)
if exist "build-log.txt"      (del /q "build-log.txt"      & echo removed build-log.txt)
if exist "build-log-incr.txt" (del /q "build-log-incr.txt" & echo removed build-log-incr.txt)

echo [OK] clean done
