@echo off
REM ===========================================================================
REM  Test the AMALGAMATED dist/jsoncpp.cpp with the official test_lib_json.
REM  dist/ is generated, not tracked: it is rebuilt from the source copy by
REM  gen_copies.bat at the start of this gate.
REM ===========================================================================
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\Enterprise\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 (
  echo [ERROR] vcvars64 failed
  exit /b 1
)
cd /d "%~dp0"
call "%~dp0gen_copies.bat" dist
if errorlevel 1 (
  echo [ERROR] gen_copies.bat dist failed
  exit /b 1
)
set ROOT=%cd%
set OUT=%ROOT%\_test_dist

if exist "%OUT%" rmdir /s /q "%OUT%"
mkdir "%OUT%"

echo [1/2] compiling amalgamated dist/jsoncpp.cpp + tests...
cl /nologo /EHsc /MTd /W3 /std:c++14 /utf-8 /D_CRT_SECURE_NO_WARNINGS ^
 /I"%ROOT%\dist" /I"%ROOT%\include" /I"%ROOT%\src\test_lib_json" ^
 "%ROOT%\dist\jsoncpp.cpp" ^
 "%ROOT%\src\test_lib_json\main.cpp" ^
 "%ROOT%\src\test_lib_json\jsontest.cpp" ^
 "%ROOT%\src\test_lib_json\fuzz.cpp" ^
 /Fo"%OUT%\\" /Fe"%OUT%\test_dist.exe" > "%OUT%\build.log" 2>&1
if errorlevel 1 (
  echo [BUILD FAILED] see _test_dist\build.log
  type "%OUT%\build.log"
  exit /b 1
)
echo [OK] build done

echo [2/2] running unit tests against amalgamated dist/jsoncpp.cpp...
"%OUT%\test_dist.exe"
set TEST_RC=%errorlevel%
echo TEST_EXIT=%TEST_RC%
exit /b %TEST_RC%
