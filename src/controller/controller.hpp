// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QDateTime>
#include <QMouseEvent>
#include <QObject>
#include <QTimer>

#include "../handwriting/onlinehtrrecognizer.hpp"
#include "../tools/tool.hpp"

#include <memory>

class ApplicationContext;

class Controller : public QObject {
    Q_OBJECT

public:
    Controller(QObject *parent = nullptr);
    ~Controller() override;

public slots:
    void mousePressed(QMouseEvent *event);
    void mouseMoved(QMouseEvent *event);
    void mouseReleased(QMouseEvent *event);
    void mouseDoubleClick(QMouseEvent *event);
    void mouseTripleClick(QMouseEvent *event);
    void keyPressed(QKeyEvent *event);
    void keyReleased(QKeyEvent *event);
    void inputMethodInvoked(QInputMethodEvent *event);
    void tablet(QTabletEvent *event);
    void wheel(QWheelEvent *event);
    void leave(QEvent *event);
    void setAssistedHandwritingEnabled(bool enabled);

private:
    void captureHandwritingPoint(const QPointF &position);
    void finishHandwritingStroke();
    void recognizeHandwriting();

    ApplicationContext *m_context{};
    qint64 m_lastTime{};
    qint64 m_lastClickTime{};
    int m_clickCount{};  // for double/triple clicks

    bool m_mouseMoved{false};
    bool m_movingWithMiddleClick{false};
    bool m_assistedHandwritingEnabled{false};
    bool m_capturingHandwriting{false};
    QTimer m_handwritingTimer;
    OnlineHtrRecognizer::Stroke m_currentHandwritingStroke;
    QVector<OnlineHtrRecognizer::Stroke> m_pendingHandwritingStrokes;
    std::unique_ptr<OnlineHtrRecognizer> m_handwritingRecognizer;
};
