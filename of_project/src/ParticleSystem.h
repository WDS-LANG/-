#pragma once

#include "ofMain.h"
#include "FlowField.h"
#include <vector>
#include <queue>

struct CharParticle {
    char letter;
    glm::vec2 pos;
    glm::vec2 vel;
    float life{ 1.0f };
    float size{ 22 };
    float targetSize{ 22 };
};

class ParticleSystem {
public:
    void setup();
    void add(const CharParticle& p);
    void update(FlowField& field, float lifeTime, float damping);
    void cull(int maxCount);

    void render(const ofTrueTypeFont& font, FlowField& field,
                const ofColor& colorNear, const ofColor& colorFar);

    size_t size() const { return particles.size(); }

private:
    std::vector<CharParticle> particles;
};

class MouthEmitter {
public:
    void update(const MouthData& mouth, float smoothFactor);
    void pushChar(char c);
    void pushText(const std::string& text);
    std::vector<CharParticle> emit(int count);

private:
    glm::vec2 mouthPos{ 0.5, 0.5 };
    std::queue<char> charQueue;
};
