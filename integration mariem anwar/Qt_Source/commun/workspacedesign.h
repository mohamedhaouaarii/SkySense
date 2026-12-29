#pragma once
#include <QtWidgets>
#include <QTextBoundaryFinder>

namespace WorkspaceDesign {
class Masthead final : public QFrame {
public:
    using QFrame::QFrame;
    void fitControls() {
        if (auto *date = findChild<QDateEdit *>("workspaceReportDate")) date->setFixedWidth(width() < 900 ? 140 : 165);
        if (auto *search = findChild<QLineEdit *>("workspaceSearch")) search->setMinimumWidth(180);
    }
protected:
    void resizeEvent(QResizeEvent *event) override {
        QFrame::resizeEvent(event);
        fitControls();
    }
};

inline QString initials(QString first, QString last, const QString &display = {}) {
    if (first.trimmed().isEmpty() && last.trimmed().isEmpty()) {
        const QStringList parts = display.simplified().split(' ', Qt::SkipEmptyParts);
        first = parts.value(0);
        if (parts.size() > 1) last = parts.last();
    }
    auto initial = [](QString text) {
        text = text.trimmed();
        QTextBoundaryFinder boundary(QTextBoundaryFinder::Grapheme, text);
        return text.left(qMax(0, boundary.toNextBoundary())).toUpper();
    };
    const QString value = initial(first) + initial(last);
    return value.isEmpty() ? QStringLiteral("—") : value;
}
}