"""AI 管线配置文件"""
from dataclasses import dataclass, field
from typing import Optional


@dataclass
class Config:
    # ----- 摄像头 -----
    camera_index: int = 0
    camera_width: int = 640
    camera_height: int = 480
    camera_fps: int = 30

    # ----- MediaPipe Face Mesh -----
    use_face_mesh: bool = True
    max_num_faces: int = 1
    refine_landmarks: bool = True  # 获取更精确的嘴部关键点

    # ----- Whisper ASR -----
    whisper_model_size: str = "tiny"       # tiny/base/small
    whisper_device: str = "auto"           # auto/cuda/cpu
    whisper_compute_type: str = "auto"     # auto/float16/int8
    whisper_beam_size: int = 1
    whisper_language: str = "zh"

    # ----- Silero VAD -----
    use_vad: bool = True
    vad_threshold: float = 0.5
    vad_min_speech_duration_ms: int = 100
    vad_min_silence_duration_ms: int = 500

    # ----- YOLO -----
    use_yolo: bool = True
    yolo_model: str = "yolov8n.pt"        # nano 最快
    yolo_confidence: float = 0.35
    yolo_iou: float = 0.45
    yolo_classes: Optional[list[int]] = None  # None = 所有类别

    # ----- UDP -----
    udp_host: str = "127.0.0.1"
    udp_port: int = 12345
    udp_send_interval: float = 0.033  # ~30fps

    # ----- 嘴部平滑 -----
    mouth_smoothing: float = 0.3  # lerp factor, 越小越平滑

    # ----- SDF 网格参数 -----
    sdf_grid_width: int = 64
    sdf_grid_height: int = 64


config = Config()
