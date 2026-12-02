// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "controller.hpp"

#include <QDateTime>
#include <QLineF>
#include <QWheelEvent>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <exception>
#include <utility>

#include "../canvas/canvas.hpp"
#include "../command/commandhistory.hpp"
#include "../command/insertitemcommand.hpp"
#include "../common/constants.hpp"
#include "../common/renderitems.hpp"
#include "../components/toolbar.hpp"
#include "../context/applicationcontext.hpp"
#include "../context/coordinatetransformer.hpp"
#include "../context/renderingcontext.hpp"
#include "../context/spatialcontext.hpp"
#include "../context/uicontext.hpp"
#include "../event/event.hpp"
#include "../handwriting/handwritingoverlay.hpp"
#include "../handwriting/handwritingreviewwidget.hpp"
#include "../item/text.hpp"
#include "../properties/widgets/propertymanager.hpp"
#include "../tools/tool.hpp"

Controller::Controller(QObject *parent)
    : QObject{parent},
      m_context(ApplicationContext::instance(dynamic_cast<QWidget *>(parent))) {
    m_context->setContexts();
    m_handwritingTimer.setSingleShot(true);
    m_handwritingTimer.setInterval(900);

    Canvas &canvas{m_context->renderingContext().canvas()};
    m_handwritingOverlay =
        new HandwritingOverlay(&canvas, &m_context->spatialContext().coordinateTransformer());
    m_handwritingReview = new HandwritingReviewWidget(&canvas);
    m_handwritingReview->hide();

    QObject::connect(&m_context->uiContext().toolBar(),
                     &ToolBar::assistedHandwritingToggled,
                     this,
                     &Controller::setAssistedHandwritingEnabled);
    QObject::connect(&m_handwritingTimer,
                     &QTimer::timeout,
                     this,
                     &Controller::queueHandwritingBatch);
    QObject::connect(&m_recognitionWatcher,
                     &QFutureWatcher<HandwritingRecognitionResult>::finished,
                     this,
                     &Controller::showHandwritingResult);
    QObject::connect(m_handwritingReview,
                     &HandwritingReviewWidget::acceptRequested,
                     this,
                     &Controller::acceptHandwriting);
    QObject::connect(m_handwritingReview,
                     &HandwritingReviewWidget::retryRequested,
                     this,
                     &Controller::recognizeCurrentHandwritingBatch);
    QObject::connect(m_handwritingReview,
                     &HandwritingReviewWidget::discardRequested,
                     this,
                     &Controller::discardHandwriting);
}

Controller::~Controller() {
    qDebug() << "Object deleted: Controller";
}

void Controller::mousePressed(QMouseEvent *event) {
    if (m_assistedHandwritingEnabled && event->button() == Qt::LeftButton) {
        m_handwritingTimer.stop();
        m_capturingHandwriting = true;
        m_currentHandwritingStroke.clear();
        captureHandwritingPoint(event->position());
        return;
    }

    // No on really clicks in this corner (0, 0) and this solves a
    // bug on Hyprland where it would register a mouse press in this corner
    if (event->pos() == QPoint{0, 0})
        return;

    qint64 lastTime{m_lastClickTime};
    m_lastClickTime = QDateTime::currentMSecsSinceEpoch();
    if (m_lastClickTime - lastTime <= Common::doubleClickInterval && !m_mouseMoved) {
        m_clickCount++;

        if (m_clickCount == 2) {
            mouseDoubleClick(event);
        } else if (m_clickCount == 3) {
            mouseTripleClick(event);
        }
        return;
    } else {
        m_clickCount = 1;
        m_mouseMoved = false;
    }

    Event &contextEvent{m_context->uiContext().event()};
    ToolBar &toolBar{m_context->uiContext().toolBar()};
    Canvas &canvas{m_context->renderingContext().canvas()};

    contextEvent.setPos(event->pos(), canvas.scale());
    contextEvent.setButton(event->button());
    contextEvent.setModifiers(event->modifiers());

    if (event->button() == Qt::MiddleButton) {
        m_movingWithMiddleClick = true;
        toolBar.curTool().cleanup();
        toolBar.tool(Tool::Move).mousePressed(m_context);
        return;
    }

    toolBar.curTool().mousePressed(m_context);

    if (event->type() != QEvent::TabletPress) {
        contextEvent.setPressure(1.0);
    }
}

void Controller::mouseDoubleClick(QMouseEvent *event) {
    Event &contextEvent{m_context->uiContext().event()};
    ToolBar &toolBar{m_context->uiContext().toolBar()};
    Canvas &canvas{m_context->renderingContext().canvas()};

    contextEvent.setPos(event->pos(), canvas.scale());
    contextEvent.setButton(event->button());
    contextEvent.setModifiers(event->modifiers());

    toolBar.curTool().mouseDoubleClick(m_context);
}

void Controller::mouseTripleClick(QMouseEvent *event) {
    Event &contextEvent{m_context->uiContext().event()};
    ToolBar &toolBar{m_context->uiContext().toolBar()};
    Canvas &canvas{m_context->renderingContext().canvas()};

    contextEvent.setPos(event->pos(), canvas.scale());
    contextEvent.setButton(event->button());
    contextEvent.setModifiers(event->modifiers());

    toolBar.curTool().mouseTripleClick(m_context);
}

void Controller::mouseMoved(QMouseEvent *event) {
    if (m_capturingHandwriting) {
        captureHandwritingPoint(event->position());
        return;
    }

    m_mouseMoved = true;

    Event &contextEvent{m_context->uiContext().event()};
    ToolBar &toolBar{m_context->uiContext().toolBar()};
    Canvas &canvas{m_context->renderingContext().canvas()};

    contextEvent.setPos(event->pos(), canvas.scale());
    contextEvent.setButton(event->button());
    contextEvent.setModifiers(event->modifiers());

    if (m_movingWithMiddleClick) {
        toolBar.tool(Tool::Move).mouseMoved(m_context);
        return;
    }

    toolBar.curTool().mouseMoved(m_context);
}

void Controller::mouseReleased(QMouseEvent *event) {
    if (m_capturingHandwriting && event->button() == Qt::LeftButton) {
        captureHandwritingPoint(event->position());
        finishHandwritingStroke();
        return;
    }

    Event &contextEvent{m_context->uiContext().event()};
    ToolBar &toolBar{m_context->uiContext().toolBar()};
    Canvas &canvas{m_context->renderingContext().canvas()};

    contextEvent.setPos(event->pos(), canvas.scale());
    contextEvent.setButton(event->button());
    contextEvent.setModifiers(event->modifiers());

    if (event->button() == Qt::MiddleButton) {
        m_movingWithMiddleClick = false;
        toolBar.tool(Tool::Move).mouseReleased(m_context);
        canvas.setCursor(toolBar.curTool().cursor());
        return;
    }

    toolBar.curTool().mouseReleased(m_context);
}

void Controller::tablet(QTabletEvent *event) {
    Event &ev{m_context->uiContext().event()};

    // TODO: Remove magic numbers
    ev.setPressure(event->pressure() / 1.60 + 0.375);
}

void Controller::keyPressed(QKeyEvent *event) {
    Event &contextEvent{m_context->uiContext().event()};
    ToolBar &toolBar{m_context->uiContext().toolBar()};

    contextEvent.setKey(event->key());
    contextEvent.setModifiers(event->modifiers());
    contextEvent.setText(event->text());

    toolBar.curTool().keyPressed(m_context);
}

void Controller::keyReleased(QKeyEvent *event) {
    Event &contextEvent{m_context->uiContext().event()};
    ToolBar &toolBar{m_context->uiContext().toolBar()};

    contextEvent.setKey(event->key());
    contextEvent.setModifiers(event->modifiers());
    contextEvent.setText(event->text());

    toolBar.curTool().keyReleased(m_context);
}

void Controller::inputMethodInvoked(QInputMethodEvent *event) {
}

void Controller::leave(QEvent *event) {
    ToolBar &toolBar{m_context->uiContext().toolBar()};

    toolBar.curTool().leave(m_context);
}

void Controller::setAssistedHandwritingEnabled(bool enabled) {
    m_assistedHandwritingEnabled = enabled;
    if (!enabled && m_capturingHandwriting) {
        finishHandwritingStroke();
    }
}

void Controller::captureHandwritingPoint(const QPointF &position) {
    Canvas &canvas{m_context->renderingContext().canvas()};
    CoordinateTransformer &transformer{m_context->spatialContext().coordinateTransformer()};
    const QPointF worldPosition{transformer.viewToWorld(position * canvas.scale())};

    if (m_currentHandwritingStroke.isEmpty() ||
        QLineF(m_currentHandwritingStroke.back(), worldPosition).length() > 0.1) {
        m_currentHandwritingStroke.push_back(worldPosition);
        const QColor color =
            m_context->uiContext().propertyManager().value(Property::StrokeColor).value<QColor>();
        if (m_currentHandwritingStroke.size() == 1) {
            m_handwritingOverlay->startLiveStroke(worldPosition, color);
        } else {
            m_handwritingOverlay->appendLivePoint(worldPosition);
        }
    }
}

void Controller::finishHandwritingStroke() {
    m_capturingHandwriting = false;
    if (!m_currentHandwritingStroke.isEmpty()) {
        m_pendingHandwritingStrokes.push_back(std::move(m_currentHandwritingStroke));
        m_currentHandwritingStroke.clear();
        m_handwritingTimer.start();
        m_handwritingOverlay->clearLiveStroke();
        updateHandwritingOverlay();
    }
}

void Controller::queueHandwritingBatch() {
    if (m_pendingHandwritingStrokes.isEmpty()) {
        return;
    }

    m_queuedHandwritingBatches.enqueue(std::move(m_pendingHandwritingStrokes));
    m_pendingHandwritingStrokes.clear();
    updateHandwritingOverlay();
    processNextHandwritingBatch();
}

void Controller::processNextHandwritingBatch() {
    if (m_isRecognizing || !m_reviewHandwritingStrokes.isEmpty() ||
        m_queuedHandwritingBatches.isEmpty()) {
        return;
    }

    m_reviewHandwritingStrokes = m_queuedHandwritingBatches.dequeue();
    m_handwritingReview->setReviewText({});
    m_handwritingReview->setBusy(true);
    m_handwritingReview->show();
    positionHandwritingReview();
    updateHandwritingOverlay();
    recognizeCurrentHandwritingBatch();
}

void Controller::recognizeCurrentHandwritingBatch() {
    if (m_isRecognizing || m_reviewHandwritingStrokes.isEmpty()) {
        return;
    }

    m_isRecognizing = true;
    m_handwritingReview->setBusy(true);
    const auto strokes = m_reviewHandwritingStrokes;
    m_recognitionWatcher.setFuture(QtConcurrent::run([strokes]() {
        try {
            thread_local std::unique_ptr<OnlineHtrRecognizer> recognizer;
            if (!recognizer) {
                recognizer = std::make_unique<OnlineHtrRecognizer>();
            }
            return HandwritingRecognitionResult{recognizer->recognize(strokes), {}};
        } catch (const std::exception &error) {
            return HandwritingRecognitionResult{{}, QString::fromUtf8(error.what())};
        } catch (...) {
            return HandwritingRecognitionResult{{}, QObject::tr("Unknown recognition error.")};
        }
    }));
}

void Controller::showHandwritingResult() {
    m_isRecognizing = false;
    const auto result = m_recognitionWatcher.result();
    QString error = result.error;
    if (error.isEmpty() && result.text.isEmpty()) {
        error = tr("No text was recognized. Edit the text or retry; your ink is still here.");
    } else if (!error.isEmpty()) {
        error = tr("Recognition failed: %1 Your ink is still here.").arg(error);
    }
    m_handwritingReview->setBusy(false);
    m_handwritingReview->setReviewText(result.text, error);
    positionHandwritingReview();
}

void Controller::acceptHandwriting(const QString &text) {
    if (m_isRecognizing || m_reviewHandwritingStrokes.isEmpty() || text.trimmed().isEmpty()) {
        return;
    }

    QPointF textPosition = m_reviewHandwritingStrokes.front().front();
    for (const auto &stroke : m_reviewHandwritingStrokes) {
        for (const auto &point : stroke) {
            textPosition.setX(std::min(textPosition.x(), point.x()));
            textPosition.setY(std::min(textPosition.y(), point.y()));
        }
    }

    try {
        auto textItem = std::make_shared<TextItem>();
        auto &propertyManager = m_context->uiContext().propertyManager();
        textItem->setProperty(Property::StrokeColor, propertyManager.value(Property::StrokeColor));
        textItem->setProperty(Property::FontSize, propertyManager.value(Property::FontSize));
        textItem->createTextBox(textPosition);
        textItem->insertText(text.trimmed());

        m_context->spatialContext().commandHistory().insert(
            std::make_shared<InsertItemCommand>(QVector<std::shared_ptr<Item>>{textItem}));
        m_context->renderingContext().markForRender();
        m_context->renderingContext().markForUpdate();
        discardHandwriting();
    } catch (const std::exception &error) {
        m_handwritingReview->setReviewText(text,
                                           tr("Could not insert text: %1 Your ink is still here.")
                                               .arg(QString::fromUtf8(error.what())));
    }
}

void Controller::discardHandwriting() {
    if (m_isRecognizing) {
        return;
    }

    m_reviewHandwritingStrokes.clear();
    m_handwritingReview->hide();
    updateHandwritingOverlay();
    processNextHandwritingBatch();
}

void Controller::updateHandwritingOverlay() {
    QVector<OnlineHtrRecognizer::Stroke> strokes = m_reviewHandwritingStrokes;
    strokes += m_pendingHandwritingStrokes;
    for (const auto &batch : m_queuedHandwritingBatches) {
        strokes += batch;
    }
    m_handwritingOverlay->setCommittedStrokes(strokes);
}

void Controller::positionHandwritingReview() {
    if (m_reviewHandwritingStrokes.isEmpty()) {
        return;
    }

    Canvas &canvas{m_context->renderingContext().canvas()};
    m_handwritingReview->adjustSize();
    const int width = std::min(520, canvas.width() - 24);
    m_handwritingReview->resize(std::max(320, width), m_handwritingReview->sizeHint().height());

    QPointF topLeft = m_reviewHandwritingStrokes.front().front();
    for (const auto &stroke : m_reviewHandwritingStrokes) {
        for (const auto &point : stroke) {
            topLeft.setX(std::min(topLeft.x(), point.x()));
            topLeft.setY(std::min(topLeft.y(), point.y()));
        }
    }

    const QPointF viewPosition =
        m_context->spatialContext().coordinateTransformer().worldToView(topLeft) / canvas.scale();
    const int maxX = std::max(12, canvas.width() - m_handwritingReview->width() - 12);
    const int maxY = std::max(12, canvas.height() - m_handwritingReview->height() - 12);
    const int x = std::clamp(qRound(viewPosition.x()), 12, maxX);
    const int y =
        std::clamp(qRound(viewPosition.y()) - m_handwritingReview->height() - 12, 12, maxY);
    m_handwritingReview->move(x, y);
}

void Controller::wheel(QWheelEvent *event) {
    const QPointF &offsetPos{m_context->spatialContext().offsetPos()};
    const qreal zoomFactor{m_context->renderingContext().zoomFactor()};
    Canvas &canvas{m_context->renderingContext().canvas()};

    if (event->modifiers() & Qt::ControlModifier) {
        int delta{event->angleDelta().y() > 0 ? 1 : -1};
        m_context->renderingContext().updateZoomFactor(delta);
        return;
    }

    m_context->spatialContext().setOffsetPos(offsetPos - event->angleDelta() / zoomFactor);

    m_context->renderingContext().markForRender();
    m_context->renderingContext().markForUpdate();
}
