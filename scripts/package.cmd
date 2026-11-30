@echo off
rem Builds the release into out\WinCust: both programs and the page they show.
setlocal
cd /d "%~dp0.."
pushd ui || exit /b 1
call npm ci --no-fund --no-audit || exit /b 1
call npm run build || exit /b 1
popd
call "%~dp0dev.cmd" cmake --preset release || exit /b 1
call "%~dp0dev.cmd" cmake --build --preset release --target WinCust WinCustEngine || exit /b 1
if exist out\WinCust rmdir /s /q out\WinCust
mkdir out\WinCust || exit /b 1
copy /y build\release\WinCust.exe out\WinCust\ >nul || exit /b 1
copy /y build\release\WinCustEngine.exe out\WinCust\ >nul || exit /b 1
copy /y LICENSE out\WinCust\ >nul || exit /b 1
copy /y third_party\nlohmann\LICENSE.MIT out\WinCust\LICENSE-nlohmann-json.txt >nul || exit /b 1
copy /y build\release\_deps\webview2-src\LICENSE.txt out\WinCust\LICENSE-webview2.txt >nul || exit /b 1
xcopy /e /i /q /y ui\dist out\WinCust\ui >nul || exit /b 1
dir /s /-c out\WinCust | findstr /r "File(s)"
