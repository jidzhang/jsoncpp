@echo off
REM ===========================================================================
REM  jsoncpp-00.11.0 official unit tests (src/test_lib_json) against src/lib_json.
REM  Self-contained: VS2019. [1] builds the lib + test, [2] builds and runs the
REM  unit tests with JSON_USE_EXCEPTION=0 (Debug CRT / non-NDEBUG), [3] runs [1].
REM ===========================================================================
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\Enterprise\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 (
  echo [ERROR] vcvars64 failed
  exit /b 1
)
cd /d "%~dp0"
set ROOT=%cd%
set OUT=%ROOT%\_test
set CLFLAGS=/nologo /EHsc /MTd /W3 /std:c++14 /utf-8 /D_CRT_SECURE_NO_WARNINGS

if exist "%OUT%" rmdir /s /q "%OUT%"
mkdir "%OUT%"

echo [1/3] compiling...
cl %CLFLAGS% /I"%ROOT%\include" /I"%ROOT%\src\lib_json" /I"%ROOT%\src\test_lib_json" ^
 "%ROOT%\src\lib_json\json_reader.cpp" ^
 "%ROOT%\src\lib_json\json_value.cpp" ^
 "%ROOT%\src\lib_json\json_writer.cpp" ^
 "%ROOT%\src\test_lib_json\main.cpp" ^
 "%ROOT%\src\test_lib_json\jsontest.cpp" ^
 "%ROOT%\src\test_lib_json\fuzz.cpp" ^
 /Fo"%OUT%\\" /Fe"%OUT%\test_lib.exe" > "%OUT%\build.log" 2>&1
if errorlevel 1 (
  echo [BUILD FAILED] see _test\build.log
  type "%OUT%\build.log"
  exit /b 1
)
echo [OK] build done

echo [2/3] runtime gate: JSON_USE_EXCEPTION=0 (unit tests, Debug CRT)...
mkdir "%OUT%\noexc" 2>nul
cl %CLFLAGS% /DJSON_USE_EXCEPTION=0 /I"%ROOT%\include" /I"%ROOT%\src\lib_json" /I"%ROOT%\src\test_lib_json" ^
 "%ROOT%\src\lib_json\json_reader.cpp" ^
 "%ROOT%\src\lib_json\json_value.cpp" ^
 "%ROOT%\src\lib_json\json_writer.cpp" ^
 "%ROOT%\src\test_lib_json\main.cpp" ^
 "%ROOT%\src\test_lib_json\jsontest.cpp" ^
 "%ROOT%\src\test_lib_json\fuzz.cpp" ^
 /Fo"%OUT%\noexc\\" /Fe"%OUT%\noexc\test_noexc.exe" > "%OUT%\build-noexc.log" 2>&1
if errorlevel 1 (
  echo [BUILD FAILED] see _test\build-noexc.log
  type "%OUT%\build-noexc.log"
  exit /b 1
)
pushd "%OUT%\noexc"
"%OUT%\noexc\test_noexc.exe" > run.log 2>&1
set NOEXC_RC=%errorlevel%
popd
if not "%NOEXC_RC%"=="0" (
  echo [TEST FAILED] see _test\noexc\run.log
  type "%OUT%\noexc\run.log"
  exit /b 1
)
findstr /C:"tests passed" "%OUT%\noexc\run.log"
if errorlevel 1 (
  echo [TEST FAILED] summary missing in _test\noexc\run.log
  type "%OUT%\noexc\run.log"
  exit /b 1
)
echo [OK] JSON_USE_EXCEPTION=0 runtime tests passed

echo [3/3] running unit tests...
"%OUT%\test_lib.exe"
set TEST_RC=%errorlevel%
echo TEST_EXIT=%TEST_RC%
exit /b %TEST_RC%
