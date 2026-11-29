@echo off
rem Starts the ch MCP server (Clone Hero) for this checkout; .mcp.json runs this file.
rem
rem The front, ch_mcp.exe, runs as a copy in a fresh folder in the temp
rem folder, the way tools\hydra_mcp.cmd runs hydra_mcp.exe: Windows will not
rem let a build replace an exe that is running, so a front run in place would
rem make every build of ch_mcp fail while a session is open. run_limits.json
rem goes beside the copy, because the front reads its caps from beside itself
rem (tools\ch_host\waits.cpp).
rem
rem The worker, ch_host.exe, is the command after "--" and runs from the build
rem folder itself, so ch_reload starts whatever ch_host.exe was built last.
rem
rem stdout is the MCP stream to Claude Code, so nothing here may write to it:
rem every command's own output goes to nul, and this file's messages go to
rem stderr. The file has no goto labels and no bracketed blocks, for the
rem reasons tools\hydra_mcp.cmd gives.

setlocal

rem The checkout is the folder above this file's own, as an absolute path.
for %%I in ("%~dp0..") do set "REPO=%%~fI"
set "SRC=%REPO%\build-cpp\Release"
set "BASE=%TEMP%\ch_mcp"

if not exist "%SRC%\ch_mcp.exe" >&2 echo ch_mcp.cmd: %SRC%\ch_mcp.exe is not built. Ask the main session to build the ch_mcp target. & exit /b 1
if not exist "%SRC%\ch_host.exe" >&2 echo ch_mcp.cmd: %SRC%\ch_host.exe is not built. Ask the main session to build the ch_host target. & exit /b 1

rem Remove the copies earlier sessions left, only those a day old or older.
rem A copy whose front still runs holds its files open, so its delete fails
rem and is left alone, silently.
if not exist "%BASE%" mkdir "%BASE%" >nul 2>nul
forfiles /p "%BASE%" /d -1 /c "cmd /c if @isdir==TRUE rd /s /q @path" >nul 2>nul

rem A fresh folder for this front, named as tools\hydra_mcp.cmd names its own.
set "STAMP=%TIME::=%"
set "STAMP=%STAMP:.=%"
set "STAMP=%STAMP:,=%"
set "STAMP=%STAMP: =0%"
set "RUN="
set "TRY=%BASE%\%STAMP%_%RANDOM%"
mkdir "%TRY%" >nul 2>nul && set "RUN=%TRY%"
if not defined RUN set "TRY=%BASE%\%STAMP%_%RANDOM%_%RANDOM%"
if not defined RUN mkdir "%TRY%" >nul 2>nul && set "RUN=%TRY%"
if not defined RUN set "TRY=%BASE%\%STAMP%_%RANDOM%_%RANDOM%_%RANDOM%"
if not defined RUN mkdir "%TRY%" >nul 2>nul && set "RUN=%TRY%"
if not defined RUN >&2 echo ch_mcp.cmd: could not make a fresh folder under %BASE% & exit /b 1

copy /y "%SRC%\ch_mcp.exe" "%RUN%\" >nul 2>nul
if errorlevel 1 >&2 echo ch_mcp.cmd: could not copy %SRC%\ch_mcp.exe to %RUN% & exit /b 1
rem ch_mcp.exe loads mimalloc.dll, which loads mimalloc-redirect.dll; Windows
rem finds them only beside the exe, so they go beside the copy too, as
rem tools\hydra_mcp.cmd does for its own exe. hydra_use_mimalloc in
rem CMakeLists.txt decides whether a build has them; a build without them
rem copies only the exe.
if exist "%SRC%\mimalloc.dll" copy /y "%SRC%\mimalloc.dll" "%RUN%\" >nul 2>nul
if errorlevel 1 >&2 echo ch_mcp.cmd: could not copy %SRC%\mimalloc.dll to %RUN% & exit /b 1
if exist "%SRC%\mimalloc-redirect.dll" copy /y "%SRC%\mimalloc-redirect.dll" "%RUN%\" >nul 2>nul
if errorlevel 1 >&2 echo ch_mcp.cmd: could not copy %SRC%\mimalloc-redirect.dll to %RUN% & exit /b 1
copy /y "%SRC%\run_limits.json" "%RUN%\" >nul 2>nul
if errorlevel 1 >&2 echo ch_mcp.cmd: could not copy %SRC%\run_limits.json to %RUN% & exit /b 1

"%RUN%\ch_mcp.exe" -- "%SRC%\ch_host.exe"
exit /b %ERRORLEVEL%
