@ECHO OFF
REM FreeCAS 2.0 - keep both DOS boot paths pointed at the FreeCAS startup script.
REM The FreeDOS kernel is configured with SHELL=... /P=\FDAUTO.BAT, so this file
REM is normally not reached; it exists so a stock COMMAND.COM boot still works.
CALL \FDAUTO.BAT
