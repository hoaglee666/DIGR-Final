#include "graph_recognition.h"

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>

namespace {
bool toGrayscale(const cv::Mat& input, cv::Mat& gray) {
    if (input.empty()) return false;
    if (input.channels() == 1) gray = input;
    else if (input.channels() == 3)
        cv::cvtColor(input, gray, cv::COLOR_BGR2GRAY);
    else if (input.channels() == 4)
        cv::cvtColor(input, gray, cv::COLOR_BGRA2GRAY);
    else return false;
    return true;
}

bool hasEdge(const std::vector<EdgeCandidate>& edges, int u, int v) {
    return std::any_of(edges.begin(), edges.end(), [u, v](const EdgeCandidate& edge) {
        return (edge.u == u && edge.v == v) || (edge.u == v && edge.v == u);
    });
}

// Scores a quadratic Bezier path against the distance-to-edge image.
// The endpoints are trimmed to avoid mistaking the vertex outlines for edges.
bool hasArrowheadAtVertex(const std::vector<cv::Vec4i>& lines,
                         const cv::Point2f& center,
                         const cv::Point2f& towardOther,
                         float radius) {
    struct Arm {
        cv::Point2f tip;
        cv::Point2f base;
        float along = 0.0f;
        float side = 0.0f;
        float length = 0.0f;
    };
    std::vector<Arm> arms;
    const cv::Point2f normal(-towardOther.y, towardOther.x);

    for (const cv::Vec4i& line : lines) {
        const cv::Point2f p(static_cast<float>(line[0]), static_cast<float>(line[1]));
        const cv::Point2f q(static_cast<float>(line[2]), static_cast<float>(line[3]));
        const float segmentLength = cv::norm(q - p);
        if (segmentLength < 6.0f || segmentLength > 38.0f) continue;

        for (int endpoint = 0; endpoint < 2; ++endpoint) {
            const cv::Point2f tip = endpoint == 0 ? p : q;
            const cv::Point2f base = endpoint == 0 ? q : p;
            const cv::Point2f fromCenter = tip - center;
            const float tipAlong = fromCenter.dot(towardOther);
            const float tipSide = std::abs(fromCenter.dot(normal));
            const float baseAlong = (base - tip).dot(towardOther);
            const float baseSide = (base - tip).dot(normal);

            // The V's point must sit close to the node boundary; both arms
            // should extend away from the node and to opposite sides.
            if (tipAlong < radius - 5.0f || tipAlong > radius + 15.0f ||
                tipSide > 11.0f || baseAlong < 5.0f || baseAlong > 34.0f ||
                std::abs(baseSide) < 3.0f || std::abs(baseSide) > 25.0f)
                continue;
            arms.push_back({tip, base, baseAlong, baseSide, segmentLength});
        }
    }

    for (std::size_t i = 0; i < arms.size(); ++i) {
        for (std::size_t j = i + 1; j < arms.size(); ++j) {
            const Arm& a = arms[i];
            const Arm& b = arms[j];
            if (cv::norm(a.tip - b.tip) > 9.0f) continue;
            if (a.side * b.side >= 0.0f) continue;
            if (std::abs(a.along - b.along) > 17.0f) continue;
            return true;
        }
    }
    return false;
}

float scoreCurve(const cv::Mat& distanceToEdge, const cv::Point2f& start,
                 const cv::Point2f& control, const cv::Point2f& end,
                 float firstT, float lastT, int sampleCount) {
    int supported = 0;
    int currentRun = 0;
    int longestRun = 0;
    for (int i = 0; i <= sampleCount; ++i) {
        const float fraction = static_cast<float>(i) / sampleCount;
        const float t = firstT + (lastT - firstT) * fraction;
        const float oneMinusT = 1.0f - t;
        const cv::Point2f point =
            start * (oneMinusT * oneMinusT) +
            control * (2.0f * oneMinusT * t) +
            end * (t * t);

        const int x = cvRound(point.x);
        const int y = cvRound(point.y);
        if (x >= 0 && x < distanceToEdge.cols &&
            y >= 0 && y < distanceToEdge.rows &&
            distanceToEdge.at<float>(y, x) <= 5.0f) {
            ++supported;
            ++currentRun;
            longestRun = std::max(longestRun, currentRun);
        } else {
            currentRun = 0;
        }
    }

    const float coverage = static_cast<float>(supported) / (sampleCount + 1);
    const float continuity = static_cast<float>(longestRun) / (sampleCount + 1);
    // Coverage alone can be fooled by unrelated marks. Requiring one
    // reasonably long uninterrupted run rejects scattered edge fragments.
    if (coverage < 0.58f || continuity < 0.30f) return 0.0f;
    return std::min(1.0f, 0.7f * coverage + 0.3f * continuity);
}
}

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
    cv::GaussianBlur(gray, gray, cv::Size(5, 5), 1.2);

    const cv::Ptr<cv::CLAHE> contrast = cv::createCLAHE(2.0, cv::Size(8, 8));
    contrast->apply(gray, grayscale);

    error.clear();
    return true;
}

std::vector<VertexCandidate> detectVertexCandidates(
    const cv::Mat& grayscale, const VertexDetectionSettings& settings) {
    std::vector<VertexCandidate> candidates;
    if (settings.minimumRadius <= 0 ||
        settings.maximumRadius < settings.minimumRadius ||
        settings.minimumCenterDistance <= 0 ||
        settings.houghHighThreshold <= 0.0 ||
        settings.houghAccumulatorThreshold <= 0.0)
        return candidates;

    cv::Mat gray;
    if (!toGrayscale(grayscale, gray)) return candidates;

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
    for (const cv::Vec3f& circle : circles)
        candidates.push_back({{circle[0], circle[1]}, circle[2]});
    return candidates;
}

std::vector<EdgeCandidate> detectEdgeCandidates(
    const cv::Mat& grayscale,
    const std::vector<VertexCandidate>& vertices) {
    std::vector<EdgeCandidate> candidates;
    if (grayscale.empty() || vertices.size() < 2) return candidates;

    cv::Mat gray;
    if (!toGrayscale(grayscale, gray)) return candidates;

    cv::Mat edges;
    cv::Canny(gray, edges, 45.0, 135.0);

    // Arrowhead detection uses short line segments near each endpoint.
    std::vector<cv::Vec4i> arrowLines;
    cv::HoughLinesP(edges, arrowLines, 1.0, CV_PI / 180.0, 7, 6.0, 5.0);

    // First pass: preserve the existing probabilistic-Hough straight detector.
    std::vector<cv::Vec4i> lines;
    const int minimumLineLength = std::max(12, std::min(gray.cols, gray.rows) / 35);
    cv::HoughLinesP(edges, lines, 1.0, CV_PI / 180.0, 18,
                    minimumLineLength, 12.0);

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
                if (std::abs((midpoint - a).dot(normal)) > 7.0f) continue;

                const cv::Point2f segment = q - p;
                const float segmentLength = std::sqrt(segment.dot(segment));
                if (segmentLength < 1.0f) continue;
                if (std::abs(segment.dot(axis) / segmentLength) < 0.94f) continue;

                float t1 = (p - a).dot(axis);
                float t2 = (q - a).dot(axis);
                if (t1 > t2) std::swap(t1, t2);
                const float overlap = std::max(0.0f,
                    std::min(t2, end) - std::max(t1, start));
                bestCoverage = std::max(bestCoverage, overlap / (end - start));
            }

            if (bestCoverage >= 0.35f)
                candidates.push_back({u, v, std::min(1.0f, bestCoverage)});
        }
    }

    // Second pass: fit quadratic Bezier paths to the edge map. A distance
    // transform makes the score tolerant of anti-aliasing and small gaps.
    // Straight connections found above are kept as-is and are not duplicated.
    cv::Mat inverseEdges;
    cv::bitwise_not(edges, inverseEdges);
    cv::Mat distanceToEdge;
    cv::distanceTransform(inverseEdges, distanceToEdge, cv::DIST_L2, 3);

    for (int u = 0; u < static_cast<int>(vertices.size()); ++u) {
        for (int v = u + 1; v < static_cast<int>(vertices.size()); ++v) {
            if (hasEdge(candidates, u, v)) continue;

            const cv::Point2f a(vertices[u].center.x, vertices[u].center.y);
            const cv::Point2f b(vertices[v].center.x, vertices[v].center.y);
            const cv::Point2f delta = b - a;
            const float length = std::sqrt(delta.dot(delta));
            if (length < 1.0f) continue;

            const cv::Point2f axis = delta * (1.0f / length);
            const cv::Point2f normal(-axis.y, axis.x);
            const float startDistance = std::max(5.0f, vertices[u].radius + 3.0f);
            const float endDistance = length - std::max(5.0f, vertices[v].radius + 3.0f);
            const float gap = endDistance - startDistance;
            if (gap < 30.0f) continue;

            // Fit from the vertex centers. For broad arcs the tangent at a
            // vertex can be far from the straight chord, so trim by the
            // Bezier tangent length rather than by chord distance.
            const cv::Point2f midpoint = (a + b) * 0.5f;
            const int sampleCount = std::max(60, static_cast<int>(length / 2.5f));
            // A quadratic Bezier reaches half its control-point offset at
            // the midpoint. This wider range supports broad, near-semicircular
            // connections while remaining bounded by the image size.
            const float maximumBend = std::min(
                length * 0.90f,
                static_cast<float>(std::max(gray.cols, gray.rows)) * 0.90f);
            const float bendStep = std::max(5.0f, maximumBend / 36.0f);
            float bestScore = 0.0f;

            // Search both sides of the chord, from subtle bows to broad arcs.
            for (float bend = 8.0f; bend <= maximumBend; bend += bendStep) {
                for (float sign : {-1.0f, 1.0f}) {
                    const cv::Point2f control = midpoint + normal * (bend * sign);
                    const float startT = std::clamp(
                        (vertices[u].radius + 3.0f) /
                            (2.0f * std::sqrt((control - a).dot(control - a))),
                        0.015f, 0.35f);
                    const float endT = 1.0f - std::clamp(
                        (vertices[v].radius + 3.0f) /
                            (2.0f * std::sqrt((control - b).dot(control - b))),
                        0.015f, 0.35f);
                    if (endT <= startT + 0.1f) continue;
                    bestScore = std::max(bestScore,
                        scoreCurve(distanceToEdge, a, control, b,
                                   startT, endT, sampleCount));
                }
            }

            if (bestScore > 0.0f)
                candidates.push_back({u, v, bestScore});
        }
    }

    // Enrich each topological connection with arrowhead direction.
    // An open V is accepted: its two arms converge near a vertex and extend
    // backwards on opposite sides of the edge axis.
    for (EdgeCandidate& candidate : candidates) {
        const cv::Point2f a(vertices[candidate.u].center.x,
                            vertices[candidate.u].center.y);
        const cv::Point2f b(vertices[candidate.v].center.x,
                            vertices[candidate.v].center.y);
        const cv::Point2f delta = b - a;
        const float length = cv::norm(delta);
        if (length < 1.0f) continue;
        const cv::Point2f axis = delta * (1.0f / length);
        const bool arrowAtU = hasArrowheadAtVertex(
            arrowLines, a, axis, vertices[candidate.u].radius);
        const bool arrowAtV = hasArrowheadAtVertex(
            arrowLines, b, axis * -1.0f, vertices[candidate.v].radius);
        candidate.directed = arrowAtU || arrowAtV;
        candidate.reversed = arrowAtU && !arrowAtV;
        candidate.bidirectional = arrowAtU && arrowAtV;
        candidate.directionConfidence = candidate.directed ? 0.72f : 0.0f;
    }

    return candidates;
}
