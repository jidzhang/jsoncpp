@echo off
REM ===========================================================================
REM  Regenerate the derived trees dist/ and src-flat/ from src/lib_json +
REM  include/json.  Both trees are git-ignored: they are build products.
REM  Arguments are passed through: dist | flat (default: both).
REM ===========================================================================
setlocal
cd /d "%~dp0"

python -c "import sys" >nul 2>&1
if errorlevel 1 goto try_py
set "PY=python"
goto run

:try_py
py -3 -c "import sys" >nul 2>&1
if errorlevel 1 goto try_abs
set "PY=py -3"
goto run

:try_abs
if not exist "C:\Program Files\Python313\python3.exe" goto no_python
set "PY=C:\Program Files\Python313\python3.exe"

:run
%PY% -B "%~dp0gen_copies.py" %*
exit /b %errorlevel%

:no_python
echo [ERROR] no Python 3 interpreter found (tried python, py -3, Python313)
exit /b 1
