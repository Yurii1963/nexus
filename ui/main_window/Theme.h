#pragma once
#include <QApplication>
#include <QString>

namespace nexus::ui {
/// Тёмная тема: стиль Fusion + палитра + таблица стилей (текст QSS передаётся снаружи, из ресурса или файла).
void applyDarkTheme(QApplication& app, const QString& qss);
}  // namespace nexus::ui
