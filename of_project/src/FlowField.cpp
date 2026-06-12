#include "FlowField.h"

void FlowField::setup(int width, int height) {
    w = width;
    h = height;
    dist.assign(w * h, 1.0f);
    gradX.assign(w * h, 0.0f);
    gradY.assign(w * h, 0.0f);
}

void FlowField::update(const std::vector<Obstacle>& obstacles) {
    // 1. 画 mask 到 offscreen FBO
    ofFbo maskFbo;
    maskFbo.allocate(w, h, GL_RED);
    maskFbo.begin();
    ofClear(0);
    ofSetColor(255);
    for (auto& obs : obstacles) {
        float cx = obs.cx * w;
        float cy = obs.cy * h;
        float rx = obs.w * w / 2;
        float ry = obs.h * h / 2;
        ofDrawEllipse(cx, cy, rx * 2, ry * 2);
    }
    maskFbo.end();

    // 读取像素到 CPU
    ofPixels pixels;
    maskFbo.readToPixels(pixels);
    const float* maskData = pixels.getData();

    // 2. 2-pass EDT
    const float inf = 1e10f;
    for (int i = 0; i < w * h; i++) {
        dist[i] = maskData[i] > 127 ? 0.0f : inf;
    }

    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            int idx = j * w + i;
            if (j > 0) dist[idx] = std::min(dist[idx], dist[(j-1)*w + i] + 1.0f);
            if (i > 0) dist[idx] = std::min(dist[idx], dist[j*w + (i-1)] + 1.0f);
        }
    }
    for (int j = h-1; j >= 0; j--) {
        for (int i = w-1; i >= 0; i--) {
            int idx = j * w + i;
            if (j < h-1) dist[idx] = std::min(dist[idx], dist[(j+1)*w + i] + 1.0f);
            if (i < w-1) dist[idx] = std::min(dist[idx], dist[j*w + (i+1)] + 1.0f);
        }
    }

    // 归一化
    float maxDist = 0;
    for (auto d : dist) if (d > maxDist) maxDist = d;
    if (maxDist > 0) {
        float invMax = 1.0f / maxDist;
        for (auto& d : dist) d *= invMax;
    }

    computeGradients();
}

void FlowField::computeGradients() {
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            int idx = j * w + i;
            float left  = i > 0 ? dist[j * w + (i-1)] : dist[idx];
            float right = i < w-1 ? dist[j * w + (i+1)] : dist[idx];
            float up    = j > 0 ? dist[(j-1) * w + i] : dist[idx];
            float down  = j < h-1 ? dist[(j+1) * w + i] : dist[idx];

            float gx = right - left;
            float gy = down - up;
            float len = sqrt(gx*gx + gy*gy);
            if (len > 0.001f) {
                gradX[idx] = gx / len;
                gradY[idx] = gy / len;
            } else {
                gradX[idx] = 0;
                gradY[idx] = 0;
            }
        }
    }
}

float FlowField::bilinearSample(const std::vector<float>& data,
                                 float x, float y) const {
    x = ofClamp(x, 0.0f, 1.0f);
    y = ofClamp(y, 0.0f, 1.0f);
    float fx = x * (w - 1);
    float fy = y * (h - 1);
    int i = (int)floor(fx);
    int j = (int)floor(fy);
    float dx = fx - i;
    float dy = fy - j;
    i = ofClamp(i, 0, w-1);
    j = ofClamp(j, 0, h-1);
    int i2 = ofClamp(i+1, 0, w-1);
    int j2 = ofClamp(j+1, 0, h-1);

    float a = data[j * w + i];
    float b = data[j * w + i2];
    float c = data[j2 * w + i];
    float d2 = data[j2 * w + i2];
    return a + (b-a)*dx + (c-a)*dy + (a-b-c+d2)*dx*dy;
}

float FlowField::sampleDist(float x, float y) const {
    return bilinearSample(dist, x, y);
}

glm::vec2 FlowField::sampleGrad(float x, float y) const {
    float gx = bilinearSample(gradX, x, y);
    float gy = bilinearSample(gradY, x, y);
    return {gx, gy};
}

glm::vec2 FlowField::sampleFlow(float x, float y) const {
    // 基础梯度方向（指向物体外部）
    auto grad = sampleGrad(x, y);
    // curl noise
    float t = ofGetElapsedTimef() * 0.1f;
    float curl = ofNoise(x * 8, y * 6, t) * 2 - 1;
    return grad + glm::vec2(-curl * 0.2f, curl * 0.2f);
}
