#include "ofApp.h"

// ============================================================
void ofApp::setup() {
    ofSetFrameRate(60);
    ofSetVerticalSync(true);
    ofBackground(5, 5, 10);

    // --- UDP ---
    udpReceiver.setup(12345);

    // --- SDF ---
    flowField.setup(256, 256);

    // --- 粒子 ---
    particleSystem.setup();

    // --- 字体 ---
    font.load("fonts/ComicSansMS.ttf", fontSize);

    // --- Trail FBO ---
    trailFbo.allocate(ofGetWidth(), ofGetHeight(), GL_RGBA);

    // --- 摄像头 ---
    camera.setup(640, 480);

    // --- GUI ---
    gui.setup("Particle Control");
    gui.add(maxParticles);
    gui.add(emitRate);
    gui.add(flowStrength);
    gui.add(repelStrength);
    gui.add(damping);
    gui.add(lifeTime);
    gui.add(fontSize);
    gui.add(trailFade);
    gui.add(colorNear);
    gui.add(colorFar);

    lastFrameTime = ofGetElapsedTimeMillis();
}

// ============================================================
void ofApp::update() {
    // 1. 接收 UDP
    auto frameOpt = udpReceiver.receive();
    if (frameOpt) {
        currentFrame = std::move(*frameOpt);
    }

    // 2. 更新 SDF / FlowField
    if (!currentFrame.obstacles.empty()) {
        flowField.update(currentFrame.obstacles);
    }

    // 3. 更新嘴部位置
    mouthEmitter.update(currentFrame.mouth, 0.3f);  // smoothing

    // 4. 处理 ASR 文本
    for (auto& tc : currentFrame.text_buffer) {
        mouthEmitter.pushChar(tc.char);
    }

    // 5. 发射粒子
    int count = ofClamp((int)emitRate, 1, 10);
    auto newParticles = mouthEmitter.emit(count);
    for (auto& p : newParticles) {
        particleSystem.add(p);
    }

    // 6. 物理更新
    particleSystem.update(flowField, (float)lifeTime, damping);

    // 7. 上限裁剪
    particleSystem.cull((int)maxParticles);

    // 8. 更新摄像头
    camera.update();

    // 9. FPS
    fps = ofGetFrameRate();
    particleCount = particleSystem.size();
}

// ============================================================
void ofApp::draw() {
    ofPushStyle();

    // --- 背景渐变 ---
    ofColor bg1(5, 5, 10);
    ofColor bg2(10, 10, 26);
    ofMesh bgMesh;
    bgMesh.setMode(OF_PRIMITIVE_TRIANGLE_FAN);
    bgMesh.addVertex(glm::vec3(ofGetWidth() / 2, ofGetHeight() / 2, 0));
    bgMesh.addColor(ofColor(bg1, 255));
    int segments = 40;
    for (int i = 0; i <= segments; i++) {
        float angle = TWO_PI * i / segments;
        float radius = ofGetWidth() * 0.8;
        bgMesh.addVertex(glm::vec3(ofGetWidth() / 2 + cos(angle) * radius,
                                   ofGetHeight() / 2 + sin(angle) * radius, 0));
        bgMesh.addColor(ofColor(bg2, 255));
    }
    bgMesh.draw();

    // --- 摄像头背景 ---
    if (showCamera && camera.isInitialized()) {
        ofSetColor(255, 60);
        camera.draw(0, 0, ofGetWidth(), ofGetHeight());
    }

    // --- 障碍物轮廓 ---
    ofSetColor(99, 102, 241, 30);
    ofNoFill();
    ofSetLineWidth(1);
    for (auto& obs : currentFrame.obstacles) {
        ofDrawEllipse(obs.cx * ofGetWidth(), obs.cy * ofGetHeight(),
                      obs.w * ofGetWidth(), obs.h * ofGetHeight());
    }

    // --- 嘴部光晕 ---
    float mx = currentFrame.mouth.x * ofGetWidth();
    float my = currentFrame.mouth.y * ofGetHeight();
    ofColor glowColor(99, 102, 241, 20);
    ofSetColor(glowColor);
    ofDrawCircle(mx, my, 40);

    // --- 渲染粒子 ---
    particleSystem.render(font, flowField, colorNear, colorFar);

    // --- Trail (ping-pong FBO) ---
    trailFbo.begin();
    ofSetColor(5, 5, 10, (int)trailFade);
    ofDrawRectangle(0, 0, ofGetWidth(), ofGetHeight());
    ofSetColor(255, 40);
    ofEnableBlendMode(OF_BLENDMODE_ADD);
    particleSystem.render(font, flowField, colorNear, colorFar);
    ofDisableBlendMode(OF_BLENDMODE_ADD);
    trailFbo.end();

    ofSetColor(255, 255);
    trailFbo.draw(0, 0);

    ofPopStyle();

    // --- GUI ---
    gui.draw();

    // --- 调试信息 ---
    ofSetColor(148, 163, 184);
    font.drawString("FPS: " + ofToString(fps) + "  Particles: " + ofToString(particleCount), 20, 40);
}

// ============================================================
void ofApp::keyPressed(int key) {
    if (key == 'c') showCamera = !showCamera;
    if (key == 'g') gui.toggleDraw();
}
