#pragma once

#include "ofMain.h"
#include "ofxUDP.h"
#include "ofxJSON.h"
#include "UdpReceiver.h"
#include "ParticleSystem.h"
#include "FlowField.h"
#include "MouthEmitter.h"

class ofApp : public ofBaseApp {
public:
    void setup() override;
    void update() override;
    void draw() override;
    void keyPressed(int key) override;

private:
    // --- 数据 ---
    UdpReceiver udpReceiver;
    SceneFrame currentFrame;

    // --- 视觉 ---
    FlowField flowField;
    ParticleSystem particleSystem;
    MouthEmitter mouthEmitter;

    // --- 渲染 ---
    ofTrueTypeFont font;
    ofFbo trailFbo;
    ofFbo sdfFbo;

    // --- GUI ---
    ofxPanel gui;
    ofParameter<int> maxParticles{ "maxParticles", 3000, 500, 10000 };
    ofParameter<float> emitRate{ "emitRate", 2, 1, 10 };
    ofParameter<float> flowStrength{ "flowStrength", 0.3, 0, 1 };
    ofParameter<float> repelStrength{ "repelStrength", 0.5, 0, 1.5 };
    ofParameter<float> damping{ "damping", 0.94, 0.8, 0.99 };
    ofParameter<float> lifeTime{ "lifeTime", 5, 2, 15 };
    ofParameter<float> fontSize{ "fontSize", 22, 10, 48 };
    ofParameter<float> trailFade{ "trailFade", 25, 5, 60 };
    ofParameter<ofColor> colorNear{ "colorNear", ofColor(255, 120, 50) };
    ofParameter<ofColor> colorFar{ "colorFar", ofColor(100, 200, 255) };

    // --- 摄像头背景 ---
    ofVideoGrabber camera;
    bool showCamera{ false };

    // --- 调试 ---
    float fps{ 0 };
    int particleCount{ 0 };
    uint64_t lastFrameTime{ 0 };
};
