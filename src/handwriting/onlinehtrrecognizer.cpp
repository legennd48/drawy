// SPDX-FileCopyrightText: 2026 Drawy contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "onlinehtrrecognizer.hpp"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {

constexpr float epsilon = 1e-6f;

struct Point {
    float x;
    float y;
};

std::vector<std::vector<Point>> resampleStrokes(const QVector<OnlineHtrRecognizer::Stroke> &strokes,
                                                float pointsPerUnit) {
    float minX = std::numeric_limits<float>::max();
    float minY = std::numeric_limits<float>::max();
    float maxY = std::numeric_limits<float>::lowest();
    bool hasPoint = false;

    for (const auto &stroke : strokes) {
        for (const auto &point : stroke) {
            minX = std::min(minX, static_cast<float>(point.x()));
            minY = std::min(minY, static_cast<float>(point.y()));
            maxY = std::max(maxY, static_cast<float>(point.y()));
            hasPoint = true;
        }
    }

    if (!hasPoint) {
        throw std::invalid_argument("Cannot recognize empty handwriting.");
    }

    const float height = maxY - minY;
    if (height <= epsilon) {
        throw std::invalid_argument("Handwriting must have non-zero height.");
    }

    const float interval = 1.0f / pointsPerUnit;
    std::vector<std::vector<Point>> resampled;
    resampled.reserve(static_cast<size_t>(strokes.size()));

    for (const auto &stroke : strokes) {
        if (stroke.isEmpty()) {
            continue;
        }

        auto normalize = [minX, minY, height](const QPointF &point) {
            return Point{(static_cast<float>(point.x()) - minX) / height,
                         (static_cast<float>(point.y()) - minY) / height};
        };

        std::vector<Point> points;
        points.push_back(normalize(stroke.front()));
        float distanceToNext = interval;

        for (qsizetype i = 1; i < stroke.size(); ++i) {
            const Point start = normalize(stroke[i - 1]);
            const Point end = normalize(stroke[i]);
            const float dx = end.x - start.x;
            const float dy = end.y - start.y;
            const float segmentLength = std::hypot(dx, dy);

            if (segmentLength <= epsilon) {
                continue;
            }

            for (float distance = distanceToNext; distance <= segmentLength; distance += interval) {
                const float ratio = distance / segmentLength;
                points.push_back({start.x + dx * ratio, start.y + dy * ratio});
            }
            distanceToNext -= segmentLength;
            while (distanceToNext <= epsilon) {
                distanceToNext += interval;
            }
        }

        const Point lastPoint = normalize(stroke.back());
        const Point sampledPoint = points.back();
        if (std::hypot(lastPoint.x - sampledPoint.x, lastPoint.y - sampledPoint.y) > epsilon) {
            points.push_back(lastPoint);
        }
        resampled.push_back(std::move(points));
    }

    return resampled;
}

std::vector<float> makeFeatures(const std::vector<std::vector<Point>> &strokes) {
    std::vector<float> features;
    for (const auto &stroke : strokes) {
        Point previous{};
        bool firstPoint = true;
        for (const auto &point : stroke) {
            features.push_back(firstPoint ? 0.0f : point.x - previous.x);
            features.push_back(firstPoint ? 0.0f : point.y - previous.y);
            features.push_back(firstPoint ? 1.0f : 0.0f);
            previous = point;
            firstPoint = false;
        }
    }
    return features;
}

QString readResource(const QString &resourcePath) {
    QFile file(resourcePath);
    if (!file.open(QIODevice::ReadOnly)) {
        throw std::runtime_error(
            QString("Failed to open handwriting model resource: %1").arg(resourcePath).toStdString());
    }
    return QString::fromUtf8(file.readAll());
}

} // namespace

OnlineHtrRecognizer::OnlineHtrRecognizer()
    : m_environment(ORT_LOGGING_LEVEL_WARNING, "Drawy") {
    QFile modelFile(":/models/online_htr.onnx");
    if (!modelFile.open(QIODevice::ReadOnly)) {
        throw std::runtime_error("Failed to open the bundled handwriting recognition model.");
    }
    m_modelData = modelFile.readAll();
    if (m_modelData.isEmpty()) {
        throw std::runtime_error("The bundled handwriting recognition model is empty.");
    }

    const auto config = QJsonDocument::fromJson(readResource(":/models/online_htr_config.json").toUtf8());
    if (!config.isObject()) {
        throw std::runtime_error("The bundled handwriting model configuration is invalid.");
    }

    const QJsonObject configObject = config.object();
    const QJsonArray charset = configObject.value("charset").toArray();
    const QJsonObject features = configObject.value("features").toObject();
    const double pointsPerUnit = features.value("points_per_unit").toDouble();
    const int numClasses = configObject.value("num_classes").toInt();
    if (charset.isEmpty() || !std::isfinite(pointsPerUnit) || pointsPerUnit <= 0.0 ||
        numClasses != charset.size() + 1) {
        throw std::runtime_error("The bundled handwriting model configuration is incomplete.");
    }

    for (const auto &character : charset) {
        const QString value = character.toString();
        if (value.size() != 1) {
            throw std::runtime_error("The bundled handwriting model has an invalid character set.");
        }
        m_charset.append(value);
    }
    m_pointsPerUnit = static_cast<float>(pointsPerUnit);

    Ort::SessionOptions options;
    options.SetIntraOpNumThreads(1);
    options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
    m_session = std::make_unique<Ort::Session>(m_environment, m_modelData.constData(),
                                                static_cast<size_t>(m_modelData.size()), options);
}

QString OnlineHtrRecognizer::recognize(const QVector<Stroke> &strokes) const {
    const auto normalizedStrokes = resampleStrokes(strokes, m_pointsPerUnit);
    auto features = makeFeatures(normalizedStrokes);
    if (features.empty()) {
        throw std::invalid_argument("Cannot recognize handwriting without any points.");
    }

    const std::array<int64_t, 3> shape{static_cast<int64_t>(features.size() / 3), 1, 3};
    auto memoryInfo = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    auto input = Ort::Value::CreateTensor<float>(memoryInfo, features.data(),
                                                 features.size(), shape.data(), shape.size());
    constexpr const char *inputNames[]{"ink"};
    constexpr const char *outputNames[]{"log_probs"};
    auto outputs = m_session->Run(Ort::RunOptions{nullptr}, inputNames, &input, 1, outputNames, 1);
    if (outputs.size() != 1 || !outputs.front().IsTensor()) {
        throw std::runtime_error("The handwriting model returned an invalid output.");
    }

    const auto outputInfo = outputs.front().GetTensorTypeAndShapeInfo();
    const auto outputShape = outputInfo.GetShape();
    if (outputShape.size() != 3 || outputShape[1] != 1 ||
        outputShape[2] != m_charset.size() + 1) {
        throw std::runtime_error("The handwriting model returned an unexpected output shape.");
    }

    const float *logProbabilities = outputs.front().GetTensorData<float>();
    const auto timeSteps = static_cast<size_t>(outputShape[0]);
    const auto classCount = static_cast<size_t>(outputShape[2]);
    QString result;
    int previousClass = -1;

    for (size_t time = 0; time < timeSteps; ++time) {
        const auto row = logProbabilities + time * classCount;
        const auto best = static_cast<int>(std::distance(row, std::max_element(row, row + classCount)));
        const int blankClass = static_cast<int>(classCount) - 1;
        if (best != blankClass && best != previousClass) {
            result.append(m_charset.at(best));
        }
        previousClass = best;
    }

    return result.trimmed();
}
