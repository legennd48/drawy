// SPDX-FileCopyrightText: 2025 Prayag Jain <prayagjain2@gmail.com>
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "controller.hpp"

#include <QDateTime>
#include <QInputDialog>
#include <QLineF>
#include <QMessageBox>
#include <QWheelEvent>

#include <algorithm>
#include <exception>
#include <utility>

#include "../canvas/canvas.hpp"
#include "../common/constants.hpp"
#include "../command/commandhistory.hpp"
#include "../command/insertitemcommand.hpp"
#include "../common/renderitems.hpp"
#include "../components/toolbar.hpp"
#include "../context/applicationcontext.hpp"
#include "../context/coordinatetransformer.hpp"
#include "../context/renderingcontext.hpp"
#include "../context/spatialcontext.hpp"
#include "../context/uicontext.hpp"
#include "../event/event.hpp"
#include "../item/text.hpp"
#include "../properties/widgets/propertymanager.hpp"
#include "../tools/tool.hpp"

Controller::Controller(QObject *parent)
    : QObject{parent},
      m_context(ApplicationContext::instance(dynamic_cast<QWidget *>(parent))) {
    m_context->setContexts();
    m_handwritingTimer.setSingleShot(true);
    m_handwritingTimer.setInterval(900);

    QObject::connect(&m_context->uiContext().toolBar(),
                     &ToolBar::assistedHandwritingToggled,
                     this,
                     &Controller::setAssistedHandwritingEnabled);
    QObject::connect(&m_handwritingTimer, &QTimer::timeout, this, &Controller::recognizeHandwriting);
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
}

void Controller::captureHandwritingPoint(const QPointF &position) {
    Canvas &canvas{m_context->renderingContext().canvas()};
    CoordinateTransformer &transformer{m_context->spatialContext().coordinateTransformer()};
    const QPointF worldPosition{
        transformer.viewToWorld(position * canvas.scale())};

    if (m_currentHandwritingStroke.isEmpty() ||
        QLineF(m_currentHandwritingStroke.back(), worldPosition).length() > 0.1) {
        m_currentHandwritingStroke.push_back(worldPosition);
    }
}

void Controller::finishHandwritingStroke() {
    m_capturingHandwriting = false;
    if (!m_currentHandwritingStroke.isEmpty()) {
        m_pendingHandwritingStrokes.push_back(std::move(m_currentHandwritingStroke));
        m_currentHandwritingStroke.clear();
        m_handwritingTimer.start();
    }
}

void Controller::recognizeHandwriting() {
    if (m_pendingHandwritingStrokes.isEmpty()) {
        return;
    }

    Canvas &canvas{m_context->renderingContext().canvas()};
    try {
        if (!m_handwritingRecognizer) {
            m_handwritingRecognizer = std::make_unique<OnlineHtrRecognizer>();
        }

        const QString recognizedText = m_handwritingRecognizer->recognize(m_pendingHandwritingStrokes);
        bool accepted = false;
        const QString correctedText = QInputDialog::getText(
            &canvas,
            tr("Assisted Handwriting"),
            tr("Review or correct the recognized text:"),
            QLineEdit::Normal,
            recognizedText,
            &accepted);

        if (!accepted || correctedText.trimmed().isEmpty()) {
            m_pendingHandwritingStrokes.clear();
            return;
        }

        QPointF textPosition = m_pendingHandwritingStrokes.front().front();
        for (const auto &stroke : m_pendingHandwritingStrokes) {
            for (const auto &point : stroke) {
                textPosition.setX(std::min(textPosition.x(), point.x()));
                textPosition.setY(std::min(textPosition.y(), point.y()));
            }
        }

        auto textItem = std::make_shared<TextItem>();
        auto &uiContext = m_context->uiContext();
        textItem->setProperty(Property::StrokeColor,
                              uiContext.propertyManager().value(Property::StrokeColor));
        textItem->setProperty(Property::FontSize,
                              uiContext.propertyManager().value(Property::FontSize));
        textItem->createTextBox(textPosition);
        textItem->insertText(correctedText);

        m_context->spatialContext().commandHistory().insert(
            std::make_shared<InsertItemCommand>(QVector<std::shared_ptr<Item>>{textItem}));
        m_context->renderingContext().markForRender();
        m_context->renderingContext().markForUpdate();
        m_pendingHandwritingStrokes.clear();
    } catch (const std::exception &error) {
        QMessageBox::warning(
            &canvas,
            tr("Handwriting Recognition Failed"),
            QString::fromUtf8(error.what()));
    }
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
