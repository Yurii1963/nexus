#include "ui/main_window/Theme.h"

#include <QPalette>
#include <QStyleFactory>

namespace nexus::ui {

void applyDarkTheme(QApplication& app, const QString& qss) {
    app.setStyle(QStyleFactory::create("Fusion"));
    QPalette p;
    const QColor base(0x2b, 0x2d, 0x33), window(0x25, 0x27, 0x2c), text(0xe6, 0xe8, 0xee), dim(0x6c, 0x71, 0x7c);
    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, base);
    p.setColor(QPalette::AlternateBase, QColor(0x30, 0x33, 0x3a));
    p.setColor(QPalette::ToolTipBase, base);
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, QColor(0x3a, 0x3f, 0x4b));
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::BrightText, Qt::white);
    p.setColor(QPalette::Highlight, QColor(0x3d, 0x7f, 0xd1));
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::Link, QColor(0x4d, 0xa3, 0xff));
    p.setColor(QPalette::Disabled, QPalette::Text, dim);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, dim);
    p.setColor(QPalette::Disabled, QPalette::WindowText, dim);
    app.setPalette(p);
    app.setStyleSheet(qss);
}

}  // namespace nexus::ui
