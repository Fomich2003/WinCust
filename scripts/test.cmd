@echo off
rem Configures, builds and tests the debug preset.
cd /d "%~dp0.."
call "%~dp0dev.cmd" cmake --preset debug || exit /b 1
call "%~dp0dev.cmd" cmake --build --preset debug || exit /b 1
call "%~dp0dev.cmd" ctest --preset debug || exit /b 1
