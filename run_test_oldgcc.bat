@echo off
REM ===========================================================================
REM  Old-compiler compatibility gate: a matrix of every old gcc on this
REM  machine, each against every C++ standard that compiler accepts.
REM
REM    MinGW-4   (tdm64 gcc 4.7.1, x86_64)   c++98 c++11
REM    mingw481  (tdm64 gcc 4.8.1, x86_64)   c++98 c++11
REM    MinGW-12  (w64  gcc 12.2.0, i686)     c++98 c++11 c++17
REM
REM  Per (compiler, standard) cell:
REM    [1]-[3] compile the three library copies (src/lib_json, dist, src-flat)
REM    [4]     build the official unit tests and run them
REM  Per toolchain row it also builds and runs the unit tests with
REM  JSON_USE_EXCEPTION=0 in c++98 mode.
REM
REM  Toolchain roots come from MINGW4_HOME / MINGW481_HOME / MINGW12_HOME when
REM  set; otherwise the D:\dev locations below are used. Set OLDGCC_ONLY to a
REM  space-separated list of labels (e.g. "MinGW-12") to run a subset.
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
set OUT=%ROOT%\_test_oldgcc
set FLAGS=-Wall -Wconversion -Wshadow -Wextra

if not defined MINGW4_HOME   set MINGW4_HOME=D:\dev\MinGW-4
if not defined MINGW481_HOME set MINGW481_HOME=D:\dev\mingw481
if not defined MINGW12_HOME  set MINGW12_HOME=D:\dev\MinGW-12

if exist "%OUT%" rmdir /s /q "%OUT%"

set FAILED=0

if not defined OLDGCC_ONLY set OLDGCC_ONLY=MinGW-4 mingw481 MinGW-12

for %%T in (%OLDGCC_ONLY%) do (
  call :row %%T
  if errorlevel 1 set "FAILED=1"
)
if "%FAILED%"=="1" (
  echo [RESULT] old-gcc matrix FAILED
  exit /b 1
)
echo [RESULT] old-gcc matrix PASSED
exit /b 0

REM ---- one toolchain row: resolve g++ and the standards it supports --------
:row
setlocal
set "LABEL=%~1"
set GXX=
if /i "%LABEL%"=="MinGW-4"  ( set "GXX=%MINGW4_HOME%\bin\g++.exe" & set "STDS=c++98 c++11" )
if /i "%LABEL%"=="mingw481" ( set "GXX=%MINGW481_HOME%\bin\g++.exe" & set "STDS=c++98 c++11" )
if /i "%LABEL%"=="MinGW-12" ( set "GXX=%MINGW12_HOME%\bin\g++.exe" & set "STDS=c++98 c++11 c++17" )
if not defined GXX ( echo [ERROR] unknown toolchain label: "%LABEL%" & endlocal & exit /b 1 )
if not exist "%GXX%" ( echo [ERROR] g++ not found: "%GXX%" & endlocal & exit /b 1 )

for %%G in ("%GXX%") do set GXXDIR=%%~dpG
set PATH=%GXXDIR%;%PATH%
echo.
echo ===== %LABEL% =====
"%GXX%" --version | findstr /n "^" | findstr "^1:"
set ROWFAIL=0
for %%S in (%STDS%) do (
  call :cell %LABEL% "%GXX%" %%S
  if errorlevel 1 set "ROWFAIL=1"
)
call :noexc "%LABEL%" "%GXX%"
if errorlevel 1 set "ROWFAIL=1"
REM %ROWFAIL% is expanded on this line, i.e. before endlocal takes effect.
endlocal & exit /b %ROWFAIL%

REM ---- one matrix cell: (compiler, standard) -------------------------------
:cell
setlocal
set LABEL=%1
set GXX=%~2
set STD=%3
set O=%OUT%\%LABEL%-%STD%
mkdir "%O%\src" 2>nul
mkdir "%O%\dist" 2>nul
mkdir "%O%\flat" 2>nul
mkdir "%O%\test" 2>nul
set CELLFAIL=0

echo --- %LABEL% %STD% ---
echo [1/4] src/lib_json
cd /d "%O%\src"
"%GXX%" -std=%STD% %FLAGS% -I"%ROOT%\include" -c "%ROOT%\src\lib_json\json_reader.cpp" "%ROOT%\src\lib_json\json_value.cpp" "%ROOT%\src\lib_json\json_writer.cpp" > build.log 2>&1
if errorlevel 1 ( echo [FAILED] see "%O%\src\build.log" & type build.log & set "CELLFAIL=1" )

echo [2/4] dist/jsoncpp.cpp
cd /d "%O%\dist"
"%GXX%" -std=%STD% %FLAGS% -I"%ROOT%\dist" -I"%ROOT%\include" -c "%ROOT%\dist\jsoncpp.cpp" > build.log 2>&1
if errorlevel 1 ( echo [FAILED] see "%O%\dist\build.log" & type build.log & set "CELLFAIL=1" )

echo [3/4] src-flat/json
cd /d "%O%\flat"
"%GXX%" -std=%STD% %FLAGS% -I"%ROOT%\src-flat\json" -c "%ROOT%\src-flat\json\json_reader.cpp" "%ROOT%\src-flat\json\json_value.cpp" "%ROOT%\src-flat\json\json_writer.cpp" > build.log 2>&1
if errorlevel 1 ( echo [FAILED] see "%O%\flat\build.log" & type build.log & set "CELLFAIL=1" )

if "%CELLFAIL%"=="1" ( endlocal & exit /b 1 )

echo [4/4] unit tests
cd /d "%O%\test"
"%GXX%" -std=%STD% %FLAGS% -I"%ROOT%\include" -I"%ROOT%\src\test_lib_json" -static "%O%\src\json_reader.o" "%O%\src\json_value.o" "%O%\src\json_writer.o" "%ROOT%\src\test_lib_json\main.cpp" "%ROOT%\src\test_lib_json\jsontest.cpp" "%ROOT%\src\test_lib_json\fuzz.cpp" -o test_lib.exe > build.log 2>&1
if errorlevel 1 ( echo [FAILED] see "%O%\test\build.log" & type build.log & endlocal & exit /b 1 )
"%O%\test\test_lib.exe" > run.log 2>&1
set RC=%errorlevel%
findstr /C:"tests passed" run.log
if not "%RC%"=="0" ( echo [FAILED] see "%O%\test\run.log" & type run.log & endlocal & exit /b 1 )
endlocal
exit /b 0

REM ---- one JSON_USE_EXCEPTION=0 runtime run per row, in C++98 mode ----------
:noexc
setlocal
set LABEL=%~1
set GXX=%~2
set O=%OUT%\%LABEL%-noexc
mkdir "%O%" 2>nul

echo --- %LABEL% JSON_USE_EXCEPTION=0 (c++98) ---
cd /d "%O%"
"%GXX%" -std=c++98 %FLAGS% -DJSON_USE_EXCEPTION=0 -I"%ROOT%\include" -I"%ROOT%\src\test_lib_json" -static "%ROOT%\src\lib_json\json_reader.cpp" "%ROOT%\src\lib_json\json_value.cpp" "%ROOT%\src\lib_json\json_writer.cpp" "%ROOT%\src\test_lib_json\main.cpp" "%ROOT%\src\test_lib_json\jsontest.cpp" "%ROOT%\src\test_lib_json\fuzz.cpp" -o test_noexc.exe > build.log 2>&1
if errorlevel 1 ( echo [FAILED] see "%O%\build.log" & type build.log & endlocal & exit /b 1 )
"%O%\test_noexc.exe" > run.log 2>&1
set RC=%errorlevel%
findstr /C:"tests passed" run.log
if not "%RC%"=="0" ( echo [FAILED] see "%O%\run.log" & type run.log & endlocal & exit /b 1 )
if errorlevel 1 ( echo [FAILED] summary missing in "%O%\run.log" & type run.log & endlocal & exit /b 1 )
endlocal
exit /b 0
