@echo off
REM ===========================================================================
REM  Microbenchmark runner for jsoncpp-00.11.0
REM    - VS2019 x64 Release (/O2 /std:c++14): large + small (alloc stats)
REM    - VS2019 x64 Release (/O2 /std:c++14 /GR-): small (RTTI-off check)
REM    - VS2005 x86 Release (/O2 C++03): large + small (alloc stats)
REM  Optional env vars:
REM    BENCH_SRC=<path>     jsoncpp root to benchmark (defaults to this repo)
REM    BENCH_ONLY=large|small
REM    BENCH_SKIP_VS2005=1  skip VS2005 (useful when BENCH_SRC is C++11-only)
REM ===========================================================================
setlocal
cd /d "%~dp0"
set ROOT=%cd%
set SRC=%ROOT%
if defined BENCH_SRC set SRC=%BENCH_SRC%
set OUT=%ROOT%\_bench

if exist "%OUT%" rmdir /s /q "%OUT%"
mkdir "%OUT%\vs2019"
mkdir "%OUT%\vs2019_nortti"
mkdir "%OUT%\vs2005"

echo ===== [1/3] VS2019 x64 Release (/O2 /std:c++14, RTTI=ON) =====
call :run_vs2019
if errorlevel 1 exit /b 1

if /I "%BENCH_ONLY%"=="large" goto :after_nortti
echo.
echo ===== [2/3] VS2019 x64 Release (/O2 /std:c++14 /GR-, RTTI=OFF) =====
call :run_vs2019_nortti
if errorlevel 1 exit /b 1
:after_nortti

if "%BENCH_SKIP_VS2005%"=="1" exit /b 0
echo.
echo ===== [3/3] VS2005 x86 Release (/O2 C++03) =====
call :run_vs2005
if errorlevel 1 exit /b 1

exit /b 0

:run_vs2019
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\Enterprise\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 (
  echo [ERROR] VS2019 vcvars64 failed
  endlocal & exit /b 1
)
cd /d "%OUT%\vs2019"
if /I not "%BENCH_ONLY%"=="small" (
  cl /nologo /O2 /EHsc /MT /W3 /std:c++14 /utf-8 /D_CRT_SECURE_NO_WARNINGS /DNDEBUG ^
   /I"%SRC%\include" /I"%SRC%\src\lib_json" ^
   "%SRC%\src\lib_json\json_reader.cpp" ^
   "%SRC%\src\lib_json\json_value.cpp" ^
   "%SRC%\src\lib_json\json_writer.cpp" ^
   "%ROOT%\bench\jsoncpp_bench.cpp" ^
   /Fe"%OUT%\vs2019\jsoncpp_bench.exe" > build_large.log 2>&1
  if errorlevel 1 (
    echo [BUILD FAILED] VS2019 large bench
    type build_large.log
    endlocal & exit /b 1
  )
  "%OUT%\vs2019\jsoncpp_bench.exe"
  if errorlevel 1 (
    endlocal & exit /b 1
  )
)
if /I not "%BENCH_ONLY%"=="large" (
  echo.
  echo --- VS2019 x64 Small-Payload + Alloc Benchmark ---
  cl /nologo /O2 /EHsc /MT /W3 /std:c++14 /utf-8 /D_CRT_SECURE_NO_WARNINGS /DNDEBUG ^
   /I"%SRC%\include" /I"%SRC%\src\lib_json" ^
   "%SRC%\src\lib_json\json_reader.cpp" ^
   "%SRC%\src\lib_json\json_value.cpp" ^
   "%SRC%\src\lib_json\json_writer.cpp" ^
   "%ROOT%\bench\jsoncpp_small_bench.cpp" ^
   /Fe"%OUT%\vs2019\jsoncpp_small_bench.exe" > build_small.log 2>&1
  if errorlevel 1 (
    echo [BUILD FAILED] VS2019 small bench
    type build_small.log
    endlocal & exit /b 1
  )
  "%OUT%\vs2019\jsoncpp_small_bench.exe"
  if errorlevel 1 (
    endlocal & exit /b 1
  )
)
endlocal & exit /b 0

:run_vs2019_nortti
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\Enterprise\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 (
  echo [ERROR] VS2019 vcvars64 failed
  endlocal & exit /b 1
)
cd /d "%OUT%\vs2019_nortti"
cl /nologo /O2 /EHsc /MT /W3 /GR- /std:c++14 /utf-8 /D_CRT_SECURE_NO_WARNINGS /DNDEBUG ^
 /I"%SRC%\include" /I"%SRC%\src\lib_json" ^
 "%SRC%\src\lib_json\json_reader.cpp" ^
 "%SRC%\src\lib_json\json_value.cpp" ^
 "%SRC%\src\lib_json\json_writer.cpp" ^
 "%ROOT%\bench\jsoncpp_small_bench.cpp" ^
 /Fe"%OUT%\vs2019_nortti\jsoncpp_small_bench.exe" > build_small.log 2>&1
if errorlevel 1 (
  echo [BUILD FAILED] VS2019 RTTI-off small bench
  type build_small.log
  endlocal & exit /b 1
)
"%OUT%\vs2019_nortti\jsoncpp_small_bench.exe"
set RC=%errorlevel%
endlocal & exit /b %RC%

:run_vs2005
setlocal
set VC8=%ProgramFiles(x86)%\Microsoft Visual Studio 8\VC
if not exist "%VC8%\vcvarsall.bat" set VC8=%ProgramFiles%\Microsoft Visual Studio 8\VC
call "%VC8%\vcvarsall.bat" x86 >nul 2>&1
if errorlevel 1 (
  echo [ERROR] VS2005 vcvarsall x86 failed
  endlocal & exit /b 1
)
cd /d "%OUT%\vs2005"
if /I not "%BENCH_ONLY%"=="small" (
  cl /nologo /O2 /EHsc /MT /W3 /D_CRT_SECURE_NO_WARNINGS /DNDEBUG ^
   /I"%SRC%\include" /I"%SRC%\src\lib_json" ^
   "%SRC%\src\lib_json\json_reader.cpp" ^
   "%SRC%\src\lib_json\json_value.cpp" ^
   "%SRC%\src\lib_json\json_writer.cpp" ^
   "%ROOT%\bench\jsoncpp_bench.cpp" ^
   /Fe"%OUT%\vs2005\jsoncpp_bench.exe" > build_large.log 2>&1
  if errorlevel 1 (
    echo [BUILD FAILED] VS2005 large bench
    type build_large.log
    endlocal & exit /b 1
  )
  "%OUT%\vs2005\jsoncpp_bench.exe"
  if errorlevel 1 (
    endlocal & exit /b 1
  )
)
if /I not "%BENCH_ONLY%"=="large" (
  echo.
  echo --- VS2005 x86 Small-Payload + Alloc Benchmark ---
  cl /nologo /O2 /EHsc /MT /W3 /D_CRT_SECURE_NO_WARNINGS /DNDEBUG ^
   /I"%SRC%\include" /I"%SRC%\src\lib_json" ^
   "%SRC%\src\lib_json\json_reader.cpp" ^
   "%SRC%\src\lib_json\json_value.cpp" ^
   "%SRC%\src\lib_json\json_writer.cpp" ^
   "%ROOT%\bench\jsoncpp_small_bench.cpp" ^
   /Fe"%OUT%\vs2005\jsoncpp_small_bench.exe" > build_small.log 2>&1
  if errorlevel 1 (
    echo [BUILD FAILED] VS2005 small bench
    type build_small.log
    endlocal & exit /b 1
  )
  "%OUT%\vs2005\jsoncpp_small_bench.exe"
  if errorlevel 1 (
    endlocal & exit /b 1
  )
)
endlocal & exit /b 0
