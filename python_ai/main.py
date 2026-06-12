"""
交互艺术装置 — Python AI 管线
摄像头 → MediaPipe 人脸网格(嘴定位) + Silero VAD + faster-whisper(ASR) + YOLOv8(物体检测)
→ UDP JSON → openFrameworks/Web 渲染器
"""
# Python 3.12 兼容补丁：ctranslate2 仍使用已移除的 pkgutil.ImpImporter
import pkgutil
if not hasattr(pkgutil, 'ImpImporter'):
    pkgutil.ImpImporter = pkgutil.zipimporter

from __future__ import annotations

import json
import queue
import socket
import threading
import time
from collections import deque
from dataclasses import dataclass, field, asdict
from typing import Optional

import cv2
import numpy as np

from config import config


# ============================================================
# 数据结构
# ============================================================
@dataclass
class MouthData:
    x: float = 0.5   # 归一化 0~1
    y: float = 0.5

    def smoothed(self, new: "MouthData", factor: float) -> "MouthData":
        return MouthData(
            x=self.x + (new.x - self.x) * factor,
            y=self.y + (new.y - self.y) * factor,
        )


@dataclass
class TextChar:
    char: str
    age_s: float = 0.0


@dataclass
class Obstacle:
    id: int
    cx: float
    cy: float
    w: float
    h: float
    label: str = ""


@dataclass
class SceneFrame:
    timestamp: float
    mouth: MouthData = field(default_factory=MouthData)
    text_buffer: list[TextChar] = field(default_factory=list)
    obstacles: list[Obstacle] = field(default_factory=list)
    sdf_grid: Optional[dict] = None  # {"w":64, "h":64, "data":[...]}


# ============================================================
# 摄像头捕获
# ============================================================
class Camera:
    def __init__(self):
        self.cap: Optional[cv2.VideoCapture] = None
        self.lock = threading.Lock()
        self._frame: Optional[np.ndarray] = None
        self._running = False
        self._thread: Optional[threading.Thread] = None

    def start(self):
        self.cap = cv2.VideoCapture(config.camera_index, cv2.CAP_DSHOW)
        self.cap.set(cv2.CAP_PROP_FRAME_WIDTH, config.camera_width)
        self.cap.set(cv2.CAP_PROP_FRAME_HEIGHT, config.camera_height)
        self.cap.set(cv2.CAP_PROP_FPS, config.camera_fps)
        if not self.cap.isOpened():
            self.cap.release()
            self.cap = cv2.VideoCapture(config.camera_index)
        if not self.cap.isOpened():
            raise RuntimeError("无法打开摄像头")

        self._running = True
        self._thread = threading.Thread(target=self._loop, daemon=True)
        self._thread.start()

    def stop(self):
        self._running = False
        if self._thread:
            self._thread.join(timeout=2)
        if self.cap:
            self.cap.release()

    @property
    def frame(self) -> Optional[np.ndarray]:
        with self.lock:
            return self._frame.copy() if self._frame is not None else None

    def _loop(self):
        while self._running:
            ok, frame = self.cap.read()
            if ok:
                with self.lock:
                    self._frame = frame
            time.sleep(0.01)


# ============================================================
# MediaPipe 人脸网格 → 嘴部关键点
# ============================================================
try:
    import mediapipe as mp
    _mp_face_mesh = mp.solutions.face_mesh
    _HAVE_MP = True
except ImportError:
    _HAVE_MP = False


class FaceMeshDetector:
    """提取嘴部中心坐标（归一化 0~1）"""

    # MediaPipe FaceMesh 嘴部关键点索引（外唇 + 内唇）
    LIPS_INDICES = [
        61, 146, 91, 181, 84, 17, 314, 405, 321, 375,
        291, 409, 270, 269, 267, 0, 37, 39, 40, 185,
        78, 191, 80, 81, 82, 13, 312, 311, 310, 415,
        308, 324, 318, 402, 317, 14, 87, 178, 88, 95,
    ]

    def __init__(self):
        self._model = None
        if _HAVE_MP:
            self._model = _mp_face_mesh.FaceMesh(
                max_num_faces=config.max_num_faces,
                refine_landmarks=config.refine_landmarks,
                min_detection_confidence=0.5,
                min_tracking_confidence=0.5,
            )

    def detect(self, rgb_frame: np.ndarray) -> Optional[MouthData]:
        if self._model is None:
            return None
        h, w = rgb_frame.shape[:2]
        results = self._model.process(rgb_frame)
        if not results.multi_face_landmarks:
            return None

        # 取第一张脸
        landmarks = results.multi_face_landmarks[0].landmark
        # 计算嘴部中心（取所有嘴部关键点的平均）
        cx = sum(landmarks[i].x for i in self.LIPS_INDICES) / len(self.LIPS_INDICES)
        cy = sum(landmarks[i].y for i in self.LIPS_INDICES) / len(self.LIPS_INDICES)
        return MouthData(x=cx, y=cy)


# ============================================================
# YOLOv8 物体检测
# ============================================================
try:
    from ultralytics import YOLO as _YOLO
    _HAVE_YOLO = True
except ImportError:
    _HAVE_YOLO = False


class ObjectDetector:
    def __init__(self):
        self._model = None
        if _HAVE_YOLO:
            self._model = _YOLO(config.yolo_model)
            # warmup
            self._model(np.zeros((640, 640, 3), dtype=np.uint8), verbose=False)

    def detect(self, bgr_frame: np.ndarray) -> list[Obstacle]:
        if self._model is None:
            return []
        h, w = bgr_frame.shape[:2]
        results = self._model(bgr_frame, verbose=False, conf=config.yolo_confidence,
                              iou=config.yolo_iou, classes=config.yolo_classes)
        obstacles = []
        for i, box in enumerate(results[0].boxes):
            x1, y1, x2, y2 = box.xyxy[0].tolist()
            label = results[0].names[int(box.cls[0])] if hasattr(box, 'cls') else ""
            obstacles.append(Obstacle(
                id=i,
                cx=((x1 + x2) / 2) / w,
                cy=((y1 + y2) / 2) / h,
                w=(x2 - x1) / w,
                h=(y2 - y1) / h,
                label=label,
            ))
        return obstacles


# ============================================================
# Silero VAD + faster-whisper ASR
# ============================================================
try:
    import sounddevice as sd
    _HAVE_SD = True
except ImportError:
    _HAVE_SD = False

try:
    from silero_vad import VoiceActivityDetector
    _HAVE_SILERO = True
except ImportError:
    _HAVE_SILERO = False

try:
    from faster_whisper import WhisperModel
    _HAVE_WHISPER = True
except ImportError:
    _HAVE_WHISPER = False


class ASREngine:
    """语音活动检测 + 语音识别"""
    SAMPLE_RATE = 16000
    CHUNK_SEC = 0.5          # 每次读取 0.5s 音频
    CHUNK_SIZE = int(SAMPLE_RATE * CHUNK_SEC)

    def __init__(self):
        self._whisper: Optional[WhisperModel] = None
        self._vad = None
        self._audio_queue: queue.Queue[bytes] = queue.Queue()
        self._text_queue: queue.Queue[str] = queue.Queue()
        self._running = False
        self._record_thread: Optional[threading.Thread] = None
        self._asr_thread: Optional[threading.Thread] = None

        # 初始化 Whisper
        if _HAVE_WHISPER:
            device = config.whisper_device
            if device == "auto":
                device = "cuda" if _HAVE_YOLO else "cpu"  # 简单判断
            compute_type = config.whisper_compute_type
            if compute_type == "auto":
                compute_type = "float16" if device == "cuda" else "int8"
            self._whisper = WhisperModel(
                config.whisper_model_size,
                device=device,
                compute_type=compute_type,
            )

        # 初始化 Silero VAD
        if _HAVE_SILERO:
            self._vad = VoiceActivityDetector()

    def start(self):
        if not (_HAVE_SD and self._whisper):
            return
        self._running = True
        self._record_thread = threading.Thread(target=self._record_loop, daemon=True)
        self._asr_thread = threading.Thread(target=self._asr_loop, daemon=True)
        self._record_thread.start()
        self._asr_thread.start()

    def stop(self):
        self._running = False

    def get_text(self) -> Optional[str]:
        """非阻塞获取识别结果"""
        try:
            return self._text_queue.get_nowait()
        except queue.Empty:
            return None

    def _record_loop(self):
        """麦克风录音 → VAD 过滤 → 送入 ASR 队列"""
        if not _HAVE_SD:
            return

        # 先列出音频设备 -> 选择蓝牙耳机麦克风
        devices = sd.query_devices()
        input_device = None
        for i, dev in enumerate(devices):
            if dev['max_input_channels'] > 0:
                name = dev['name'].lower()
                if 'hands-free' in name or 'headset' in name:
                    input_device = i
                    break
        if input_device is None:
            for i, dev in enumerate(devices):
                if dev['max_input_channels'] > 0:
                    name = dev['name'].lower()
                    if 'microphone' in name or 'mic' in name:
                        input_device = i
                        break
        if input_device is None:
            input_device = sd.default.device[0]

        def callback(indata, frames, _time, _status):
            self._audio_queue.put(indata.copy().tobytes())

        with sd.InputStream(
            samplerate=self.SAMPLE_RATE,
            channels=1,
            blocksize=self.CHUNK_SIZE,
            device=input_device,
            dtype='float32',
            callback=callback,
        ):
            while self._running:
                time.sleep(0.1)

    def _asr_loop(self):
        """从音频队列中取数据 → VAD/Whisper → 文本队列"""
        audio_buffer = np.array([], dtype=np.float32)
        speech_buffer = np.array([], dtype=np.float32)
        is_speaking = False

        while self._running:
            try:
                chunk_bytes = self._audio_queue.get(timeout=0.5)
            except queue.Empty:
                continue

            chunk = np.frombuffer(chunk_bytes, dtype=np.float32)

            # VAD 检测
            if self._vad and _HAVE_SILERO:
                is_speech = self._vad.is_speech(chunk, self.SAMPLE_RATE)
            else:
                # 简单能量检测（无 VAD 时）
                is_speech = np.max(np.abs(chunk)) > 0.02

            if is_speech:
                speech_buffer = np.concatenate([speech_buffer, chunk])
                is_speaking = True
            elif is_speaking and len(speech_buffer) > self.SAMPLE_RATE * 0.3:
                # 说话结束，送识别
                self._transcribe(speech_buffer)
                speech_buffer = np.array([], dtype=np.float32)
                is_speaking = False
            elif is_speaking:
                # 还在说话后静音期
                speech_buffer = np.concatenate([speech_buffer, chunk])

            # 限制 buffer 大小
            if len(speech_buffer) > self.SAMPLE_RATE * 10:
                self._transcribe(speech_buffer)
                speech_buffer = np.array([], dtype=np.float32)
                is_speaking = False

    def _transcribe(self, audio: np.ndarray):
        if self._whisper is None or len(audio) < self.SAMPLE_RATE * 0.2:
            return
        segments, _ = self._whisper.transcribe(
            audio,
            beam_size=config.whisper_beam_size,
            language=config.whisper_language,
            vad_filter=True,  # faster-whisper 内置 VAD
        )
        text = "".join(seg.text for seg in segments).strip()
        if text:
            self._text_queue.put(text)


# ============================================================
# UDP 发送器
# ============================================================
class UdpSender:
    def __init__(self):
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.setblocking(False)

    def send(self, frame: SceneFrame):
        try:
            data = asdict(frame)
            # timestamp 转 float 兼容
            data["timestamp"] = frame.timestamp
            # sdf_grid 需要特殊处理 numpy
            if isinstance(data.get("sdf_grid", {}).get("data"), np.ndarray):
                data["sdf_grid"]["data"] = data["sdf_grid"]["data"].tolist()
            payload = json.dumps(data, ensure_ascii=False, default=str)
            self.sock.sendto(
                payload.encode("utf-8"),
                (config.udp_host, config.udp_port),
            )
        except (BlockingIOError, OSError):
            pass  # 丢包不阻塞


# ============================================================
# SDF 计算（OpenCV distanceTransform）
# ============================================================
def compute_sdf_grid(obstacles: list[Obstacle],
                     gw: int, gh: int) -> np.ndarray:
    """在网格上计算到最近障碍物的距离场（归一化 0~1）"""
    mask = np.zeros((gh, gw), dtype=np.uint8)
    for obs in obstacles:
        cx = int(obs.cx * gw)
        cy = int(obs.cy * gh)
        rw = max(1, int(obs.w * gw / 2))
        rh = max(1, int(obs.h * gh / 2))
        x1 = max(0, cx - rw)
        y1 = max(0, cy - rh)
        x2 = min(gw, cx + rw)
        y2 = min(gh, cy + rh)
        cv2.ellipse(mask, (cx, cy), (rw, rh), 0, 0, 360, 255, -1)

    dist = cv2.distanceTransform(255 - mask, cv2.DIST_L2, 5)
    max_dist = np.max(dist)
    if max_dist > 0:
        dist = dist / max_dist
    return dist


# ============================================================
# 主管线
# ============================================================
class AIPipeline:
    def __init__(self):
        self.camera = Camera()
        self.face_mesh = FaceMeshDetector()
        self.detector = ObjectDetector()
        self.asr = ASREngine()
        self.udp = UdpSender()

        self._mouth = MouthData(x=0.5, y=0.5)
        self._text_chars: deque[TextChar] = deque(maxlen=200)
        self._running = False
        self._thread: Optional[threading.Thread] = None
        self._frame_count = 0
        self._last_send = 0.0
        self._last_text_time = 0.0

    def start(self):
        self.camera.start()
        self.asr.start()
        self._running = True
        self._thread = threading.Thread(target=self._loop, daemon=True)
        self._thread.start()

    def stop(self):
        self._running = False
        if self._thread:
            self._thread.join(timeout=2)
        self.camera.stop()
        self.asr.stop()

    def _loop(self):
        while self._running:
            frame = self.camera.frame
            if frame is None:
                time.sleep(0.01)
                continue

            now = time.time()
            rgb = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
            h, w = frame.shape[:2]

            # --- 嘴部检测 ---
            mouth_raw = self.face_mesh.detect(rgb)
            if mouth_raw is not None:
                self._mouth = self._mouth.smoothed(mouth_raw, config.mouth_smoothing)

            # --- YOLO 物体检测（每 2 帧一次） ---
            obstacles = []
            if self._frame_count % 2 == 0:
                obstacles = self.detector.detect(frame)

            # --- ASR 文本 ---
            text = self.asr.get_text()
            if text:
                self._last_text_time = now
                for ch in text:
                    self._text_chars.append(TextChar(char=ch, age_s=0.0))

            # --- 更新 text_buffer 中字符的 age ---
            to_remove = []
            for tc in self._text_chars:
                tc.age_s = now - self._last_text_time
                if tc.age_s > 8.0:
                    to_remove.append(tc)
            for tc in to_remove:
                self._text_chars.remove(tc)

            # --- SDF Grid（每 5 帧） ---
            sdf_grid = None
            if self._frame_count % 5 == 0 and obstacles:
                sdf = compute_sdf_grid(
                    obstacles, config.sdf_grid_width, config.sdf_grid_height
                )
                sdf_grid = {
                    "w": config.sdf_grid_width,
                    "h": config.sdf_grid_height,
                    "data": sdf,
                }

            # --- UDP 发送（按间隔） ---
            if now - self._last_send >= config.udp_send_interval:
                scene = SceneFrame(
                    timestamp=now,
                    mouth=self._mouth,
                    text_buffer=list(self._text_chars),
                    obstacles=obstacles,
                    sdf_grid=sdf_grid,
                )
                self.udp.send(scene)
                self._last_send = now

            self._frame_count += 1
            time.sleep(0.005)  # 避免 busy looping


# ============================================================
# 入口
# ============================================================
def main():
    print("🎨 交互艺术装置 — AI 管线启动")
    print(f"  摄像头: {config.camera_index}")
    print(f"  人脸网格: {'ON' if config.use_face_mesh else 'OFF'}")
    print(f"  YOLO: {'ON' if config.use_yolo else 'OFF'}")
    print(f"  ASR: {'ON' if _HAVE_WHISPER else 'OFF'}")
    print(f"  UDP → {config.udp_host}:{config.udp_port}")

    pipeline = AIPipeline()
    pipeline.start()

    try:
        while True:
            time.sleep(1)
    except KeyboardInterrupt:
        print("\n正在关闭...")
    finally:
        pipeline.stop()
        print("已关闭")


if __name__ == "__main__":
    main()
