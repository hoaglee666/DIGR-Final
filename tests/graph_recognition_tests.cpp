#include "graph_recognition.h"

#include <opencv2/imgproc.hpp>

#include <cmath>
#include <iostream>
#include <string>

namespace {
int failures = 0;

void expect(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        ++failures;
    }
}

void testDetectsCircularVertices() {
    cv::Mat image(320, 420, CV_8UC1, cv::Scalar(255));
    cv::circle(image, {100, 110}, 22, cv::Scalar(0), 3, cv::LINE_AA);
    cv::circle(image, {300, 220}, 22, cv::Scalar(0), 3, cv::LINE_AA);

    VertexDetectionSettings settings;
    settings.minimumCenterDistance = 50;
    settings.minimumRadius = 15;
    settings.maximumRadius = 30;
    settings.houghAccumulatorThreshold = 24.0;

    const auto candidates = detectVertexCandidates(image, settings);
    expect(!candidates.empty(), "at least one drawn circle should be detected");

    bool foundFirst = false;
    bool foundSecond = false;
    for (const auto& candidate : candidates) {
        foundFirst = foundFirst ||
            (std::hypot(candidate.center.x - 100.0f,
                        candidate.center.y - 110.0f) < 8.0f);
        foundSecond = foundSecond ||
            (std::hypot(candidate.center.x - 300.0f,
                        candidate.center.y - 220.0f) < 8.0f);
    }
    expect(foundFirst, "the first circle center should be close to its source");
    expect(foundSecond, "the second circle center should be close to its source");
}

void testRejectsInvalidInput() {
    expect(detectVertexCandidates(cv::Mat{}).empty(),
           "an empty image should produce no candidates");

    cv::Mat image(80, 80, CV_8UC1, cv::Scalar(255));
    VertexDetectionSettings invalid;
    invalid.minimumRadius = 40;
    invalid.maximumRadius = 10;
    expect(detectVertexCandidates(image, invalid).empty(),
           "invalid radius settings should produce no candidates");
}
}

int main() {
    testDetectsCircularVertices();
    testRejectsInvalidInput();

    if (failures != 0) {
        std::cerr << failures << " graph-recognition test(s) failed.\n";
        return 1;
    }
    std::cout << "All graph-recognition tests passed.\n";
    return 0;
}
