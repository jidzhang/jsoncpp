@echo off
REM ===========================================================================
REM  VS2005 (MSVC 8.0, _MSC_VER 1400) compatibility gate, x86 and x64.
REM  For each architecture: compile the three library copies, then build and
REM  run the official unit test suite (also under JSON_USE_EXCEPTION=0). Sources
REM  are built in C++03 mode (JSONCPP_CXX_STD_11 == 0); no /utf-8 switch because
REM  VS2005 lacks it. Each compile step runs inside its own output directory
REM  because VS2005 cl rejects /Fo<prefix> when several source files are given.
REM ===========================================================================
setlocal
cd /d "%~dp0"
REM dist/ and src-flat/ are generated trees; rebuild them from src/lib_json.
call "%~dp0gen_copies.bat"
if errorlevel 1 (
  echo [ERROR] gen_copies.bat failed
  exit /b 1
)
set ROOT=%cd%
set OUT=%ROOT%\_test_vs2005
set CLFLAGS=/nologo /EHsc /W3 /MTd /D_CRT_SECURE_NO_WARNINGS
set VC8=%ProgramFiles(x86)%\Microsoft Visual Studio 8\VC
if not exist "%VC8%\vcvarsall.bat" set VC8=%ProgramFiles%\Microsoft Visual Studio 8\VC
if not exist "%VC8%\vcvarsall.bat" (
  echo [ERROR] VS2005 vcvarsall.bat not found
  exit /b 1
)
REM VS2005 vcvarsall returns errorlevel 0 for a missing arch, so check the
REM per-arch scripts up front.
if not exist "%VC8%\bin\vcvars32.bat" (
  echo [ERROR] VS2005 x86 tools not found
  exit /b 1
)
if not exist "%VC8%\bin\x86_amd64\vcvarsx86_amd64.bat" (
  echo [ERROR] VS2005 x64 cross tools not installed
  exit /b 1
)

if exist "%OUT%" rmdir /s /q "%OUT%"

set FAILED=0

call :arch x86
if errorlevel 1 set FAILED=1
call :arch x86_amd64
if errorlevel 1 set FAILED=1

if "%FAILED%"=="1" (
  echo [RESULT] VS2005 gate FAILED
  exit /b 1
)
echo [RESULT] VS2005 gate PASSED (x86 + x64)
exit /b 0

:arch
setlocal
call "%VC8%\vcvarsall.bat" %1 >nul 2>&1
if errorlevel 1 (
  echo [ERROR] vcvarsall %1 failed
  endlocal & exit /b 1
)
set O=%OUT%\%1
mkdir "%O%\src" 2>nul
mkdir "%O%\dist" 2>nul
mkdir "%O%\flat" 2>nul
mkdir "%O%\test" 2>nul
echo.
echo ===== VS2005 %1 =====

echo [1/5] src/lib_json (library only)
cd /d "%O%\src"
cl %CLFLAGS% /c /I"%ROOT%\include" /I"%ROOT%\src\lib_json" "%ROOT%\src\lib_json\json_reader.cpp" "%ROOT%\src\lib_json\json_value.cpp" "%ROOT%\src\lib_json\json_writer.cpp" > build.log 2>&1
if errorlevel 1 ( echo [FAILED] see "%O%\src\build.log" & type build.log & endlocal & exit /b 1 )
echo [OK]

echo [2/5] src/lib_json with JSON_USE_EXCEPTION=0 (unit tests built and run)
mkdir "%O%\noexc" 2>nul
cd /d "%O%\noexc"
cl %CLFLAGS% /DJSON_USE_EXCEPTION=0 /I"%ROOT%\include" /I"%ROOT%\src\lib_json" /I"%ROOT%\src\test_lib_json" "%ROOT%\src\lib_json\json_reader.cpp" "%ROOT%\src\lib_json\json_value.cpp" "%ROOT%\src\lib_json\json_writer.cpp" "%ROOT%\src\test_lib_json\main.cpp" "%ROOT%\src\test_lib_json\jsontest.cpp" "%ROOT%\src\test_lib_json\fuzz.cpp" /Fe"%O%\noexc\test_noexc.exe" > build.log 2>&1
if errorlevel 1 ( echo [FAILED] see "%O%\noexc\build.log" & type build.log & endlocal & exit /b 1 )
"%O%\noexc\test_noexc.exe" > run.log 2>&1
set NOEXC_RC=%errorlevel%
findstr /C:"tests passed" "%O%\noexc\run.log"
if errorlevel 1 ( echo [FAILED] summary missing in "%O%\noexc\run.log" & type "%O%\noexc\run.log" & endlocal & exit /b 1 )
if not "%NOEXC_RC%"=="0" ( echo [FAILED] see "%O%\noexc\run.log" & type "%O%\noexc\run.log" & endlocal & exit /b 1 )
echo [OK]

echo [3/5] dist/jsoncpp.cpp
cd /d "%O%\dist"
cl %CLFLAGS% /c /I"%ROOT%\dist" /I"%ROOT%\include" "%ROOT%\dist\jsoncpp.cpp" > build.log 2>&1
if errorlevel 1 ( echo [FAILED] see "%O%\dist\build.log" & type build.log & endlocal & exit /b 1 )
echo [OK]

echo [4/5] src-flat/json
cd /d "%O%\flat"
cl %CLFLAGS% /c /I"%ROOT%\src-flat\json" "%ROOT%\src-flat\json\json_reader.cpp" "%ROOT%\src-flat\json\json_value.cpp" "%ROOT%\src-flat\json\json_writer.cpp" > build.log 2>&1
if errorlevel 1 ( echo [FAILED] see "%O%\flat\build.log" & type build.log & endlocal & exit /b 1 )
echo [OK]

echo [5/5] unit tests
cd /d "%O%\test"
cl %CLFLAGS% /I"%ROOT%\include" /I"%ROOT%\src\lib_json" /I"%ROOT%\src\test_lib_json" "%O%\src\json_reader.obj" "%O%\src\json_value.obj" "%O%\src\json_writer.obj" "%ROOT%\src\test_lib_json\main.cpp" "%ROOT%\src\test_lib_json\jsontest.cpp" "%ROOT%\src\test_lib_json\fuzz.cpp" /Fe"%O%\test\test_lib.exe" > build.log 2>&1
if errorlevel 1 ( echo [FAILED] see "%O%\test\build.log" & type build.log & endlocal & exit /b 1 )
"%O%\test\test_lib.exe" > run.log 2>&1
set RC=%errorlevel%
findstr /C:"tests passed" "%O%\test\run.log"
if not "%RC%"=="0" ( echo [FAILED] see "%O%\test\run.log" & type "%O%\test\run.log" & endlocal & exit /b 1 )
endlocal
exit /b 0
