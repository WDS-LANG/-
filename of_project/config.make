# openFrameworks project config
# 使用 OF Project Generator 生成 VS 解决方案文件
# 或直接在 OF 目录下运行: make Release
OF_ROOT = ../../of_v0.12.1_vs_64_release
PROJECT_NAME = interactive_art

# 源文件
SOURCES = src/ofApp.cpp src/UdpReceiver.cpp src/FlowField.cpp src/ParticleSystem.cpp

HEADERS = src/ofApp.h src/UdpReceiver.h src/FlowField.h src/ParticleSystem.h

# 附加库
ADDON_LIBS = ofxUDP ofxJSON ofxGui ofxPostProcessing

# 编译器标志
CXXFLAGS += -std=c++17 -O3

# Windows 特定
ifeq ($(OS),Windows_NT)
    PLATFORM_LIBS += -lws2_32
endif
