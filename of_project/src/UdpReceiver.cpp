#include "UdpReceiver.h"

void UdpReceiver::setup(int port) {
    udp.Create();
    udp.Bind(port);
    udp.SetNonBlocking(true);
    ofLogNotice("UdpReceiver") << "Listening on port " << port;
}

std::optional<SceneFrame> UdpReceiver::receive() {
    int received = udp.Receive(buffer, sizeof(buffer));
    if (received <= 0) return std::nullopt;

    buffer[received] = '\0';

    ofxJson json;
    if (!ofxJson::parse(buffer, json)) return std::nullopt;

    SceneFrame frame;
    frame.timestamp = json["timestamp"].isNumber() ? (uint64_t)(json["timestamp"].get<double>() * 1000) : 0;

    // mouth
    if (json.contains("mouth")) {
        frame.mouth.x = json["mouth"]["x"].get<float>();
        frame.mouth.y = json["mouth"]["y"].get<float>();
    }

    // text_buffer
    if (json.contains("text_buffer") && json["text_buffer"].is_array()) {
        for (auto& tc : json["text_buffer"]) {
            frame.text_buffer.push_back({
                tc["char"].get<std::string>(),
                tc["age_s"].get<float>()
            });
        }
    }

    // obstacles
    if (json.contains("obstacles") && json["obstacles"].is_array()) {
        for (auto& obs : json["obstacles"]) {
            frame.obstacles.push_back({
                obs["id"].get<int>(),
                obs["cx"].get<float>(),
                obs["cy"].get<float>(),
                obs["w"].get<float>(),
                obs["h"].get<float>(),
                obs.value("label", ""),
            });
        }
    }

    return frame;
}
