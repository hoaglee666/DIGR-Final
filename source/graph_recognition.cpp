#include "graph_recognition.h"

#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>

#ifdef DIGR_HAS_TESSERACT
#include <tesseract/baseapi.h>
#endif

namespace {
bool toGrayscale(const cv::Mat &input, cv::Mat &gray) {
  if (input.empty())
    return false;
  if (input.channels() == 1)
    gray = input;
  else if (input.channels() == 3)
    cv::cvtColor(input, gray, cv::COLOR_BGR2GRAY);
  else if (input.channels() == 4)
    cv::cvtColor(input, gray, cv::COLOR_BGRA2GRAY);
  else
    return false;
  return true;
}

bool hasEdge(const std::vector<EdgeCandidate> &edges, int u, int v) {
  return std::any_of(
      edges.begin(), edges.end(), [u, v](const EdgeCandidate &edge) {
        return (edge.u == u && edge.v == v) || (edge.u == v && edge.v == u);
      });
}

bool hasCircularVertexEvidence(const cv::Mat &darkMask,
                               const cv::Point2f &center, float radius,
                               bool allowFilledNode = true) {
  const int cx = cvRound(center.x);
  const int cy = cvRound(center.y);
  if (radius < 4.0f || cx < 0 || cy < 0 || cx >= darkMask.cols ||
      cy >= darkMask.rows)
    return false;

  // Outlined vertices must have a reasonably complete ring in every
  // quadrant. This is stricter than the previous single total-coverage
  // threshold, which allowed the bowls of printed 6/9 glyphs to pass.
  int ringHits = 0;
  int quadrantHits[4] = {0, 0, 0, 0};
  constexpr int samples = 72;
  for (int i = 0; i < samples; ++i) {
    const float angle =
        2.0f * static_cast<float>(CV_PI) * static_cast<float>(i) / samples;
    bool hit = false;
    for (float offset : {-2.0f, 0.0f, 2.0f}) {
      const int x = cvRound(center.x + (radius + offset) * std::cos(angle));
      const int y = cvRound(center.y + (radius + offset) * std::sin(angle));
      if (x >= 0 && x < darkMask.cols && y >= 0 && y < darkMask.rows &&
          darkMask.at<unsigned char>(y, x) != 0) {
        hit = true;
        break;
      }
    }
    if (hit) {
      ++ringHits;
      const int quadrant = std::min(3, i / (samples / 4));
      ++quadrantHits[quadrant];
    }
  }

  const float ringCoverage = static_cast<float>(ringHits) / samples;
  bool allQuadrantsPresent = true;
  constexpr int samplesPerQuadrant = samples / 4;
  for (int hits : quadrantHits) {
    const float coverage = static_cast<float>(hits) / samplesPerQuadrant;
    if (coverage < 0.45f) {
      allQuadrantsPresent = false;
      break;
    }
  }
  if (ringCoverage >= 0.64f && allQuadrantsPresent)
    return true;

  // Filled-node evidence is only used by the distance-transform detector.
  // Do not let a dense digit glyph inside a Hough circle qualify as a node.
  if (!allowFilledNode)
    return false;

  const float innerRadius = radius * 0.55f;
  int innerPixels = 0;
  int darkInnerPixels = 0;
  const int bounds = cvCeil(innerRadius);
  for (int dy = -bounds; dy <= bounds; ++dy) {
    for (int dx = -bounds; dx <= bounds; ++dx) {
      if (static_cast<float>(dx * dx + dy * dy) > innerRadius * innerRadius)
        continue;
      const int x = cx + dx;
      const int y = cy + dy;
      if (x < 0 || x >= darkMask.cols || y < 0 || y >= darkMask.rows)
        continue;
      ++innerPixels;
      if (darkMask.at<unsigned char>(y, x) != 0)
        ++darkInnerPixels;
    }
  }
  const float innerFill =
      innerPixels == 0 ? 0.0f
                       : static_cast<float>(darkInnerPixels) / innerPixels;

  return innerFill >= 0.70f;
}

// Scores a quadratic Bezier path against the distance-to-edge image.
// The endpoints are trimmed to avoid mistaking the vertex outlines for edges.
void detectArrowheadsOnEdge(const cv::Mat &gray, const cv::Point2f &a,
                            const cv::Point2f &b, float radiusA, float radiusB,
                            bool &arrowAtA, bool &arrowAtB) {
  const cv::Point2f delta = b - a;
  const float length = cv::norm(delta);
  if (length < radiusA + radiusB + 25.0f)
    return;
  const cv::Point2f axis = delta * (1.0f / length);
  const cv::Point2f normal(-axis.y, axis.x);
  const float firstDistance = radiusA + 7.0f;
  const float lastDistance = length - radiusB - 7.0f;
  const int halfSpan =
      std::max(10, cvRound(std::min(radiusA, radiusB) * 0.82f));
  const int headWidthThreshold =
      std::max(11, cvRound(std::min(radiusA, radiusB) * 0.34f));
  const float step = 2.0f;

  // Scan the full visible edge, not just the area beside the vertex.
  // Many diagram styles place arrowheads partway along a long edge.
  std::vector<float> positions;
  std::vector<int> widths;
  for (float distance = firstDistance; distance <= lastDistance;
       distance += step) {
    const cv::Point2f sampleCenter = a + axis * distance;
    int width = 0;
    int currentRun = 0;
    for (int offset = -halfSpan; offset <= halfSpan; ++offset) {
      const cv::Point2f p = sampleCenter + normal * static_cast<float>(offset);
      const int x = cvRound(p.x);
      const int y = cvRound(p.y);
      const bool dark = x >= 0 && x < gray.cols && y >= 0 && y < gray.rows &&
                        gray.at<unsigned char>(y, x) < 125;
      if (dark) {
        ++currentRun;
        width = std::max(width, currentRun);
      } else {
        currentRun = 0;
      }
    }
    positions.push_back(distance);
    widths.push_back(width);
  }

  // Group consecutive wide cross-sections into arrowhead regions. The
  // narrow edge shaft is ignored; a filled triangular head is much wider.
  std::vector<float> headCenters;
  std::size_t i = 0;
  while (i < widths.size()) {
    if (widths[i] < headWidthThreshold) {
      ++i;
      continue;
    }
    const std::size_t begin = i;
    float weightedPosition = 0.0f;
    float totalWeight = 0.0f;
    while (i < widths.size() && widths[i] >= headWidthThreshold) {
      const float weight =
          static_cast<float>(widths[i] - headWidthThreshold + 1);
      weightedPosition += positions[i] * weight;
      totalWeight += weight;
      ++i;
    }
    if (i - begin >= 2 && totalWeight > 0.0f)
      headCenters.push_back(weightedPosition / totalWeight);
  }

  // The vertex ring itself, and arrowheads belonging to other edges
  // that enter the same node, can create a wide profile near an endpoint.
  // A genuine edge arrowhead must have its filled triangular body clear of
  // both node outlines. This prevents one nearby arrow from making several
  // incident edges appear bidirectional.
  // Keep a generous exclusion zone around each vertex. Small filled
  // decorations or arrow-like fragments near the node boundary are not
  // reliable evidence of direction; real arrowheads on the shaft are
  // expected farther away from the circle.
  const float endpointClearanceA = radiusA + 30.0f;
  const float endpointClearanceB = length - radiusB - 30.0f;
  for (float headCenter : headCenters) {
    if (headCenter <= endpointClearanceA || headCenter >= endpointClearanceB)
      continue;
    if (headCenter < length * 0.5f)
      arrowAtA = true;
    else
      arrowAtB = true;
  }
}

#ifdef DIGR_HAS_TESSERACT
struct PrintedNumber {
  int value = 0;
  cv::Point2f center{};
  float confidence = 0.0f;
};

std::vector<PrintedNumber>
readPrintedNumbers(const cv::Mat &gray,
                   const std::vector<VertexCandidate> &vertices) {
  std::vector<PrintedNumber> numbers;
  if (gray.empty())
    return numbers;

  // Mask only confirmed vertex candidates. A broad HoughCircles pass
  // over the whole page also finds rounded digits and curved edge fragments;
  // masking those circles can erase most of the actual weight labels.
  // A number inside a reviewed vertex is excluded, while nearby standalone
  // numbers remain available to OCR.
  cv::Mat textImage = gray.clone();
  for (const VertexCandidate &vertex : vertices) {
    cv::circle(textImage,
               cv::Point(cvRound(vertex.center.x), cvRound(vertex.center.y)),
               cvRound(vertex.radius) + 5, cv::Scalar(255), cv::FILLED,
               cv::LINE_AA);
  }

  // Sparse-text mode is designed for labels scattered around a diagram.
  // Unlike the old midpoint crop, this reads weights wherever they appear
  // along an edge, including labels placed above, below, or beside it.
  cv::Mat enlarged;
  cv::resize(textImage, enlarged, cv::Size(), 2.0, 2.0, cv::INTER_CUBIC);
  cv::Mat enhanced;
  cv::GaussianBlur(enlarged, enhanced, cv::Size(3, 3), 0.0);
  cv::threshold(enhanced, enhanced, 0, 255,
                cv::THRESH_BINARY | cv::THRESH_OTSU);

  tesseract::TessBaseAPI ocr;
  if (ocr.Init(nullptr, "eng", tesseract::OEM_LSTM_ONLY) != 0)
    return numbers;
  // Graph labels are scattered, but in our sample diagrams the sparse-text
  // mode often returns empty or zero-confidence boxes. Single-block mode
  // consistently reads the isolated numeric labels after vertex masking.
  ocr.SetPageSegMode(tesseract::PSM_SINGLE_BLOCK);
  ocr.SetVariable("tessedit_char_whitelist", "0123456789");
  ocr.SetVariable("classify_bln_numeric_mode", "1");
  ocr.SetImage(enhanced.data, enhanced.cols, enhanced.rows, 1,
               static_cast<int>(enhanced.step));

  tesseract::ResultIterator *iterator = ocr.GetIterator();
  if (iterator) {
    do {
      char *raw = iterator->GetUTF8Text(tesseract::RIL_WORD);
      if (!raw)
        continue;
      std::string digits;
      for (const char *p = raw; *p; ++p)
        if (*p >= '0' && *p <= '9')
          digits.push_back(*p);
      delete[] raw;

      if (digits.empty())
        continue;
      const float certainty =
          iterator->Confidence(tesseract::RIL_WORD) / 100.0f;
      if (certainty < 0.15f)
        continue;

      int left = 0, top = 0, right = 0, bottom = 0;
      if (!iterator->BoundingBox(tesseract::RIL_WORD, &left, &top, &right,
                                 &bottom))
        continue;
      try {
        const long parsed = std::stol(digits);
        if (parsed < 0 || parsed > 1000000000L)
          continue;
        numbers.push_back(
            {static_cast<int>(parsed),
             {0.5f * (left + right) / 2.0f, 0.5f * (top + bottom) / 2.0f},
             std::clamp(certainty, 0.0f, 1.0f)});
      } catch (...) {
        // Ignore malformed or overflowing OCR output.
      }
    } while (iterator->Next(tesseract::RIL_WORD));
  }
  ocr.End();
  return numbers;
}

void assignPrintedWeights(const cv::Mat &gray,
                          const std::vector<VertexCandidate> &vertices,
                          std::vector<EdgeCandidate> &edges) {
  const std::vector<PrintedNumber> numbers = readPrintedNumbers(gray, vertices);
  if (numbers.empty() || edges.empty())
    return;

  // Weight labels are often printed well above or below an edge. Use a
  // scale-aware proximity radius rather than the old narrow edge corridor.
  const float maxLabelDistance = std::max(
      30.0f, static_cast<float>(std::min(gray.cols, gray.rows)) * 0.07f);

  for (const PrintedNumber &number : numbers) {
    int bestEdge = -1;
    float bestDistance = std::numeric_limits<float>::max();

    for (int i = 0; i < static_cast<int>(edges.size()); ++i) {
      const EdgeCandidate &edge = edges[i];
      if (edge.u < 0 || edge.v < 0 ||
          edge.u >= static_cast<int>(vertices.size()) ||
          edge.v >= static_cast<int>(vertices.size()))
        continue;

      const cv::Point2f a(vertices[edge.u].center.x, vertices[edge.u].center.y);
      const cv::Point2f b(vertices[edge.v].center.x, vertices[edge.v].center.y);
      const cv::Point2f delta = b - a;
      const float lengthSquared = delta.dot(delta);
      if (lengthSquared < 1.0f)
        continue;

      // Find the closest point on the finite edge segment.
      const float projection = (number.center - a).dot(delta) / lengthSquared;
      const float t = std::clamp(projection, 0.0f, 1.0f);
      const cv::Point2f closestPoint = a + delta * t;
      const float distance = cv::norm(number.center - closestPoint);

      if (distance < bestDistance) {
        bestDistance = distance;
        bestEdge = i;
      }
    }

    // Only numbers near an edge are weights. If multiple edges are
    // nearby, the closest edge receives the number.
    if (bestEdge >= 0 && bestDistance <= maxLabelDistance) {
      EdgeCandidate &edge = edges[bestEdge];
      if (number.confidence > edge.weightConfidence) {
        edge.weight = number.value;
        edge.weightConfidence = number.confidence;
      }
    }
  }
}
#endif

float scoreCurve(const cv::Mat &distanceToEdge, const cv::Point2f &start,
                 const cv::Point2f &control, const cv::Point2f &end,
                 float firstT, float lastT, int sampleCount) {
  int supported = 0;
  int currentRun = 0;
  int longestRun = 0;
  int supportedAtStart = 0;
  int supportedAtEnd = 0;
  const int endpointWindow = std::max(3, (sampleCount + 1) / 8);
  for (int i = 0; i <= sampleCount; ++i) {
    const float fraction = static_cast<float>(i) / sampleCount;
    const float t = firstT + (lastT - firstT) * fraction;
    const float oneMinusT = 1.0f - t;
    const cv::Point2f point = start * (oneMinusT * oneMinusT) +
                              control * (2.0f * oneMinusT * t) + end * (t * t);

    const int x = cvRound(point.x);
    const int y = cvRound(point.y);
    const bool onEdge = x >= 0 && x < distanceToEdge.cols && y >= 0 &&
                        y < distanceToEdge.rows &&
                        distanceToEdge.at<float>(y, x) <= 5.0f;
    if (onEdge) {
      ++supported;
      ++currentRun;
      longestRun = std::max(longestRun, currentRun);
      if (i < endpointWindow)
        ++supportedAtStart;
      if (i >= sampleCount + 1 - endpointWindow)
        ++supportedAtEnd;
    } else {
      currentRun = 0;
    }
  }

  const float coverage = static_cast<float>(supported) / (sampleCount + 1);
  const float continuity = static_cast<float>(longestRun) / (sampleCount + 1);
  const float startCoverage =
      static_cast<float>(supportedAtStart) / endpointWindow;
  const float endCoverage = static_cast<float>(supportedAtEnd) / endpointWindow;
  // A real edge must be visible near BOTH vertex boundaries. Without these
  // endpoint checks, a short central segment can match the middle of a
  // large Bezier curve and be mistaken for a complete connection.
  if (coverage < 0.64f || continuity < 0.38f || startCoverage < 0.35f ||
      endCoverage < 0.35f)
    return 0.0f;
  return std::min(1.0f, 0.7f * coverage + 0.3f * continuity);
}

float scoreStraight(const cv::Mat &distanceToEdge, const cv::Point2f &a,
                    const cv::Point2f &b, float startDistance,
                    float endDistance, int sampleCount) {
  const cv::Point2f axis = (b - a) * (1.0f / cv::norm(b - a));
  int supported = 0;
  int currentRun = 0;
  int longestRun = 0;
  int supportedAtStart = 0;
  int supportedAtEnd = 0;
  const int endpointWindow = std::max(3, (sampleCount + 1) / 8);
  for (int i = 0; i <= sampleCount; ++i) {
    const float t = static_cast<float>(i) / sampleCount;
    const float distance = startDistance + (endDistance - startDistance) * t;
    const cv::Point2f point = a + axis * distance;
    const int x = cvRound(point.x);
    const int y = cvRound(point.y);
    const bool onEdge = x >= 0 && x < distanceToEdge.cols && y >= 0 &&
                        y < distanceToEdge.rows &&
                        distanceToEdge.at<float>(y, x) <= 4.5f;
    if (onEdge) {
      ++supported;
      ++currentRun;
      longestRun = std::max(longestRun, currentRun);
      if (i < endpointWindow)
        ++supportedAtStart;
      if (i >= sampleCount + 1 - endpointWindow)
        ++supportedAtEnd;
    } else {
      currentRun = 0;
    }
  }

  const float coverage = static_cast<float>(supported) / (sampleCount + 1);
  const float continuity = static_cast<float>(longestRun) / (sampleCount + 1);
  const float startCoverage =
      static_cast<float>(supportedAtStart) / endpointWindow;
  const float endCoverage = static_cast<float>(supportedAtEnd) / endpointWindow;
  if (coverage < 0.66f || continuity < 0.45f || startCoverage < 0.35f ||
      endCoverage < 0.35f)
    return 0.0f;
  return std::min(1.0f, 0.75f * coverage + 0.25f * continuity);
}
} // namespace

bool preprocessGraphImage(const std::string &imagePath, cv::Mat &grayscale,
                          std::string &error) {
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

void sortVertexCandidatesReadingOrder(std::vector<VertexCandidate> &vertices) {
  if (vertices.size() < 2)
    return;

  // Estimate a row tolerance from the detected circle sizes. This absorbs
  // small Hough-center errors without merging clearly separate graph rows.
  std::vector<float> radii;
  radii.reserve(vertices.size());
  for (const VertexCandidate &vertex : vertices)
    if (vertex.radius > 0.0f)
      radii.push_back(vertex.radius);
  float typicalRadius = 18.0f;
  if (!radii.empty()) {
    std::sort(radii.begin(), radii.end());
    typicalRadius = radii[radii.size() / 2];
  }
  const float rowTolerance = std::max(14.0f, typicalRadius * 0.9f);

  std::stable_sort(vertices.begin(), vertices.end(),
                   [](const VertexCandidate &a, const VertexCandidate &b) {
                     if (a.center.y != b.center.y)
                       return a.center.y < b.center.y;
                     return a.center.x < b.center.x;
                   });

  std::vector<std::vector<VertexCandidate>> rows;
  std::vector<float> rowCenters;
  for (const VertexCandidate &vertex : vertices) {
    if (rows.empty() ||
        std::abs(vertex.center.y - rowCenters.back()) > rowTolerance) {
      rows.push_back({vertex});
      rowCenters.push_back(vertex.center.y);
    } else {
      auto &row = rows.back();
      row.push_back(vertex);
      float totalY = 0.0f;
      for (const VertexCandidate &member : row)
        totalY += member.center.y;
      rowCenters.back() = totalY / static_cast<float>(row.size());
    }
  }

  vertices.clear();
  for (auto &row : rows) {
    std::stable_sort(row.begin(), row.end(),
                     [](const VertexCandidate &a, const VertexCandidate &b) {
                       return a.center.x < b.center.x;
                     });
    vertices.insert(vertices.end(), row.begin(), row.end());
  }
}

std::vector<VertexCandidate>
detectVertexCandidates(const cv::Mat &grayscale,
                       const VertexDetectionSettings &settings) {
  std::vector<VertexCandidate> candidates;
  if (settings.minimumRadius <= 0 ||
      settings.maximumRadius < settings.minimumRadius ||
      settings.minimumCenterDistance <= 0 ||
      settings.houghHighThreshold <= 0.0 ||
      settings.houghAccumulatorThreshold <= 0.0)
    return candidates;

  cv::Mat gray;
  if (!toGrayscale(grayscale, gray))
    return candidates;

  int blurKernel = std::max(1, settings.blurKernel);
  if (blurKernel % 2 == 0)
    ++blurKernel;
  if (blurKernel > 1)
    cv::GaussianBlur(gray, gray, cv::Size(blurKernel, blurKernel), 1.2);

  // Build a dark-pixel mask once. Hough circles are good for outlined
  // vertices, but can miss solid dots and occasionally mistake round digits
  // (especially 6 and 9) for nodes.
  cv::Mat darkMask;
  cv::threshold(gray, darkMask, 0, 255,
                cv::THRESH_BINARY_INV | cv::THRESH_OTSU);

  std::vector<cv::Vec3f> circles;
  cv::HoughCircles(gray, circles, cv::HOUGH_GRADIENT, 1.2,
                   static_cast<double>(settings.minimumCenterDistance),
                   settings.houghHighThreshold,
                   settings.houghAccumulatorThreshold, settings.minimumRadius,
                   settings.maximumRadius);

  // HoughCircles can fit the inside of a printed digit's bowl instead of
  // the actual outer boundary. A real outlined node has dark pixels just
  // inside its detected radius and a clear background just outside it.
  // Checking both sides rejects the shifted 9-bowl fit that passes a simple
  // ring-coverage test.
  auto hasCircularBoundaryProfile = [&](const cv::Point2f &center,
                                        float radius) {
    auto ringCoverageAt = [&](float sampleRadius) {
      int hits = 0;
      constexpr int samples = 72;
      for (int i = 0; i < samples; ++i) {
        const float angle =
            2.0f * static_cast<float>(CV_PI) * i / samples;
        bool dark = false;
        for (float offset : {-1.0f, 0.0f, 1.0f}) {
          const int x = cvRound(center.x + (sampleRadius + offset) *
                                                std::cos(angle));
          const int y = cvRound(center.y + (sampleRadius + offset) *
                                                std::sin(angle));
          if (x >= 0 && x < darkMask.cols && y >= 0 && y < darkMask.rows &&
              darkMask.at<unsigned char>(y, x) != 0) {
            dark = true;
            break;
          }
        }
        if (dark)
          ++hits;
      }
      return static_cast<float>(hits) / samples;
    };

    // HoughCircles often estimates a radius a few pixels inside the
    // visible stroke. Sample just outside that estimate to verify the rim.
    const float innerCoverage =
        std::max(ringCoverageAt(radius - 2.0f),
                 ringCoverageAt(radius + 2.0f));

    // A genuine circle should have clear background beyond its rim. A 6/9
    // can have a convincing inner loop, but its attached tail creates an
    // asymmetric extension. Check the outer annulus by quadrant so a short
    // connected graph edge is tolerated while a digit's tail is rejected.
    const float outerRadius = radius + std::max(8.0f, radius * 0.40f);
    const float outerCoverage = ringCoverageAt(outerRadius);
    float maximumOuterQuadrantCoverage = 0.0f;
    constexpr int samples = 72;
    constexpr int samplesPerQuadrant = samples / 4;
    for (int quadrant = 0; quadrant < 4; ++quadrant) {
      int hits = 0;
      for (int sample = 0; sample < samplesPerQuadrant; ++sample) {
        const int i = quadrant * samplesPerQuadrant + sample;
        const float angle = 2.0f * static_cast<float>(CV_PI) * i / samples;
        bool dark = false;
        for (float offset : {-1.0f, 0.0f, 1.0f}) {
          const int x = cvRound(center.x + (outerRadius + offset) * std::cos(angle));
          const int y = cvRound(center.y + (outerRadius + offset) * std::sin(angle));
          if (x >= 0 && x < darkMask.cols && y >= 0 && y < darkMask.rows &&
              darkMask.at<unsigned char>(y, x) != 0) {
            dark = true;
            break;
          }
        }
        if (dark) ++hits;
      }
      maximumOuterQuadrantCoverage =
          std::max(maximumOuterQuadrantCoverage,
                   static_cast<float>(hits) / samplesPerQuadrant);
    }
    return innerCoverage >= 0.56f && outerCoverage <= 0.30f &&
           maximumOuterQuadrantCoverage <= 0.22f;
  };

  candidates.reserve(circles.size() + 16);

  // HoughCircles can return several slightly different circles for the same
  // physical node. Keep the larger, better-supported candidate and suppress
  // nearby detections before adding them to the shared candidate list.
  auto addUniqueCandidate = [&](const cv::Point2f &center, float radius) {
    for (VertexCandidate &existing : candidates) {
      const cv::Point2f existingCenter(existing.center.x, existing.center.y);
      const float pairDistance =
          std::max(8.0f, std::min(existing.radius, radius) * 0.70f);
      if (cv::norm(center - existingCenter) < pairDistance) {
        // Prefer the candidate with the larger radius estimate. Hough circles
        // are processed before distance-transform peaks, so this also keeps
        // the stable outline estimate for hollow vertices.
        if (radius > existing.radius) {
          existing.center = {center.x, center.y};
          existing.radius = radius;
        }
        return;
      }
    }
    VertexCandidate candidate;
    candidate.center = {center.x, center.y};
    candidate.radius = radius;
    candidates.push_back(candidate);
  };

  for (const cv::Vec3f &circle : circles) {
    const cv::Point2f center(circle[0], circle[1]);
    if (hasCircularVertexEvidence(darkMask, center, circle[2], false) &&
        hasCircularBoundaryProfile(center, circle[2]))
      addUniqueCandidate(center, circle[2]);
  }

  auto hasSolidCircularCore = [&](const cv::Point2f &center, float radius) {
    const float probeRadius = radius * 0.45f;

    constexpr int samples = 64;
    int hits = 0;
    int quadrantHits[4] = {0, 0, 0, 0};

    for (int i = 0; i < samples; ++i) {
      const float angle = 2.0f * static_cast<float>(CV_PI) * i / samples;

      bool dark = false;

      for (float offset : {-1.0f, 0.0f, 1.0f}) {
        const int x =
            cvRound(center.x + (probeRadius + offset) * std::cos(angle));

        const int y =
            cvRound(center.y + (probeRadius + offset) * std::sin(angle));

        if (x >= 0 && x < darkMask.cols && y >= 0 && y < darkMask.rows &&
            darkMask.at<unsigned char>(y, x) != 0) {
          dark = true;
          break;
        }
      }

      if (dark) {
        ++hits;
        ++quadrantHits[i / 16];
      }
    }

    const float coverage = static_cast<float>(hits) / samples;

    if (coverage < 0.90f)
      return false;

    for (int count : quadrantHits) {
      if (static_cast<float>(count) / 16.0f < 0.80f)
        return false;
    }

    // A filled vertex must also contain dark pixels at its actual center.
    // Testing only a ring lets the hollow bowl of a printed 9 pass as a
    // solid circular node. Measure the filled area, not just its perimeter.
    const float coreRadius = radius * 0.30f;
    int corePixels = 0;
    int darkCorePixels = 0;
    const int coreBounds = cvCeil(coreRadius);
    for (int dy = -coreBounds; dy <= coreBounds; ++dy) {
      for (int dx = -coreBounds; dx <= coreBounds; ++dx) {
        if (static_cast<float>(dx * dx + dy * dy) >
            coreRadius * coreRadius)
          continue;

        const int x = cvRound(center.x) + dx;
        const int y = cvRound(center.y) + dy;
        if (x < 0 || x >= darkMask.cols || y < 0 || y >= darkMask.rows)
          continue;

        ++corePixels;
        if (darkMask.at<unsigned char>(y, x) != 0)
          ++darkCorePixels;
      }
    }

    const float coreFill =
        corePixels == 0 ? 0.0f
                        : static_cast<float>(darkCorePixels) / corePixels;
    if (coreFill < 0.65f)
      return false;

    // A distance-transform peak is not automatically a circular vertex.
    // Triangular arrowheads and thick digit strokes can also contain a
    // locally wide dark region. Measure the distance from the candidate
    // center to the first background pixel along many radial directions.
    // A disk has nearly the same boundary distance in every direction;
    // triangles have a much larger spread. A few missing rays are allowed
    // because real vertices are connected to one or more edge shafts.
    std::vector<float> radialBoundaries;
    constexpr int radialSamples = 32;
    const float maximumProbe = radius * 2.2f;
    for (int i = 0; i < radialSamples; ++i) {
      const float angle =
          2.0f * static_cast<float>(CV_PI) * i / radialSamples;
      for (float distance = std::max(2.0f, radius * 0.35f);
           distance <= maximumProbe; distance += 0.75f) {
        const int x = cvRound(center.x + distance * std::cos(angle));
        const int y = cvRound(center.y + distance * std::sin(angle));
        if (x < 0 || x >= darkMask.cols || y < 0 || y >= darkMask.rows)
          break;
        if (darkMask.at<unsigned char>(y, x) == 0) {
          radialBoundaries.push_back(distance);
          break;
        }
      }
    }

    if (radialBoundaries.size() < radialSamples * 2 / 3)
      return false;

    std::sort(radialBoundaries.begin(), radialBoundaries.end());
    const float medianBoundary =
        radialBoundaries[radialBoundaries.size() / 2];
    if (medianBoundary < radius * 0.70f ||
        medianBoundary > radius * 1.55f)
      return false;

    const float allowedDeviation = std::max(2.5f, medianBoundary * 0.28f);
    const int circularRays = static_cast<int>(std::count_if(
        radialBoundaries.begin(), radialBoundaries.end(),
        [medianBoundary, allowedDeviation](float boundary) {
          return std::abs(boundary - medianBoundary) <= allowedDeviation;
        }));
    const float radialConsistency =
        static_cast<float>(circularRays) / radialBoundaries.size();

    return radialConsistency >= 0.78f;
  };

  // Detect filled circular nodes using the distance transform. The center
  // of a solid disk is farther from the background than any thin line or
  // ordinary digit stroke, even when graph edges touch the disk.
  cv::Mat distance;
  cv::distanceTransform(darkMask, distance, cv::DIST_L2, 5);
  cv::Mat localMaximum;
  cv::dilate(distance, localMaximum,
             cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(7, 7)));
  const float minimumBlobRadius = static_cast<float>(settings.minimumRadius);
  for (int y = 0; y < distance.rows; ++y) {
    const float *distanceRow = distance.ptr<float>(y);
    const float *maximumRow = localMaximum.ptr<float>(y);
    for (int x = 0; x < distance.cols; ++x) {
      const float radius = distanceRow[x];
      if (radius < minimumBlobRadius || radius > settings.maximumRadius ||
          radius + 0.25f < maximumRow[x])
        continue;

      const cv::Point2f center(static_cast<float>(x), static_cast<float>(y));
      if (!hasCircularVertexEvidence(darkMask, center, radius))
        continue;

      if (!hasSolidCircularCore(center, radius))
        continue;

      addUniqueCandidate(center, radius);
    }
  }

  sortVertexCandidatesReadingOrder(candidates);
  return candidates;
}

std::vector<EdgeCandidate>
detectEdgeCandidates(const cv::Mat &grayscale,
                     const std::vector<VertexCandidate> &vertices) {
  std::vector<EdgeCandidate> candidates;
  if (grayscale.empty() || vertices.size() < 2)
    return candidates;

  cv::Mat gray;
  if (!toGrayscale(grayscale, gray))
    return candidates;

  cv::Mat edges;
  cv::Canny(gray, edges, 45.0, 135.0);
  cv::Mat inverseEdges;
  cv::bitwise_not(edges, inverseEdges);
  cv::Mat distanceToEdge;
  cv::distanceTransform(inverseEdges, distanceToEdge, cv::DIST_L2, 3);

  // Arrowhead detection uses short line segments near each endpoint.
  // Direction is detected later from the widening silhouette of a filled
  // arrowhead, rather than relying on Hough segments of its two edges.

  // First pass: preserve the existing probabilistic-Hough straight detector.
  std::vector<cv::Vec4i> lines;
  const int minimumLineLength =
      std::max(12, std::min(gray.cols, gray.rows) / 35);
  cv::HoughLinesP(edges, lines, 1.0, CV_PI / 180.0, 18, minimumLineLength,
                  12.0);

  for (int u = 0; u < static_cast<int>(vertices.size()); ++u) {
    for (int v = u + 1; v < static_cast<int>(vertices.size()); ++v) {
      const cv::Point2f a(vertices[u].center.x, vertices[u].center.y);
      const cv::Point2f b(vertices[v].center.x, vertices[v].center.y);
      const cv::Point2f delta = b - a;
      const float length = std::sqrt(delta.dot(delta));
      if (length < 1.0f)
        continue;
      const cv::Point2f axis = delta * (1.0f / length);
      const cv::Point2f normal(-axis.y, axis.x);
      const float start = std::max(5.0f, vertices[u].radius + 3.0f);
      const float end = length - std::max(5.0f, vertices[v].radius + 3.0f);
      if (end <= start + 5.0f)
        continue;

      float bestCoverage = 0.0f;
      for (const cv::Vec4i &line : lines) {
        const cv::Point2f p(static_cast<float>(line[0]),
                            static_cast<float>(line[1]));
        const cv::Point2f q(static_cast<float>(line[2]),
                            static_cast<float>(line[3]));
        const cv::Point2f midpoint = (p + q) * 0.5f;
        if (std::abs((midpoint - a).dot(normal)) > 7.0f)
          continue;

        const cv::Point2f segment = q - p;
        const float segmentLength = std::sqrt(segment.dot(segment));
        if (segmentLength < 1.0f)
          continue;
        if (std::abs(segment.dot(axis) / segmentLength) < 0.94f)
          continue;

        float t1 = (p - a).dot(axis);
        float t2 = (q - a).dot(axis);
        if (t1 > t2)
          std::swap(t1, t2);
        const float overlap =
            std::max(0.0f, std::min(t2, end) - std::max(t1, start));
        bestCoverage = std::max(bestCoverage, overlap / (end - start));
      }

      const int sampleCount = std::max(40, cvRound(length / 2.5f));
      const float pathScore =
          scoreStraight(distanceToEdge, a, b, start, end, sampleCount);
      // Hough alignment finds a plausible segment; the full-path check
      // confirms that the connection actually reaches both vertices.
      if (bestCoverage >= 0.45f && pathScore >= 0.60f)
        candidates.push_back(
            {u, v, std::min(1.0f, 0.55f * bestCoverage + 0.45f * pathScore)});
    }
  }

  // Second pass: fit quadratic Bezier paths to the edge map. A distance
  // transform makes the score tolerant of anti-aliasing and small gaps.
  // Straight connections found above are kept as-is and are not duplicated.
  for (int u = 0; u < static_cast<int>(vertices.size()); ++u) {
    for (int v = u + 1; v < static_cast<int>(vertices.size()); ++v) {
      if (hasEdge(candidates, u, v))
        continue;

      const cv::Point2f a(vertices[u].center.x, vertices[u].center.y);
      const cv::Point2f b(vertices[v].center.x, vertices[v].center.y);
      const cv::Point2f delta = b - a;
      const float length = std::sqrt(delta.dot(delta));
      if (length < 1.0f)
        continue;

      const cv::Point2f axis = delta * (1.0f / length);
      const cv::Point2f normal(-axis.y, axis.x);
      const float startDistance = std::max(5.0f, vertices[u].radius + 3.0f);
      const float endDistance =
          length - std::max(5.0f, vertices[v].radius + 3.0f);
      const float gap = endDistance - startDistance;
      if (gap < 30.0f)
        continue;

      // Fit from the vertex centers. For broad arcs the tangent at a
      // vertex can be far from the straight chord, so trim by the
      // Bezier tangent length rather than by chord distance.
      const cv::Point2f midpoint = (a + b) * 0.5f;
      const int sampleCount = std::max(60, static_cast<int>(length / 2.5f));
      // A quadratic Bezier reaches half its control-point offset at
      // the midpoint. This wider range supports broad, near-semicircular
      // connections while remaining bounded by the image size.
      const float maximumBend =
          std::min(length * 0.90f,
                   static_cast<float>(std::max(gray.cols, gray.rows)) * 0.90f);
      const float bendStep = std::max(5.0f, maximumBend / 36.0f);
      float bestScore = 0.0f;

      // Search both sides of the chord, from subtle bows to broad arcs.
      for (float bend = 8.0f; bend <= maximumBend; bend += bendStep) {
        for (float sign : {-1.0f, 1.0f}) {
          const cv::Point2f control = midpoint + normal * (bend * sign);
          const float startT =
              std::clamp((vertices[u].radius + 3.0f) /
                             (2.0f * std::sqrt((control - a).dot(control - a))),
                         0.015f, 0.35f);
          const float endT =
              1.0f -
              std::clamp((vertices[v].radius + 3.0f) /
                             (2.0f * std::sqrt((control - b).dot(control - b))),
                         0.015f, 0.35f);
          if (endT <= startT + 0.1f)
            continue;
          bestScore =
              std::max(bestScore, scoreCurve(distanceToEdge, a, control, b,
                                             startT, endT, sampleCount));
        }
      }

      if (bestScore > 0.0f)
        candidates.push_back({u, v, bestScore});
    }
  }

  // Topology is established independently from direction and weight.
  return candidates;
}

void detectEdgeDirections(const cv::Mat &grayscale,
                          const std::vector<VertexCandidate> &vertices,
                          std::vector<EdgeCandidate> &edges) {
  cv::Mat gray;
  if (!toGrayscale(grayscale, gray)) return;

  for (EdgeCandidate &candidate : edges) {
    if (candidate.u < 0 || candidate.v < 0 ||
        candidate.u >= static_cast<int>(vertices.size()) ||
        candidate.v >= static_cast<int>(vertices.size()) ||
        candidate.u == candidate.v) continue;
    const cv::Point2f a(vertices[candidate.u].center.x, vertices[candidate.u].center.y);
    const cv::Point2f b(vertices[candidate.v].center.x, vertices[candidate.v].center.y);
    if (cv::norm(b - a) < 1.0f) continue;
    bool arrowAtU = false, arrowAtV = false;
    detectArrowheadsOnEdge(gray, a, b, vertices[candidate.u].radius,
                           vertices[candidate.v].radius, arrowAtU, arrowAtV);
    candidate.directed = arrowAtU || arrowAtV;
    candidate.reversed = arrowAtU && !arrowAtV;
    candidate.bidirectional = arrowAtU && arrowAtV;
    candidate.directionConfidence = candidate.directed ? 0.82f : 0.0f;
  }
}

void detectEdgeWeights(const cv::Mat &grayscale,
                       const std::vector<VertexCandidate> &vertices,
                       std::vector<EdgeCandidate> &edges) {
#ifdef DIGR_HAS_TESSERACT
  cv::Mat gray;
  if (toGrayscale(grayscale, gray)) assignPrintedWeights(gray, vertices, edges);
#else
  (void)grayscale;
  (void)vertices;
  (void)edges;
#endif
}
