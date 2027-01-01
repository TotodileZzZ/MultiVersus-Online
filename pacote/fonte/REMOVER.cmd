@echo off
title MultiVersus Online - remover
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0arquivos\instalar.ps1" -Remover
echo.
pause
