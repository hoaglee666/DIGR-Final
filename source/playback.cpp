#include "playback.h"

#include <sstream>
#include <string>

namespace {
constexpr Rectangle SPEED_BUTTON = {805.0f, 20.0f, 71.0f, 48.0f};
constexpr Rectangle RUN_BUTTON = {881.0f, 20.0f, 71.0f, 48.0f};
constexpr Rectangle PLAY_BUTTON = {957.0f, 20.0f, 71.0f, 48.0f};
constexpr Rectangle PREVIOUS_BUTTON = {1033.0f, 20.0f, 71.0f, 48.0f};
constexpr Rectangle NEXT_BUTTON = {1109.0f, 20.0f, 71.0f, 48.0f};
constexpr Rectangle RESET_BUTTON = {1185.0f, 20.0f, 71.0f, 48.0f};

std::string makeGraphSignature(const GraphApp& graph) {
    std::ostringstream out;
    out << graph.directedMode << ':' << graph.startNode << ':' << graph.targetNode;
    for (const Node& node : graph.nodes)
        out << "|N" << node.id << ',' << node.pos.x << ',' << node.pos.y;
    for (const Edge& edge : graph.edges)
        out << "|E" << edge.u << ',' << edge.v << ',' << edge.weight << ',' << edge.directed;
    return out.str();
}

void moveStep(PlaybackState& playback, int direction) {
    if (!playback.hasResult || playback.result.steps.empty()) return;
    playback.isPlaying = false;
    playback.elapsed = 0.0f;
    const int last = static_cast<int>(playback.result.steps.size()) - 1;
    playback.stepIndex += direction;
    if (playback.stepIndex < 0) playback.stepIndex = 0;
    if (playback.stepIndex > last) playback.stepIndex = last;
}
}

const AlgorithmStep* currentStep(const PlaybackState& playback) {
    if (!playback.hasResult || playback.stepIndex < 0 ||
        playback.stepIndex >= static_cast<int>(playback.result.steps.size()))
        return nullptr;
    return &playback.result.steps[playback.stepIndex];
}

void updatePlayback(const GraphApp& graph, PlaybackState& playback) {
    const std::string signature = makeGraphSignature(graph);
    if (signature != playback.graphSignature) {
        playback.graphSignature = signature;
        playback.result = {};
        playback.stepIndex = 0;
        playback.hasResult = false;
        playback.isPlaying = false;
        playback.elapsed = 0.0f;
    }

    const Vector2 mouse = GetMousePosition();
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (CheckCollisionPointRec(mouse, RUN_BUTTON)) {
            playback.result = runDijkstra(graph);
            playback.hasResult = playback.result.valid && !playback.result.steps.empty();
            playback.stepIndex = 0;
            playback.elapsed = 0.0f;
            playback.isPlaying = playback.hasResult;
        } else if (CheckCollisionPointRec(mouse, PLAY_BUTTON)) {
            if (playback.hasResult) {
                if (playback.stepIndex >= static_cast<int>(playback.result.steps.size()) - 1)
                    playback.stepIndex = 0;
                playback.isPlaying = !playback.isPlaying;
            }
        } else if (CheckCollisionPointRec(mouse, PREVIOUS_BUTTON)) {
            moveStep(playback, -1);
        } else if (CheckCollisionPointRec(mouse, NEXT_BUTTON)) {
            moveStep(playback, 1);
        } else if (CheckCollisionPointRec(mouse, RESET_BUTTON)) {
            playback.isPlaying = false;
            playback.stepIndex = 0;
            playback.elapsed = 0.0f;
        } else if (CheckCollisionPointRec(mouse, SPEED_BUTTON)) {
            playback.speedLevel = (playback.speedLevel + 1) % 3;
            playback.stepDelay = playback.speedLevel == 0 ? 1.4f :
                                 playback.speedLevel == 1 ? 0.8f : 0.35f;
        }
    }

    if (IsKeyPressed(KEY_SPACE) && playback.hasResult) {
        if (playback.stepIndex >= static_cast<int>(playback.result.steps.size()) - 1)
            playback.stepIndex = 0;
        playback.isPlaying = !playback.isPlaying;
    }
    if (IsKeyPressed(KEY_RIGHT)) moveStep(playback, 1);
    if (IsKeyPressed(KEY_LEFT)) moveStep(playback, -1);

    if (playback.isPlaying) {
        playback.elapsed += GetFrameTime();
        if (playback.elapsed >= playback.stepDelay) {
            playback.elapsed = 0.0f;
            if (playback.stepIndex + 1 < static_cast<int>(playback.result.steps.size()))
                ++playback.stepIndex;
            else
                playback.isPlaying = false;
        }
    }
}
