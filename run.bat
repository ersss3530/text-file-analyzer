@echo off
chcp 65001 >nul
cd /d "%~dp0"
title Text file analyzer
text_analyzer.exe
pause
