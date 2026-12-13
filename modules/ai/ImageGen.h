#pragma once
#include <QByteArray>
#include <QImage>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QUrl>

class QNetworkAccessManager;
class QNetworkReply;

namespace nexus::ai {

/// Генерация картинки по описанию через внешний сервис с OpenAI-совместимым API (POST {baseUrl}/images/generations).
/// Нужен интернет и ВАШ ключ API; запросы обычно платные. Ключ нигде не логируется и уходит только на baseUrl.
struct GenSettings {
    QString baseUrl = QStringLiteral("https://api.openai.com/v1");
    QString model = QStringLiteral("gpt-image-1");
    QString apiKey;
    int size = 1024;           ///< сторона квадрата, px (1024 — самый совместимый)
    bool transparent = false;  ///< просить прозрачный фон (если сервис поддерживает)
    int timeoutSec = 120;
};

/// Чистые функции (тестируются без сети).
QUrl generationUrl(const GenSettings& s);
QByteArray buildRequestBody(const GenSettings& s, const QString& prompt);
/// Разбор ответа: b64_json → изображение; если пришёл url — вернёт его в *imageUrl. При ошибке сервиса — текст в *error.
QImage parseResponse(const QByteArray& json, QUrl* imageUrl, QString* error);
/// Проверка адреса: только https (http допустим лишь для localhost — для своих серверов и тестов).
bool isAllowedBaseUrl(const QUrl& u, QString* why = nullptr);

class ImageGenerator : public QObject {
    Q_OBJECT
public:
    explicit ImageGenerator(QObject* parent = nullptr);
    void generate(const GenSettings& s, const QString& prompt);
    void cancel();
signals:
    void finished(const QImage& image, const QString& error);  ///< error пуст при успехе
private:
    void fail(const QString& e);
    QNetworkAccessManager* nam_;
    QNetworkReply* reply_ = nullptr;
    bool done_ = false;
};

}  // namespace nexus::ai
