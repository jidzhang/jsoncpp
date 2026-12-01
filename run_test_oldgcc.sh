#!/bin/sh
# ===========================================================================
#  Old-compiler compatibility gate, shell entry point.
#  The matrix itself lives in run_test_oldgcc.bat (single source of truth:
#  toolchain x standard, three library copies + unit tests per cell).
#
#  Why delegate: the gcc builds here are native Windows binaries that do not
#  understand MSYS paths (/d/work/...), so a shell script that passes $(pwd)
#  to g++ fails with "No such file or directory". The .bat has no such problem.
#  Usage (MINGW*_HOME and OLDGCC_ONLY are read from the environment):
#  ./run_test_oldgcc.sh
#          OLDGCC_ONLY="MinGW-12" ./run_test_oldgcc.sh
# ===========================================================================
cd "$(dirname "$0")" || exit 1

# Native exe arguments must not be rewritten by MSYS path conversion
# (without MSYS_NO_PATHCONV, "/c" would be turned into "C:/").
MSYS_NO_PATHCONV=1 MSYS2_ARG_CONV_EXCL="*" cmd /c run_test_oldgcc.bat
RC=$?
exit $RC
