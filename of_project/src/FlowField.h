#pragma once

#include "ofMain.h"
#include "UdpReceiver.h"
#include <vector>

class FlowField {
public:
    void setup(int width, int height);
    void update(const std::vector<Obstacle>& obstacles);

    /// 采样距离值 (归一化 0~1)
    float sampleDist(float x, float y) const;
    /// 采样梯度方向
    glm::vec2 sampleGrad(float x, float y) const;
    /// 采样包含 curl noise 的流场向量
    glm::vec2 sampleFlow(float x, float y) const;

    int getWidth() const { return w; }
    int getHeight() const { return h; }

private:
    int w{ 64 }, h{ 64 };
    std::vector<float> dist;   // 距离场
    std::vector<float> gradX;  // 梯度 X
    std::vector<float> gradY;  // 梯度 Y

    void computeGradients();
    float bilinearSample(const std::vector<float>& data, float x, float y) const;
};
