@echo off
title 交互装置 - Web 渲染器模式
chcp 65001 >nul

cd /d "%~dp0"

set PYTHON=D:\ComfyUI-aki-v2\python\python.exe
set HTTP_PORT=8080
set WS_PORT=8765

echo ==========================================
echo   快速启动：仅 Web 渲染器
echo   （AI 模拟模式下直接查看效果）
echo ==========================================

:: 打开浏览器
start http://127.0.0.1:%HTTP_PORT%/ 2>nul
echo 浏览器访问: http://127.0.0.1:%HTTP_PORT%/
echo.
echo 按 Ctrl+C 停止服务
echo.

:: 启动 HTTP 服务
%PYTHON% -m http.server %HTTP_PORT% -d renderer

pause
