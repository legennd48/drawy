// SPDX-FileCopyrightText: 2026 Drawy contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QWidget>

#include "onlinehtrrecognizer.hpp"

class Canvas;
class CoordinateTransformer;

class HandwritingOverlay : public QWidget {
public:
    HandwritingOverlay(Canvas *canvas, CoordinateTransformer *transformer);

    void setCommittedStrokes(const QVector<OnlineHtrRecognizer::Stroke> &strokes);
    void startLiveStroke(const QPointF &point, const QColor &color);
    void appendLivePoint(const QPointF &point);
    void clearLiveStroke();

protected:
    void paintEvent(QPaintEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    Canvas *m_canvas{};
    CoordinateTransformer *m_transformer{};
    QVector<OnlineHtrRecognizer::Stroke> m_committedStrokes;
    OnlineHtrRecognizer::Stroke m_liveStroke;
    QColor m_color{Qt::white};
};
