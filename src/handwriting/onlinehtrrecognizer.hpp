// SPDX-FileCopyrightText: 2026 Drawy contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <onnxruntime_cxx_api.h>

#include <QByteArray>
#include <QPointF>
#include <QString>
#include <QVector>

#include <memory>

class OnlineHtrRecognizer {
public:
    using Stroke = QVector<QPointF>;

    OnlineHtrRecognizer();

    QString recognize(const QVector<Stroke> &strokes) const;

private:
    Ort::Env m_environment;
    QByteArray m_modelData;
    QString m_charset;
    float m_pointsPerUnit{};
    std::unique_ptr<Ort::Session> m_session;
};
