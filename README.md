# 实时交互文字粒子艺术装置

摄像头人脸检测 + 语音识别 + 文字粒子 = 实时交互艺术装置

## 系统架构

```
摄像头
  ├── Python AI Pipeline ──UDP JSON──→ UDP → WebSocket 中继 ──→ 浏览器 Canvas 渲染器
  │   ├── MediaPipe Face Mesh → 嘴部坐标
  │   ├── faster-whisper → ASR 文字
  │   └── YOLOv8-nano → 物体检测/遮挡物
  │                       
  └── openFrameworks 渲染器（可选，更高性能）
```

## 快速启动

### 方式一：完整模式（需要摄像头）

```bash
# 1. 安装依赖
pip install -r python_ai/requirements.txt -i https://pypi.tuna.tsinghua.edu.cn/simple
pip install -r python_ai/requirements_relay.txt -i https://pypi.tuna.tsinghua.edu.cn/simple

# 2. 启动中继（终端 1）
python -m python_ai.udp_relay 12345 8765

# 3. 启动 AI 管线（终端 2）
python -m python_ai.main

# 4. 打开浏览器
# 访问 http://127.0.0.1:8765 或直接打开 renderer/index.html
```

或直接双击 `start.bat`

### 方式二：仅 Web 渲染器预览

打开 `renderer/index.html` 即可看到模拟粒子效果（无 AI 输入时显示默认动画）。

## 项目结构

```
interactive-art/
├── python_ai/
│   ├── main.py          # AI 主管线（人脸 + ASR + YOLO + UDP）
│   ├── config.py        # 配置文件
│   ├── udp_relay.py     # UDP → WebSocket 中继
│   ├── requirements.txt # 依赖
│   └── requirements_relay.txt
├── renderer/
│   └── index.html       # Canvas 粒子渲染器（Web 版）
├── of_project/
│   ├── src/
│   │   ├── ofApp.h/cpp        # 主应用
│   │   ├── UdpReceiver.h/cpp  # UDP 接收
│   │   ├── FlowField.h/cpp    # SDF + 流场
│   │   └── ParticleSystem.h/cpp # 粒子 + 发射器
│   ├── addons.make
│   └── config.make
├── start.bat            # 一键启动
└── start_web_only.bat   # 仅 Web 模式
```

## 控制参数

| 参数 | 默认值 | 说明 |
|------|--------|------|
| 粒子上限 | 3000 | 最大同时粒子数 |
| 发射速率 | 2 | 每帧发射字符数 |
| 流场强度 | 0.3 | 粒子沿物体流动的强度 |
| SDF 排斥力 | 0.5 | 粒子避开物体的力度 |
| 阻尼 | 0.94 | 粒子运动衰减 |
| 粒子寿命 | 5s | 粒子存活时间 |
| 色板 | 霓虹 | 霓虹/火焰/深海/单色 |

关于色板的视觉线索：
- **霓虹**: 靠近物体暖橙色 → 空旷区冷蓝色
- **火焰**: 橙红到暗红
- **深海**: 蓝紫色系
- **单色**: 纯白渐变

## openFrameworks 编译

1. 解压 `of_v0.12.1_vs_64_release.zip`（位于 `AAAAA/` 目录）
2. 使用 OF Project Generator 导入 `of_project/` 
3. 在 Visual Studio 2022 中编译运行
4. 按 `g` 切换 GUI 面板，`c` 切换摄像头背景

## 技术要点

- **嘴部位置平滑**: `lerp(prev, new, 0.3)` 低通滤波去抖动
- **SDF**: 2-pass Euclidean Distance Transform（CPU O(n)）
- **流场**: SDF 梯度 + Curl Noise
- **粒子物理**: 流场对流 + SDF 排斥 + 粒子间排斥 + 阻尼
- **视觉质感**: 速度驱动大小、SDF 驱动颜色、残影 FBO

## 许可

MIT
