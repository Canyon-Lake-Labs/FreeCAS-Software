@ECHO OFF
REM FreeCAS 2.0 boot script for the FreeDOS 1.4 base.
REM This is Canyon Lake Labs material (CLL-2.0). The FreeDOS programs it calls
REM are GPLv2 and keep their own licenses.

SET DOSDIR=\FREEDOS
SET PATH=%DOSDIR%\BIN;C:\;C:\FREECAS\BIN
SET TEMP=C:\TEMP
SET TMP=%TEMP%
SET FREECAS=C:\FREECAS
SET OS_NAME=FreeCAS
SET OS_VERSION=2.0
SET DIRCMD=/P /OGN /Y

IF EXIST %DOSDIR%\NLS\NUL SET NLSPATH=%DOSDIR%\NLS
IF EXIST %DOSDIR%\HELP\NUL SET HELPPATH=%DOSDIR%\HELP

alias reboot=fdapm warmboot
alias reset=fdisk /reboot
alias halt=fdapm poweroff
alias shutdown=fdapm poweroff

PROMPT $P$G
CLS
ECHO.
ECHO   FreeCAS 2.0  -  Free Compute Architectural System
ECHO   FreeDOS 1.4 base
ECHO.
ECHO   Copyright (c) 2026 Canyon Lake Labs.
ECHO   FreeCAS layer: Canyon Lake Labs License 2.0.
ECHO   FreeDOS layer: GNU GPL version 2.
ECHO.

IF EXIST C:\FREECAS\BIN\FREECAS.EXE GOTO RunFreeCAS

ECHO   The FreeCAS userland is not installed in this image.
ECHO   The DOS port is not finished yet.
ECHO.
ECHO   See C:\FREECAS\README.TXT and docs\PORTING-TO-FREEDOS.md.
ECHO.
GOTO Done

:RunFreeCAS
C:\FREECAS\BIN\FREECAS.EXE

:Done
