#pragma once

#include "ofMain.h"
#include "ofxUDP.h"
#include "ofxJSON.h"
#include <optional>

// -------- 数据结构（与 Python 侧对齐） --------
struct MouthData {
    float x{ 0.5f }, y{ 0.5f };
};

struct TextChar {
    std::string ch;
    float age_s{ 0 };
};

struct Obstacle {
    int id{ 0 };
    float cx{ 0 }, cy{ 0 }, w{ 0 }, h{ 0 };
    std::string label;
};

struct SceneFrame {
    uint64_t timestamp{ 0 };
    MouthData mouth;
    std::vector<TextChar> text_buffer;
    std::vector<Obstacle> obstacles;
};

// -------- UDP 接收器 --------
class UdpReceiver {
public:
    void setup(int port);
    std::optional<SceneFrame> receive();

private:
    ofxUDP udp;
    char buffer[65536];
};
