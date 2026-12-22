@echo off
REM ===========================================================================
REM  Extra gates that the main compatibility scripts do not cover:
REM
REM    [1] JSON_NO_INT64 configuration on VS2019 x64:
REM          compile all three library copies with /DJSON_NO_INT64, then run
REM          the focused runtime checks in gate\no64_check.cpp (32-bit
REM          LargestUInt must not wrap inside number parsing).
REM    [2] Floating-point parse exactness on a toolchain whose FP evaluation
REM          uses x87 excess precision (gcc i686 without -msse2 -mfpmath=sse),
REM          plus an SSE2 build where the mantissa fast path is active.
REM          Compares every literal bit-for-bit against strtod().
REM
REM  Toolchain roots come from MINGW12_HOME when set, otherwise D:\dev\MinGW-12.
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
set OUT=%ROOT%\_test_extra

if not defined MINGW12_HOME set MINGW12_HOME=D:\dev\MinGW-12
set GXX=%MINGW12_HOME%\bin\g++.exe

if exist "%OUT%" rmdir /s /q "%OUT%"
mkdir "%OUT%\no64" 2>nul
mkdir "%OUT%\x87" 2>nul
mkdir "%OUT%\sse2" 2>nul

set FAILED=0

REM ---------------------------------------------------------------- [1] no64
echo [1/2] JSON_NO_INT64 (VS2019 x64, all three copies)
call :run_no64
if errorlevel 1 set FAILED=1

REM ------------------------------------------------------- [2] float exactness
echo.
echo [2/2] float parse exactness (gcc i686)
if not exist "%GXX%" (
  echo [ERROR] g++ not found: "%GXX%"
  set FAILED=1
) else (
  call :run_float
  if errorlevel 1 set FAILED=1
)

if "%FAILED%"=="1" (
  echo.
  echo [RESULT] extra gates FAILED
  exit /b 1
)
echo.
echo [RESULT] extra gates PASSED
exit /b 0

REM ---- JSON_NO_INT64: three library copies + focused runtime checks ----------
:run_no64
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2019\Enterprise\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 ( echo [ERROR] vcvars64 failed & endlocal & exit /b 1 )
set CLFLAGS=/nologo /EHsc /W3 /MTd /std:c++14 /utf-8 /D_CRT_SECURE_NO_WARNINGS /DJSON_NO_INT64

cd /d "%OUT%\no64"
echo   src/lib_json...
cl %CLFLAGS% /c /I"%ROOT%\include" /I"%ROOT%\src\lib_json" ^
 "%ROOT%\src\lib_json\json_reader.cpp" "%ROOT%\src\lib_json\json_value.cpp" "%ROOT%\src\lib_json\json_writer.cpp" > src.log 2>&1
if errorlevel 1 ( echo [FAILED] see "%OUT%\no64\src.log" & type src.log & endlocal & exit /b 1 )

echo   dist/jsoncpp.cpp...
cl %CLFLAGS% /c /I"%ROOT%\dist" /I"%ROOT%\include" "%ROOT%\dist\jsoncpp.cpp" > dist.log 2>&1
if errorlevel 1 ( echo [FAILED] see "%OUT%\no64\dist.log" & type dist.log & endlocal & exit /b 1 )

echo   src-flat/json...
cl %CLFLAGS% /c /I"%ROOT%\src-flat\json" ^
 "%ROOT%\src-flat\json\json_reader.cpp" "%ROOT%\src-flat\json\json_value.cpp" "%ROOT%\src-flat\json\json_writer.cpp" > flat.log 2>&1
if errorlevel 1 ( echo [FAILED] see "%OUT%\no64\flat.log" & type flat.log & endlocal & exit /b 1 )

echo   runtime checks...
cl %CLFLAGS% /I"%ROOT%\include" /I"%ROOT%\src\lib_json" ^
 "%ROOT%\gate\no64_check.cpp" json_reader.obj json_value.obj json_writer.obj /Fe:no64_check.exe > check.log 2>&1
if errorlevel 1 ( echo [FAILED] see "%OUT%\no64\check.log" & type check.log & endlocal & exit /b 1 )
.\no64_check.exe
if errorlevel 1 ( endlocal & exit /b 1 )
echo   [OK] JSON_NO_INT64: three copies compile, runtime checks pass
endlocal
exit /b 0

REM ---- float exactness: x87 (fast path disabled) and SSE2 (fast path on) ----
:run_float
setlocal
for %%G in ("%GXX%") do set "GXXDIR=%%~dpG"
set PATH=%GXXDIR%;%PATH%

echo   x87 build...
cd /d "%OUT%\x87"
"%GXX%" -std=c++98 -O2 -I"%ROOT%\include" -I"%ROOT%\src\lib_json" ^
 "%ROOT%\src\lib_json\json_reader.cpp" "%ROOT%\src\lib_json\json_value.cpp" "%ROOT%\src\lib_json\json_writer.cpp" ^
 "%ROOT%\gate\float_exact_check.cpp" -o float_x87.exe > build.log 2>&1
if errorlevel 1 ( echo [FAILED] see "%OUT%\x87\build.log" & type build.log & endlocal & exit /b 1 )
.\float_x87.exe
if errorlevel 1 ( endlocal & exit /b 1 )

echo   SSE2 build...
cd /d "%OUT%\sse2"
"%GXX%" -std=c++98 -O2 -msse2 -mfpmath=sse -I"%ROOT%\include" -I"%ROOT%\src\lib_json" ^
 "%ROOT%\src\lib_json\json_reader.cpp" "%ROOT%\src\lib_json\json_value.cpp" "%ROOT%\src\lib_json\json_writer.cpp" ^
 "%ROOT%\gate\float_exact_check.cpp" -o float_sse2.exe > build.log 2>&1
if errorlevel 1 ( echo [FAILED] see "%OUT%\sse2\build.log" & type build.log & endlocal & exit /b 1 )
.\float_sse2.exe
if errorlevel 1 ( endlocal & exit /b 1 )
echo   [OK] float parsing bit-exact on x87 and SSE2 builds
endlocal
exit /b 0
