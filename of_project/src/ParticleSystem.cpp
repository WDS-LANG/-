#include "ParticleSystem.h"

// ============================================================
// ParticleSystem
// ============================================================
void ParticleSystem::setup() {
    particles.reserve(10000);
}

void ParticleSystem::add(const CharParticle& p) {
    particles.push_back(p);
}

void ParticleSystem::update(FlowField& field, float lifeTime, float damping) {
    const float dt = ofGetLastFrameTime();

    for (int i = 0; i < (int)particles.size(); i++) {
        auto& p = particles[i];

        // 1. Flow convection
        glm::vec2 flow = field.sampleFlow(p.pos.x, p.pos.y);
        p.vel += flow * 0.3f * dt * 60;

        // 2. SDF repulsion
        float dist = field.sampleDist(p.pos.x, p.pos.y);
        if (dist < 0.08f) {
            glm::vec2 grad = field.sampleGrad(p.pos.x, p.pos.y);
            float pushStr = (0.08f - dist) / 0.08f * 0.5f;
            p.vel += grad * pushStr * dt * 60;
        }

        // 3. Inter-particle repulsion (simple: check next few)
        int maxCheck = std::min(5, (int)particles.size() - i - 1);
        for (int j = i + 1; j <= i + maxCheck; j++) {
            glm::vec2 diff = p.pos - particles[j].pos;
            float d = glm::length(diff);
            if (d < 0.02f && d > 0.001f) {
                p.vel += glm::normalize(diff) * 0.04f / (d + 0.01f) * dt * 60;
            }
        }

        // 4. Damping
        p.vel *= damping;

        // 5. Boundary
        if (p.pos.x < -0.01f) { p.pos.x = -0.01f; p.vel.x *= -0.3f; }
        if (p.pos.x > 1.01f) { p.pos.x = 1.01f; p.vel.x *= -0.3f; }
        if (p.pos.y < -0.01f) { p.pos.y = -0.01f; p.vel.y *= -0.3f; }
        if (p.pos.y > 1.01f) { p.pos.y = 1.01f; p.vel.y *= -0.3f; }

        // 6. Position
        p.pos += p.vel * dt;

        // 7. Life
        p.life -= dt / lifeTime;

        // 8. Dynamic size
        float speed = glm::length(p.vel);
        p.targetSize = 22 + speed * 30;
        p.size += (p.targetSize - p.size) * 0.08f;
    }

    // Remove dead particles
    particles.erase(
        std::remove_if(particles.begin(), particles.end(),
            [](const CharParticle& p) { return p.life <= 0; }),
        particles.end()
    );
}

void ParticleSystem::cull(int maxCount) {
    if ((int)particles.size() > maxCount) {
        particles.erase(particles.begin(), particles.begin() + (particles.size() - maxCount));
    }
}

void ParticleSystem::render(const ofTrueTypeFont& font, FlowField& field,
                            const ofColor& colorNear, const ofColor& colorFar) {
    if (particles.empty()) return;

    ofEnableBlendMode(OF_BLENDMODE_ALPHA);
    ofSetColor(255);

    // 按 Y 排序（远小近大）
    std::sort(particles.begin(), particles.end(),
        [](const CharParticle& a, const CharParticle& b) { return a.pos.y < b.pos.y; });

    for (auto& p : particles) {
        float px = p.pos.x * ofGetWidth();
        float py = p.pos.y * ofGetHeight();

        // Color from SDF
        float sdfVal = field.sampleDist(p.pos.x, p.pos.y);
        ofColor col = colorNear.lerp(colorFar, ofClamp(sdfVal * 2, 0, 1));
        col.a = (int)(p.life * 255);
        ofSetColor(col);

        // Shadow/glow
        ofSetColor(col.r, col.g, col.b, (int)(p.life * 100));
        ofDrawCircle(px, py, p.size * 0.5f);

        // Character
        ofSetColor(col);
        float angle = atan2(p.vel.y, p.vel.x);
        ofPushMatrix();
        ofTranslate(px, py);
        ofRotateDeg(angle * RAD_TO_DEG + 90);
        std::string ch(1, p.letter);
        font.drawString(ch, -p.size * 0.3f, p.size * 0.35f);
        ofPopMatrix();
    }
}

// ============================================================
// MouthEmitter
// ============================================================
void MouthEmitter::update(const MouthData& mouth, float smoothFactor) {
    glm::vec2 target(mouth.x, mouth.y);
    float f = ofClamp(smoothFactor, 0.01f, 1.0f);
    mouthPos += (target - mouthPos) * f;
}

void MouthEmitter::pushChar(char c) {
    if (c != ' ') charQueue.push(c);
}

void MouthEmitter::pushText(const std::string& text) {
    for (char c : text) pushChar(c);
}

std::vector<CharParticle> MouthEmitter::emit(int count) {
    std::vector<CharParticle> result;
    for (int i = 0; i < count && !charQueue.empty(); i++) {
        char c = charQueue.front();
        charQueue.pop();
        CharParticle p;
        p.letter = c;
        p.pos = mouthPos + glm::vec2(ofRandom(-0.01f, 0.01f), ofRandom(-0.01f, 0.01f));
        p.vel = glm::vec2(ofRandom(-0.3f, 0.3f), -ofRandom(0.3f, 0.8f));
        p.life = 1.0f;
        result.push_back(p);
    }
    return result;
}
