// SPDX-FileCopyrightText: 2026 Drawy contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QFrame>
#include <QString>

class QLabel;
class QLineEdit;
class QPushButton;

class HandwritingReviewWidget : public QFrame {
    Q_OBJECT

public:
    explicit HandwritingReviewWidget(QWidget *parent = nullptr);

    QString text() const;
    void setReviewText(const QString &text, const QString &error = {});
    void setBusy(bool busy);

signals:
    void acceptRequested(const QString &text);
    void retryRequested();
    void discardRequested();

private:
    void updateActions();

    QLineEdit *m_textEdit{};
    QLabel *m_statusLabel{};
    QPushButton *m_acceptButton{};
    QPushButton *m_retryButton{};
    QPushButton *m_discardButton{};
    bool m_busy{false};
};
