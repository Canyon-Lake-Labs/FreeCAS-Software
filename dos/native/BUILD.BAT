@ECHO OFF
REM Build FREECAS.EXE on FreeDOS/DOS with OpenWatcom installed.
REM Run from the dos\native directory.

IF "%WATCOM%"=="" SET WATCOM=C:\WATCOM
SET INCLUDE=%WATCOM%\H

wcc -ms -0 -zq -bt=dos -os -w3 -fo=main.obj src\main.c
IF ERRORLEVEL 1 GOTO fail
wcc -ms -0 -zq -bt=dos -os -w3 -fo=line.obj src\line.c
IF ERRORLEVEL 1 GOTO fail
wcc -ms -0 -zq -bt=dos -os -w3 -fo=cmds.obj src\cmds.c
IF ERRORLEVEL 1 GOTO fail

wlink system dos name freecas.exe file {main.obj line.obj cmds.obj} library clibs option stack=8192
IF ERRORLEVEL 1 GOTO fail

ECHO.
ECHO Built freecas.exe
GOTO done

:fail
ECHO.
ECHO Build failed.
EXIT /B 1

:done
