@echo off
REM ===========================================================================
REM  Microbenchmark runner for jsoncpp-00.11.0 (VS2019 x64 /O2 + VS2005 x86 /O2)
REM ===========================================================================
setlocal
cd /d "%~dp0"
set ROOT=%cd%
set OUT=%ROOT%\_bench

if exist "%OUT%" rmdir /s /q "%OUT%"
mkdir "%OUT%\vs2019"
mkdir "%OUT%\vs2005"

echo ===== [1/2] VS2019 x64 Release (/O2 /std:c++14) =====
call :run_vs2019
if errorlevel 1 exit /b 1

echo.
echo ===== [2/2] VS2005 x86 Release (/O2 C++03) =====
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
cl /nologo /O2 /EHsc /MT /W3 /std:c++14 /utf-8 /D_CRT_SECURE_NO_WARNINGS /DNDEBUG ^
 /I"%ROOT%\include" /I"%ROOT%\src\lib_json" ^
 "%ROOT%\src\lib_json\json_reader.cpp" ^
 "%ROOT%\src\lib_json\json_value.cpp" ^
 "%ROOT%\src\lib_json\json_writer.cpp" ^
 "%ROOT%\bench\jsoncpp_bench.cpp" ^
 /Fe"%OUT%\vs2019\jsoncpp_bench.exe" > build.log 2>&1
if errorlevel 1 (
  echo [BUILD FAILED] VS2019 bench
  type build.log
  endlocal & exit /b 1
)
"%OUT%\vs2019\jsoncpp_bench.exe"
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
cl /nologo /O2 /EHsc /MT /W3 /D_CRT_SECURE_NO_WARNINGS /DNDEBUG ^
 /I"%ROOT%\include" /I"%ROOT%\src\lib_json" ^
 "%ROOT%\src\lib_json\json_reader.cpp" ^
 "%ROOT%\src\lib_json\json_value.cpp" ^
 "%ROOT%\src\lib_json\json_writer.cpp" ^
 "%ROOT%\bench\jsoncpp_bench.cpp" ^
 /Fe"%OUT%\vs2005\jsoncpp_bench.exe" > build.log 2>&1
if errorlevel 1 (
  echo [BUILD FAILED] VS2005 bench
  type build.log
  endlocal & exit /b 1
)
"%OUT%\vs2005\jsoncpp_bench.exe"
set RC=%errorlevel%
endlocal & exit /b %RC%
