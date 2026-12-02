@echo off
rem Builds the release into out\WinCust, or into the folder given as the first argument.
setlocal
set "TARGET=out\WinCust"
if not "%~1"=="" set "TARGET=%~1"
cd /d "%~dp0.."
pushd ui || exit /b 1
call npm ci --no-fund --no-audit || exit /b 1
call npm run build || exit /b 1
popd
call "%~dp0dev.cmd" cmake --preset release || exit /b 1
call "%~dp0dev.cmd" cmake --build --preset release --target WinCust WinCustEngine || exit /b 1
if exist "%TARGET%" rmdir /s /q "%TARGET%" || exit /b 1
mkdir "%TARGET%" || exit /b 1
copy /y build\release\WinCust.exe "%TARGET%\" >nul || exit /b 1
copy /y build\release\WinCustEngine.exe "%TARGET%\" >nul || exit /b 1
copy /y LICENSE "%TARGET%\" >nul || exit /b 1
copy /y third_party\nlohmann\LICENSE.MIT "%TARGET%\LICENSE-nlohmann-json.txt" >nul || exit /b 1
copy /y build\release\_deps\webview2-src\LICENSE.txt "%TARGET%\LICENSE-webview2.txt" >nul || exit /b 1
xcopy /e /i /q /y ui\dist "%TARGET%\ui" >nul || exit /b 1
dir /s /-c "%TARGET%" | findstr /r "File(s)"
