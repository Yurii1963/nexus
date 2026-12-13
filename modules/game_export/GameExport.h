#pragma once
#include <QImage>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QVector>

#include "core/document/Document.h"

namespace nexus::gameexport {

/// Клип анимации — подряд идущие кадры с одним именем (Frame::clip). Кадры без имени образуют клип "anim".
struct Clip {
    QString name;
    int from = 0, to = 0;   ///< индексы кадров, включительно
    bool loop = true;
};
QVector<Clip> clipsOf(const DocData& d);

enum class Target { Generic, Unity, Godot };

struct Options {
    Target target = Target::Generic;
    QString baseName = QStringLiteral("sprite");
    int columns = 0;          ///< 0 — подобрать
    int padding = 1;          ///< зазор между кадрами в листе (px, до масштабирования)
    bool trim = true;         ///< обрезать пустые поля (общая рамка для всех кадров, чтобы анимация не «плавала»)
    int scale = 1;            ///< целочисленное увеличение без сглаживания (1..16) — для пиксель-арта
    QString godotResDir = QStringLiteral("res://");   ///< куда в проекте Godot положат файлы
    int pixelsPerUnit = 16;   ///< для Unity (Pixels Per Unit)
};

/// Общая рамка непустого содержимого всех кадров (в координатах холста).
QRect contentBounds(const DocData& d);

/// Записывает в папку dir: <name>.png (лист), <name>.json (универсальное описание) и файлы выбранного движка.
/// В written — список созданных файлов.
bool exportForGame(const DocData& d, const QString& dir, const Options& opt, QString* error, QStringList* written = nullptr);

}  // namespace nexus::gameexport
