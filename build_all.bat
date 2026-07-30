@echo off
cd /d "%~dp0"
DEL build-log.txt 2>nul
"C:\Program Files (x86)\Microsoft Visual Studio\2019\Enterprise\Common7\IDE\devenv.com" build\JSONCPP.sln /rebuild "Debug|x64" /Out build-log.txt
echo EXIT=%errorlevel%
