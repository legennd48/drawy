// SPDX-FileCopyrightText: 2026 Drawy contributors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "../src/handwriting/onlinehtrrecognizer.hpp"

#include <QCoreApplication>

#include <stdexcept>

int main(int argc, char **argv) {
    QCoreApplication application(argc, argv);
    OnlineHtrRecognizer recognizer;

    try {
        recognizer.recognize({});
        return 1;
    } catch (const std::invalid_argument &) {
    }

    const QVector<OnlineHtrRecognizer::Stroke> strokes{
        {QPointF{0, 0}, QPointF{0, 10}, QPointF{5, 10}, QPointF{5, 0}}};
    recognizer.recognize(strokes);

    return 0;
}
