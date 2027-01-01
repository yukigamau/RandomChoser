@echo off
setlocal
rem Run after an x64 Release build with Visual Studio 2026.
if not defined VCToolsInstallDir call "%ProgramFiles%\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64
set "root=%~dp0.."
set "modules=%root%\sqlite\x64\Release"
set "work=%TEMP%\RandomChoser-%RANDOM%-%RANDOM%"
mkdir "%work%" || exit /b 1
pushd "%work%" || exit /b 1
cl /nologo /EHsc /std:c++23 /permissive- /MD /sdl /fp:precise /DNDEBUG /O2 /GL /reference "std=%modules%\microsoft\STL\std.ixx.ifc" /reference "sqlite=%modules%\sqlite.ixx.ifc" /reference "sqlitedefault=%modules%\sqlitedefault.ixx.ifc" /reference "dataread=%modules%\dataRead.ixx.ifc" "%~dp0data.cpp" "%root%\x64\Release\sqlite.lib" user32.lib gdi32.lib bcrypt.lib || exit /b 1
data.exe
set "result=%errorlevel%"
popd
exit /b %result%

