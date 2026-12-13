#pragma once
#include <QColor>
#include <QImage>
#include <QString>
#include <functional>

#include "core/document/Document.h"

namespace nexus::exporter {

/// Прогресс: (сделано, всего). Вернуть false — отмена.
using Progress = std::function<bool(int done, int total)>;

struct GifOptions {
    bool transparency = true;
    bool loop = true;
    QColor background = Qt::white;
};

QStringList supportedImageSuffixes();
bool exportImage(const DocData& d, int frame, const QString& path, const QColor& background, QString* error);
bool exportPngSequence(const DocData& d, const QString& dir, const QString& baseName, const Progress& progress, QString* error);
bool exportGif(const DocData& d, const QString& path, const GifOptions& opt, const Progress& progress, QString* error);
QString findFfmpeg();
bool exportMp4(const DocData& d, const QString& path, const QColor& background, const Progress& progress, QString* error,
               const QString& ffmpegPath = QString());
QImage importImage(const QString& path, QString* error);

/// Спрайт-лист: все кадры в сетке. columns <= 0 — подобрать автоматически. Прозрачный фон.
QImage buildSpriteSheet(const DocData& d, int columns, int padding);
bool exportSpriteSheet(const DocData& d, const QString& pngPath, int columns, int padding, QString* error);

}  // namespace nexus::exporter
