// SPDX-FileCopyrightText: 2026 Drawy contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "handwritingreviewwidget.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

HandwritingReviewWidget::HandwritingReviewWidget(QWidget *parent) : QFrame{parent} {
    setFrameStyle(QFrame::StyledPanel | QFrame::Raised);
    setAutoFillBackground(true);
    setProperty("class", "drawlyFrame");
    setMinimumWidth(380);

    auto *layout = new QVBoxLayout{this};
    auto *title = new QLabel{tr("Review recognized handwriting"), this};
    m_textEdit = new QLineEdit{this};
    m_textEdit->setObjectName("handwritingTextEdit");
    m_textEdit->setPlaceholderText(tr("Edit the recognized text here"));
    m_statusLabel = new QLabel{this};
    m_statusLabel->setWordWrap(true);

    auto *buttonLayout = new QHBoxLayout{};
    m_acceptButton = new QPushButton{tr("Accept"), this};
    m_retryButton = new QPushButton{tr("Retry"), this};
    m_discardButton = new QPushButton{tr("Discard"), this};
    m_acceptButton->setObjectName("acceptHandwritingButton");
    m_retryButton->setObjectName("retryHandwritingButton");
    m_discardButton->setObjectName("discardHandwritingButton");
    m_acceptButton->setDefault(true);
    buttonLayout->addWidget(m_acceptButton);
    buttonLayout->addWidget(m_retryButton);
    buttonLayout->addWidget(m_discardButton);

    layout->addWidget(title);
    layout->addWidget(m_textEdit);
    layout->addWidget(m_statusLabel);
    layout->addLayout(buttonLayout);

    connect(m_acceptButton, &QPushButton::clicked, this, [this]() {
        emit acceptRequested(m_textEdit->text());
    });
    connect(m_textEdit, &QLineEdit::returnPressed, this, [this]() {
        emit acceptRequested(m_textEdit->text());
    });
    connect(m_textEdit, &QLineEdit::textChanged, this, &HandwritingReviewWidget::updateActions);
    connect(m_retryButton, &QPushButton::clicked, this, &HandwritingReviewWidget::retryRequested);
    connect(m_discardButton,
            &QPushButton::clicked,
            this,
            &HandwritingReviewWidget::discardRequested);
}

QString HandwritingReviewWidget::text() const {
    return m_textEdit->text();
}

void HandwritingReviewWidget::setReviewText(const QString &text, const QString &error) {
    m_textEdit->setText(text);
    m_statusLabel->setText(error);
    m_statusLabel->setVisible(!error.isEmpty());
    updateActions();
}

void HandwritingReviewWidget::setBusy(bool busy) {
    m_busy = busy;
    m_textEdit->setEnabled(!busy);
    m_retryButton->setEnabled(!busy);
    m_discardButton->setEnabled(!busy);
    m_statusLabel->setText(busy ? tr("Recognizing locally...") : QString{});
    m_statusLabel->setVisible(busy);
    updateActions();
}

void HandwritingReviewWidget::updateActions() {
    m_acceptButton->setEnabled(!m_busy && !m_textEdit->text().trimmed().isEmpty());
}
