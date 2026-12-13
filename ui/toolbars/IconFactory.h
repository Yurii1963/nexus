#pragma once
#include <QIcon>
#include <QString>

namespace nexus::ui {

/// Единый набор векторных иконок (рисуются кодом в одном стиле: линия 1.8, скруглённые концы).
/// Неизвестное имя даёт пустую иконку с предупреждением в лог.
QIcon icon(const QString& name);
QStringList iconNames();

}  // namespace nexus::ui
