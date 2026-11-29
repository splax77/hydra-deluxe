@echo off
rem Starts the hydra MCP server for this checkout; .mcp.json runs this file.
rem
rem It runs a copy of build-cpp\Release\hydra_mcp.exe from a fresh folder in
rem the temp folder, never the built exe itself. Windows will not let a build
rem replace an exe that is running, or the mimalloc DLLs it has loaded, so a
rem server run in place would make every build of this checkout fail while a
rem session is open. The copy is made when the server starts, so a new
rem session picks up the newest build.
rem
rem stdout is the MCP stream to Claude Code, so nothing here may write to it:
rem every command's own output goes to nul, and this file's messages go to
rem stderr. The file has no goto labels and no bracketed blocks on purpose:
rem cmd can lose a label in a file checked out with LF line ends, and a ")"
rem in a path would end a bracketed block early. On an IF line, everything
rem after the condition, the "& exit" too, runs only when it holds.

setlocal

rem The checkout is the folder above this file's own, as an absolute path.
for %%I in ("%~dp0..") do set "REPO=%%~fI"
set "SRC=%REPO%\build-cpp\Release"
set "BASE=%TEMP%\hydra_mcp"

if not exist "%SRC%\hydra_mcp.exe" >&2 echo hydra_mcp.cmd: %SRC%\hydra_mcp.exe is not built. Ask the main session to build the hydra_mcp target. & exit /b 1

rem Remove the copies earlier sessions left, only those a day old or older: a
rem copy another launcher has just made and is about to run is never touched.
rem A copy whose server still runs holds its files open, so its delete fails
rem and is left alone, silently. forfiles errors when nothing is old enough;
rem that goes to nul too.
if not exist "%BASE%" mkdir "%BASE%" >nul 2>nul
forfiles /p "%BASE%" /d -1 /c "cmd /c if @isdir==TRUE rd /s /q @path" >nul 2>nul

rem A fresh folder for this server. mkdir fails on a folder that exists, so
rem two servers started at once never share one. The name is the time to the
rem hundredth of a second and a random number. %RANDOM% can repeat across two
rem cmd processes started in the same second, so a taken name gets two more
rem tries with more random numbers before the launcher gives up.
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
if not defined RUN >&2 echo hydra_mcp.cmd: could not make a fresh folder under %BASE% & exit /b 1

rem The exe and the DLLs it loads from its own folder. hydra_mcp.exe imports
rem mimalloc.dll, and mimalloc.dll loads mimalloc-redirect.dll. CMakeLists.txt's
rem mimalloc section decides whether a build has them; a build without
rem mimalloc has neither, and only the exe is copied.
copy /y "%SRC%\hydra_mcp.exe" "%RUN%\" >nul 2>nul
if errorlevel 1 >&2 echo hydra_mcp.cmd: could not copy %SRC%\hydra_mcp.exe to %RUN% & exit /b 1
if exist "%SRC%\mimalloc.dll" copy /y "%SRC%\mimalloc.dll" "%RUN%\" >nul 2>nul
if errorlevel 1 >&2 echo hydra_mcp.cmd: could not copy %SRC%\mimalloc.dll to %RUN% & exit /b 1
if exist "%SRC%\mimalloc-redirect.dll" copy /y "%SRC%\mimalloc-redirect.dll" "%RUN%\" >nul 2>nul
if errorlevel 1 >&2 echo hydra_mcp.cmd: could not copy %SRC%\mimalloc-redirect.dll to %RUN% & exit /b 1

"%RUN%\hydra_mcp.exe" --checkout "%REPO%"
exit /b %ERRORLEVEL%
