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
