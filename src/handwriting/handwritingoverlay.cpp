// SPDX-FileCopyrightText: 2026 Drawy contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "handwritingoverlay.hpp"

#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>

#include "../canvas/canvas.hpp"
#include "../context/coordinatetransformer.hpp"

HandwritingOverlay::HandwritingOverlay(Canvas *canvas, CoordinateTransformer *transformer)
    : QWidget{canvas},
      m_canvas{canvas},
      m_transformer{transformer} {
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setAttribute(Qt::WA_TranslucentBackground);
    setGeometry(canvas->rect());
    canvas->installEventFilter(this);
}

void HandwritingOverlay::setCommittedStrokes(const QVector<OnlineHtrRecognizer::Stroke> &strokes) {
    m_committedStrokes = strokes;
    update();
}

void HandwritingOverlay::startLiveStroke(const QPointF &point, const QColor &color) {
    m_liveStroke = {point};
    m_color = color;
    update();
}

void HandwritingOverlay::appendLivePoint(const QPointF &point) {
    m_liveStroke.push_back(point);
    update();
}

void HandwritingOverlay::clearLiveStroke() {
    m_liveStroke.clear();
    update();
}

void HandwritingOverlay::paintEvent(QPaintEvent *) {
    QPainter painter{this};
    painter.setRenderHint(QPainter::Antialiasing);
    QPen pen{m_color, 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin};
    painter.setPen(pen);

    auto drawStroke = [this, &painter](const OnlineHtrRecognizer::Stroke &stroke) {
        if (stroke.isEmpty()) {
            return;
        }

        auto toView = [this](const QPointF &point) {
            return m_transformer->worldToView(point) / m_canvas->scale();
        };

        if (stroke.size() == 1) {
            painter.drawPoint(toView(stroke.front()));
            return;
        }

        QPainterPath path{toView(stroke.front())};
        for (qsizetype i = 1; i < stroke.size(); ++i) {
            path.lineTo(toView(stroke[i]));
        }
        painter.drawPath(path);
    };

    for (const auto &stroke : m_committedStrokes) {
        drawStroke(stroke);
    }
    drawStroke(m_liveStroke);
}

bool HandwritingOverlay::eventFilter(QObject *watched, QEvent *event) {
    if (watched == m_canvas) {
        if (event->type() == QEvent::Resize) {
            setGeometry(m_canvas->rect());
        } else if (event->type() == QEvent::Paint) {
            update();
        }
    }

    return QWidget::eventFilter(watched, event);
}
