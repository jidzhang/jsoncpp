@echo off
REM ===========================================================================
REM  Old-compiler compatibility gate: tdm64 g++ 4.7.1.
REM  [1]-[3] compile the three library copies with -std=c++98 (C++03 gate);
REM  [4] compiles the amalgamation with -std=c++11;
REM  [5] full C++11 build of src/lib_json + official tests, then runs them.
REM  Override the compiler with: set OLDGCC_GXX=<path-to-g++>
REM ===========================================================================
setlocal
cd /d "%~dp0"
set ROOT=%cd%
set OUT=%ROOT%\_test_oldgcc
set GXX=D:\dev\mingw481\bin\g++.exe
if defined OLDGCC_GXX set GXX=%OLDGCC_GXX%
set FLAGS=-Wall -Wconversion -Wshadow -Wextra

if not exist "%GXX%" (
  echo [ERROR] g++ not found: %GXX%
  echo         set OLDGCC_GXX to your old g++ and retry.
  exit /b 1
)

REM cc1plus resolves its DLLs from PATH, not from its own directory
for %%G in ("%GXX%") do set GXXDIR=%%~dpG
set PATH=%GXXDIR%;%PATH%

"%GXX%" --version | findstr /n "^" | findstr "^1:"

if exist "%OUT%" rmdir /s /q "%OUT%"
mkdir "%OUT%"

echo [1/5] c++98 gate: src/lib_json
mkdir "%OUT%\c98-src"
cd /d "%OUT%\c98-src"
"%GXX%" -std=c++98 %FLAGS% -I"%ROOT%\include" -c "%ROOT%\src\lib_json\json_reader.cpp" "%ROOT%\src\lib_json\json_value.cpp" "%ROOT%\src\lib_json\json_writer.cpp" > build.log 2>&1
if errorlevel 1 (
  echo [FAILED] see _test_oldgcc\c98-src\build.log
  type build.log
  exit /b 1
)
echo [OK]

echo [2/5] c++98 gate: dist/jsoncpp.cpp
mkdir "%OUT%\c98-dist"
cd /d "%OUT%\c98-dist"
"%GXX%" -std=c++98 %FLAGS% -I"%ROOT%\dist" -I"%ROOT%\include" -c "%ROOT%\dist\jsoncpp.cpp" > build.log 2>&1
if errorlevel 1 (
  echo [FAILED] see _test_oldgcc\c98-dist\build.log
  type build.log
  exit /b 1
)
echo [OK]

echo [3/5] c++98 gate: src-flat/json
mkdir "%OUT%\c98-flat"
cd /d "%OUT%\c98-flat"
"%GXX%" -std=c++98 %FLAGS% -I"%ROOT%\src-flat\json" -c "%ROOT%\src-flat\json\json_reader.cpp" "%ROOT%\src-flat\json\json_value.cpp" "%ROOT%\src-flat\json\json_writer.cpp" > build.log 2>&1
if errorlevel 1 (
  echo [FAILED] see _test_oldgcc\c98-flat\build.log
  type build.log
  exit /b 1
)
echo [OK]

echo [4/5] c++11 gate: dist/jsoncpp.cpp
mkdir "%OUT%\c11-dist"
cd /d "%OUT%\c11-dist"
"%GXX%" -std=c++11 %FLAGS% -I"%ROOT%\dist" -I"%ROOT%\include" -c "%ROOT%\dist\jsoncpp.cpp" > build.log 2>&1
if errorlevel 1 (
  echo [FAILED] see _test_oldgcc\c11-dist\build.log
  type build.log
  exit /b 1
)
echo [OK]

echo [5/5] c++11 full build + unit tests: src/lib_json
cd /d "%OUT%"
"%GXX%" -std=c++11 %FLAGS% -I"%ROOT%\include" -I"%ROOT%\src\test_lib_json" -static "%ROOT%\src\lib_json\json_reader.cpp" "%ROOT%\src\lib_json\json_value.cpp" "%ROOT%\src\lib_json\json_writer.cpp" "%ROOT%\src\test_lib_json\main.cpp" "%ROOT%\src\test_lib_json\jsontest.cpp" "%ROOT%\src\test_lib_json\fuzz.cpp" -o "%OUT%\test_lib.exe" > build5.log 2>&1
if errorlevel 1 (
  echo [BUILD FAILED] see _test_oldgcc\build5.log
  type build5.log
  exit /b 1
)
echo [OK] build done

"%OUT%\test_lib.exe"
echo TEST_EXIT=%errorlevel%
