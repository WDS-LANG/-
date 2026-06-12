@echo off
title 交互文字粒子装置
chcp 65001 >nul

cd /d "%~dp0"

:: Python 路径（使用 ComfyUI 内置 Python，预装了 torch/whisper/mediapipe/yolo）
set PYTHON=D:\ComfyUI-aki-v2\python\python.exe
set HTTP_PORT=8080
set UDP_PORT=12345
set WS_PORT=8765

echo ==========================================
echo   实时交互文字粒子装置
echo   Interactive Typography Art Installation
echo ==========================================
echo.

:: 检查 Python
%PYTHON% --version >nul 2>&1 || ( echo 错误: 未找到 Python & pause & exit /b 1 )

:: Step 1: 安装缺失依赖
echo [1/3] 检查依赖...
%PYTHON% -c "import silero_vad" 2>nul
if %errorlevel% neq 0 (
    echo 安装 silero-vad...
    %PYTHON% -m pip install silero-vad -i https://pypi.tuna.tsinghua.edu.cn/simple
    if %errorlevel% neq 0 (
        echo 镜像超时，尝试默认源...
        %PYTHON% -m pip install silero-vad
    )
)

:: Step 2: 启动 UDP 中继（后台）
echo [2/4] 启动 UDP → WebSocket 中继...
start "UDP-Relay" %PYTHON% -m python_ai.udp_relay %UDP_PORT% %WS_PORT%

:: 等待中继启动
timeout /t 2 /nobreak >nul

:: Step 3: 启动 AI 管线（后台）
echo [3/4] 启动 AI 管线...
start "AI-Pipeline" %PYTHON% -m python_ai.main

:: 等待 AI 启动
timeout /t 3 /nobreak >nul

:: Step 4: 启动 HTTP 服务 + 打开浏览器
echo [4/4] 启动 Web 渲染服务...
start http://127.0.0.1:%HTTP_PORT%/ 2>nul
echo 浏览器访问: http://127.0.0.1:%HTTP_PORT%/
echo.
echo 按 Ctrl+C 停止所有服务
echo.
%PYTHON% -m http.server %HTTP_PORT% -d renderer

echo.
pause
