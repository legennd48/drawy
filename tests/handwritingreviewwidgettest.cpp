// SPDX-FileCopyrightText: 2026 Drawy contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QApplication>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QTest>

#include "../src/handwriting/handwritingreviewwidget.hpp"

int main(int argc, char **argv) {
    QApplication application{argc, argv};
    HandwritingReviewWidget widget;

    QSignalSpy acceptSpy{&widget, &HandwritingReviewWidget::acceptRequested};
    QSignalSpy retrySpy{&widget, &HandwritingReviewWidget::retryRequested};
    QSignalSpy discardSpy{&widget, &HandwritingReviewWidget::discardRequested};
    if (!acceptSpy.isValid() || !retrySpy.isValid() || !discardSpy.isValid()) {
        return 1;
    }

    widget.setReviewText("correct this");
    widget.findChild<QPushButton *>("acceptHandwritingButton")->click();
    if (acceptSpy.size() != 1 || acceptSpy.front().front().toString() != "correct this") {
        return 1;
    }

    widget.findChild<QPushButton *>("retryHandwritingButton")->click();
    widget.findChild<QPushButton *>("discardHandwritingButton")->click();
    if (retrySpy.size() != 1 || discardSpy.size() != 1) {
        return 1;
    }

    widget.setBusy(true);
    if (widget.findChild<QPushButton *>("acceptHandwritingButton")->isEnabled() ||
        widget.findChild<QPushButton *>("retryHandwritingButton")->isEnabled() ||
        widget.findChild<QPushButton *>("discardHandwritingButton")->isEnabled()) {
        return 1;
    }

    widget.setBusy(false);
    widget.setReviewText({}, "Recognition failed; the ink is still here.");
    auto *textEdit = widget.findChild<QLineEdit *>("handwritingTextEdit");
    if (!textEdit || widget.findChild<QPushButton *>("acceptHandwritingButton")->isEnabled()) {
        return 1;
    }

    textEdit->setText("manual correction");
    return widget.findChild<QPushButton *>("acceptHandwritingButton")->isEnabled() ? 0 : 1;
}
