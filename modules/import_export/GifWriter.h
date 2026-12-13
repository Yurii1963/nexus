#pragma once
#include <QImage>
#include <QSaveFile>
#include <QString>

namespace nexus {

/// Собственный кодировщик GIF89a: локальная палитра на кадр (точная при ≤256 цветах,
/// иначе median-cut), прозрачность, бесконечный цикл, LZW.
class GifWriter {
public:
    bool open(const QString& path, int width, int height, bool loop, QString* error);
    bool addFrame(const QImage& img, int delayCs, bool transparency);
    bool close(QString* error);
    void abort();

private:
    QSaveFile file_;
    int w_ = 0, h_ = 0;
    bool open_ = false;
};

}  // namespace nexus
