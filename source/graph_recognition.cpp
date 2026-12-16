#include "graph_recognition.h"

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>

bool preprocessGraphImage(const std::string& imagePath, cv::Mat& grayscale,
                          std::string& error) {
    if (imagePath.empty()) {
        error = "Choose an image file before running recognition.";
        return false;
    }

    const cv::Mat image = cv::imread(imagePath, cv::IMREAD_COLOR);
    if (image.empty()) {
        error = "Could not read the image. Check the file path and image format.";
        return false;
    }

    cv::Mat gray;
    cv::cvtColor(image, gray, cv::COLOR_BGR2GRAY);

    // A small odd kernel removes compression noise while preserving node edges.
    cv::GaussianBlur(gray, gray, cv::Size(5, 5), 1.2);

    // CLAHE improves contrast in both bright and dark parts of a photograph.
    const cv::Ptr<cv::CLAHE> contrast = cv::createCLAHE(2.0, cv::Size(8, 8));
    contrast->apply(gray, grayscale);

    error.clear();
    return true;
}

std::vector<VertexCandidate> detectVertexCandidates(
    const cv::Mat& grayscale, const VertexDetectionSettings& settings) {
    std::vector<VertexCandidate> candidates;
    if (grayscale.empty() || settings.minimumRadius <= 0 ||
        settings.maximumRadius < settings.minimumRadius ||
        settings.minimumCenterDistance <= 0 ||
        settings.houghHighThreshold <= 0.0 ||
        settings.houghAccumulatorThreshold <= 0.0)
        return candidates;

    cv::Mat gray;
    if (grayscale.channels() == 1) {
        gray = grayscale;
    } else if (grayscale.channels() == 3) {
        cv::cvtColor(grayscale, gray, cv::COLOR_BGR2GRAY);
    } else if (grayscale.channels() == 4) {
        cv::cvtColor(grayscale, gray, cv::COLOR_BGRA2GRAY);
    } else {
        return candidates;
    }

    int blurKernel = std::max(1, settings.blurKernel);
    if (blurKernel % 2 == 0) ++blurKernel;
    if (blurKernel > 1)
        cv::GaussianBlur(gray, gray, cv::Size(blurKernel, blurKernel), 1.2);

    std::vector<cv::Vec3f> circles;
    cv::HoughCircles(gray, circles, cv::HOUGH_GRADIENT, 1.2,
                     static_cast<double>(settings.minimumCenterDistance),
                     settings.houghHighThreshold,
                     settings.houghAccumulatorThreshold,
                     settings.minimumRadius, settings.maximumRadius);

    candidates.reserve(circles.size());
    for (const cv::Vec3f& circle : circles) {
        candidates.push_back({
            {circle[0], circle[1]},
            circle[2]
        });
    }
    return candidates;
}

std::vector<EdgeCandidate> detectEdgeCandidates(
    const cv::Mat& grayscale,
    const std::vector<VertexCandidate>& vertices) {
    std::vector<EdgeCandidate> candidates;
    if (grayscale.empty() || vertices.size() < 2)
        return candidates;

    cv::Mat gray;
    if (grayscale.channels() == 1) {
        gray = grayscale;
    } else if (grayscale.channels() == 3) {
        cv::cvtColor(grayscale, gray, cv::COLOR_BGR2GRAY);
    } else if (grayscale.channels() == 4) {
        cv::cvtColor(grayscale, gray, cv::COLOR_BGRA2GRAY);
    } else {
        return candidates;
    }

    // Hough line detection works on edges rather than requiring a perfectly
    // dark line. CLAHE-preprocessed input helps with photographed diagrams.
    cv::Mat edges;
    cv::Canny(gray, edges, 45.0, 135.0);
    std::vector<cv::Vec4i> lines;
    const int minimumLineLength = std::max(12, std::min(gray.cols, gray.rows) / 35);
    cv::HoughLinesP(edges, lines, 1.0, CV_PI / 180.0, 18,
                    minimumLineLength, 12.0);

    // Test every vertex pair against detected segments. A segment must be
    // close to the centre-to-centre axis and cover a useful part of the gap
    // between the two vertex circles.
    for (int u = 0; u < static_cast<int>(vertices.size()); ++u) {
        for (int v = u + 1; v < static_cast<int>(vertices.size()); ++v) {
            const cv::Point2f a(vertices[u].center.x, vertices[u].center.y);
            const cv::Point2f b(vertices[v].center.x, vertices[v].center.y);
            const cv::Point2f delta = b - a;
            const float length = std::sqrt(delta.dot(delta));
            if (length < 1.0f) continue;
            const cv::Point2f axis = delta * (1.0f / length);
            const cv::Point2f normal(-axis.y, axis.x);
            const float start = std::max(5.0f, vertices[u].radius + 3.0f);
            const float end = length - std::max(5.0f, vertices[v].radius + 3.0f);
            if (end <= start + 5.0f) continue;

            float bestCoverage = 0.0f;
            for (const cv::Vec4i& line : lines) {
                const cv::Point2f p(static_cast<float>(line[0]),
                                    static_cast<float>(line[1]));
                const cv::Point2f q(static_cast<float>(line[2]),
                                    static_cast<float>(line[3]));
                const cv::Point2f midpoint = (p + q) * 0.5f;
                const float perpendicular = std::abs((midpoint - a).dot(normal));
                if (perpendicular > 7.0f) continue;

                const cv::Point2f segment = q - p;
                const float segmentLength = std::sqrt(segment.dot(segment));
                if (segmentLength < 1.0f) continue;
                const float alignment = std::abs(segment.dot(axis) / segmentLength);
                if (alignment < 0.94f) continue;

                float t1 = (p - a).dot(axis);
                float t2 = (q - a).dot(axis);
                if (t1 > t2) std::swap(t1, t2);
                const float overlap = std::max(0.0f,
                    std::min(t2, end) - std::max(t1, start));
                const float coverage = overlap / (end - start);
                bestCoverage = std::max(bestCoverage, coverage);
            }

            if (bestCoverage >= 0.35f) {
                candidates.push_back({u, v, std::min(1.0f, bestCoverage)});
            }
        }
    }
    return candidates;
}
