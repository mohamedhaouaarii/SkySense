#pragma once

#include "apptheme.h"
#include <QDateEdit>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QResizeEvent>
#include <QTextBoundaryFinder>

namespace WorkspaceDesign {
class Masthead final : public QFrame {
public:
    using QFrame::QFrame;

    void fitControls()
    {
        const bool compact = width() < 1130;
        if (auto *row = qobject_cast<QHBoxLayout *>(layout())) {
            row->setContentsMargins(compact ? 16 : 34, 12, compact ? 12 : 24, 12);
            row->setSpacing(compact ? 7 : 16);
        }
        if (auto *date = findChild<QDateEdit *>("workspaceReportDate"))
            date->setFixedWidth(compact ? 140 : 165);
        if (auto *icon = findChild<QLabel *>("workspaceCalendarIcon"))
            icon->setVisible(!compact);
        if (auto *search = findChild<QLineEdit *>("workspaceSearch"))
            search->setMinimumWidth(compact ? 110 : 180);
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QFrame::resizeEvent(event);
        fitControls();
    }
};

inline QString initials(QString first, QString last, const QString &display = {})
{
    if (first.trimmed().isEmpty() && last.trimmed().isEmpty()) {
        const QStringList parts = display.simplified().split(' ', Qt::SkipEmptyParts);
        first = parts.value(0);
        if (parts.size() > 1) last = parts.last();
    }
    auto initial = [](QString value) {
        value = value.trimmed();
        QTextBoundaryFinder boundary(QTextBoundaryFinder::Grapheme, value);
        return value.left(qMax(0, boundary.toNextBoundary())).toUpper();
    };
    const QString value = initial(first) + initial(last);
    return value.isEmpty() ? QStringLiteral("—") : value;
}
}
