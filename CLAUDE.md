# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## 系统架构（3 层）

```
摄像头 → AI 管线 (Python) ──UDP──→ 中继 (Python) ──WebSocket──→ 渲染器 (Web/OF)
```

### Layer 1: AI 管线 (`python_ai/main.py`)
- **Camera**: 线程化摄像头捕获（OpenCV），通过 `CAP_DSHOW` 驱动
- **FaceMeshDetector**: MediaPipe Face Mesh → 40 个嘴部关键点平均坐标（归一化 0~1）
  - 关键点索引：`LIPS_INDICES = [61, 146, 91, 181, ...]`（外唇+内唇）
- **ObjectDetector**: YOLOv8-nano → bbox 归一化坐标（每 2 帧）
- **ASREngine**: sounddevice → Silero VAD → faster-whisper tiny（双线程管线）
  - 自动优选 "Hands-Free" 或 "Microphone" 音频设备
- **AIPipeline**: 主循环，组合以上模块 → UDP JSON（~30fps）
- 嘴部位置使用 `lerp(prev, new, 0.3)` 低通滤波平滑

### Layer 2: 中继 (`python_ai/udp_relay.py`)
- `UdpRelay`: asyncio UDP datagram endpoint → WebSocket Server
- 验证 JSON 有效性后广播给所有 WebSocket 客户端
- 命令行参数：`python udp_relay.py [udp_port=12345] [ws_port=8765]`

### Layer 3a: Web 渲染器 (`renderer/index.html`)
- 单文件 HTML，纯 Canvas 2D API，无外部依赖
- `SDF` 类：2-pass Euclidean Distance Transform + 双线性插值采样 + 梯度计算
- `CharParticle` 类：流场对流 + SDF 排斥 + 粒子间排斥 + 阻尼 + 动态大小
- 离线时自动切换 **AI 模拟模式**（画 8 字、模拟障碍物、每 3 秒产文字）
- 视觉：速度驱动大小、SDF 驱动颜色（4 色板）、残影 trail Canvas、shadow glow

### Layer 3b: openFrameworks 渲染器 (`of_project/src/`)
- `UdpReceiver`: ofxUDP + ofxJSON 解析，与 Python 侧 SceneFrame 数据结构对齐
- `FlowField`: CPU 2-pass EDT + 双线性插值 + Curl Noise
- `ParticleSystem` / `MouthEmitter`: 与 Web 侧一致的物理模型
- 快捷键：`g` 切换 GUI 面板，`c` 切换摄像头背景

## 数据流

### UDP JSON 协议（localhost, ~2KB/frame, 30fps）

```json
{
  "timestamp": 12345678.9,
  "mouth": {"x": 0.45, "y": 0.62},
  "text_buffer": [{"char": "H", "age_s": 0.1}],
  "obstacles": [{"id": 0, "cx": 0.3, "cy": 0.4, "w": 0.2, "h": 0.3, "label": "person"}],
  "sdf_grid": {"w": 64, "h": 64, "data": [...]}
}
```

renderer 通过 WebSocket 接收此 JSON，在 `onSceneFrame()` 中分发。

## 核心算法

### SDF 计算（2-pass EDT）
1. 用 `cv2.ellipse()` 在 mask 上画 YOLO bbox 椭圆
2. `cv2.distanceTransform(255 - mask, DIST_L2, 5)` 或手动 2-pass
3. 归一化为 0~1
4. 中心差分求梯度 → 归一化方向向量

### 粒子物理更新（每帧）
```
vel += flowField.sample(pos) * strength    // 流场对流
vel += sdfGradient * repelStrength         // SDF 排斥（dist < 0.08 时）
vel += interParticleRepel()                // 粒子间排斥（半径 0.02）
vel *= damping                             // 阻尼
pos += vel                                 // 位置更新
life -= dt / lifeTime                      // 生命周期
size = lerp(size, fontSize + speed*30, 0.08)  // 动态大小
```

## 启动命令

### 完整模式（需摄像头、麦克风）
```bash
# Python 路径: D:\ComfyUI-aki-v2\python\python.exe
# 终端 1 - 中继
python python_ai/udp_relay.py 12345 8765
# 终端 2 - AI 管线
python python_ai/main.py
# 浏览器打开 renderer/index.html 或 http://localhost:8765 通过中继直连
```

### 预览模式（无摄像头）
双击 `start_web_only.bat` 或直接用 HTTP 服务 `renderer/` 目录。离线时 Web 渲染器自动进入 AI 模拟模式。

## 配置说明

所有配置在 `python_ai/config.py` 中，单例 `config`。关键参数：
- `camera_index`：摄像头编号（默认 0）
- `whisper_model_size`：模型大小 (`tiny`/`base`/`small`)
- `yolo_model`：YOLO 模型路径（默认 `yolov8n.pt`，首次自动下载）
- `udp_port` / `udp_send_interval`：UDP 通信参数

## 已知问题

- **Python 3.12 兼容**：文件顶部有 `pkgutil.ImpImporter` 补丁（`ctranslate2` 依赖），如在纯 Python 3.11 环境运行可移除
- **YOLO 模型**：首次启动自动下载 `yolov8n.pt`，需网络
- **音频设备**：自动选带 "Hands-Free" 的设备，建议连接蓝牙耳机/麦克风
- **OF 编译**：Windows 需 Visual Studio 2022 + OF Project Generator
