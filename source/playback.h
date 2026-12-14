#ifndef PLAYBACK_H
#define PLAYBACK_H

#include "dijkstra.h"

struct PlaybackState {
    DijkstraResult result;
    int stepIndex = 0;
    bool hasResult = false;
    bool isPlaying = false;
    float stepDelay = 0.8f;
    float elapsed = 0.0f;
    int speedLevel = 1;
    std::string graphSignature;
};

void updatePlayback(const GraphApp& graph, PlaybackState& playback);
const AlgorithmStep* currentStep(const PlaybackState& playback);

#endif
