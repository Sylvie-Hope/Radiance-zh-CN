@echo off
setlocal
chcp 65001 >nul
title Radiance - GitHub
echo 正在启动 Radiance 中文版发布工具……
set "mode="
if /i "%~1"=="-CheckOnly" set "mode=-CheckOnly"
set "PSModulePath="
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0发布中文版.ps1" %mode%
set "result=%errorlevel%"
if not "%result%"=="0" echo 发布未完成，请查看上方提示。
if not defined mode pause
exit /b %result%
