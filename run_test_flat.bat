@echo off
REM ===========================================================================
REM  Test the flattened src-flat/json/ copy with the official test_lib_json.
REM  src-flat/ is generated, not tracked: gen_copies.bat rebuilds it from the
REM  source copy first. Headers are copied into a json/ subdir so the test's
REM  <json/...> includes resolve; the flattened .cpp use local includes.
REM ===========================================================================
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\Enterprise\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 (
  echo [ERROR] vcvars64 failed
  exit /b 1
)
cd /d "%~dp0"
call "%~dp0gen_copies.bat" flat
if errorlevel 1 (
  echo [ERROR] gen_copies.bat flat failed
  exit /b 1
)
set ROOT=%cd%
set OUT=%ROOT%\_test_flat
set FLAT=%ROOT%\src-flat\json

if exist "%OUT%" rmdir /s /q "%OUT%"
mkdir "%OUT%\json"
copy /y "%FLAT%\*.h"   "%OUT%\json\" >nul
copy /y "%FLAT%\*.inl" "%OUT%\json\" >nul

echo [1/2] compiling flattened src-flat/json + tests...
cl /nologo /EHsc /MTd /W3 /std:c++14 /utf-8 /D_CRT_SECURE_NO_WARNINGS ^
 /I"%OUT%" /I"%FLAT%" /I"%ROOT%\src\test_lib_json" ^
 "%FLAT%\json_reader.cpp" ^
 "%FLAT%\json_value.cpp" ^
 "%FLAT%\json_writer.cpp" ^
 "%ROOT%\src\test_lib_json\main.cpp" ^
 "%ROOT%\src\test_lib_json\jsontest.cpp" ^
 "%ROOT%\src\test_lib_json\fuzz.cpp" ^
 /Fo"%OUT%\\" /Fe"%OUT%\test_flat.exe" > "%OUT%\build.log" 2>&1
if errorlevel 1 (
  echo [BUILD FAILED] see _test_flat\build.log
  type "%OUT%\build.log"
  exit /b 1
)
echo [OK] build done

echo [2/2] running unit tests against flattened src-flat/json/...
"%OUT%\test_flat.exe"
set TEST_RC=%errorlevel%
echo TEST_EXIT=%TEST_RC%
exit /b %TEST_RC%
