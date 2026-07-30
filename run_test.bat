@echo off
REM ===========================================================================
REM  jsoncpp-00.11.0 official unit tests (src/test_lib_json) against src/lib_json.
REM  Self-contained: VS2019, builds the lib + test, runs it.
REM ===========================================================================
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\Enterprise\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cd /d "%~dp0"
set ROOT=%cd%
set OUT=%ROOT%\_test

if exist "%OUT%" rmdir /s /q "%OUT%"
mkdir "%OUT%"

echo [1/2] compiling...
cl /nologo /EHsc /MTd /W3 /std:c++14 /utf-8 /D_CRT_SECURE_NO_WARNINGS ^
 /I"%ROOT%\include" /I"%ROOT%\src\lib_json" /I"%ROOT%\src\test_lib_json" ^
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

echo [2/2] running unit tests...
"%OUT%\test_lib.exe"
echo TEST_EXIT=%errorlevel%
