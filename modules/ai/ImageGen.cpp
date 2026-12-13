#include "modules/ai/ImageGen.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

namespace nexus::ai {

bool isAllowedBaseUrl(const QUrl& u, QString* why) {
    if (!u.isValid() || u.host().isEmpty()) { if (why) *why = QStringLiteral("Некорректный адрес сервиса"); return false; }
    const QString sch = u.scheme().toLower();
    if (sch == "https") return true;
    if (sch == "http" && (u.host() == "localhost" || u.host() == "127.0.0.1")) return true;
    if (why) *why = QStringLiteral("Разрешён только https (http — только для localhost): иначе ключ ушёл бы открытым текстом");
    return false;
}

QUrl generationUrl(const GenSettings& s) {
    QString b = s.baseUrl.trimmed();
    while (b.endsWith('/')) b.chop(1);
    return QUrl(b + QStringLiteral("/images/generations"));
}

QByteArray buildRequestBody(const GenSettings& s, const QString& prompt) {
    const int sz = qBound(256, s.size, 4096);
    QJsonObject o;
    o["model"] = s.model;
    o["prompt"] = prompt;
    o["n"] = 1;
    o["size"] = QStringLiteral("%1x%1").arg(sz);
    if (s.transparent) o["background"] = QStringLiteral("transparent");
    return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

QImage parseResponse(const QByteArray& json, QUrl* imageUrl, QString* error) {
    QJsonParseError pe;
    const auto doc = QJsonDocument::fromJson(json, &pe);
    if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error) *error = QStringLiteral("Сервис вернул не JSON");
        return {};
    }
    const auto obj = doc.object();
    if (obj.contains("error")) {
        const auto e = obj.value("error");
        QString msg = e.isObject() ? e.toObject().value("message").toString() : e.toString();
        if (error) *error = msg.isEmpty() ? QStringLiteral("Сервис вернул ошибку") : msg;
        return {};
    }
    const auto data = obj.value("data").toArray();
    if (data.isEmpty() || !data.at(0).isObject()) {
        if (error) *error = QStringLiteral("В ответе нет изображения");
        return {};
    }
    const auto item = data.at(0).toObject();
    const QString b64 = item.value("b64_json").toString();
    if (!b64.isEmpty()) {
        QImage img;
        if (img.loadFromData(QByteArray::fromBase64(b64.toLatin1()))) return img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        if (error) *error = QStringLiteral("Не удалось прочитать изображение из ответа");
        return {};
    }
    const QUrl url(item.value("url").toString());
    if (url.isValid() && !url.isEmpty()) { if (imageUrl) *imageUrl = url; return {}; }
    if (error) *error = QStringLiteral("В ответе нет изображения");
    return {};
}

ImageGenerator::ImageGenerator(QObject* parent) : QObject(parent), nam_(new QNetworkAccessManager(this)) {}

void ImageGenerator::fail(const QString& e) {
    if (done_) return;
    done_ = true;
    emit finished(QImage(), e);
}

void ImageGenerator::cancel() {
    if (reply_) { reply_->abort(); }
}

void ImageGenerator::generate(const GenSettings& s, const QString& prompt) {
    done_ = false;
    QString why;
    if (prompt.trimmed().isEmpty()) { fail(QStringLiteral("Опишите, что нужно нарисовать")); return; }
    if (s.apiKey.trimmed().isEmpty()) { fail(QStringLiteral("Не указан ключ API")); return; }
    const QUrl url = generationUrl(s);
    if (!isAllowedBaseUrl(url, &why)) { fail(why); return; }

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setRawHeader("Authorization", "Bearer " + s.apiKey.trimmed().toUtf8());
    req.setTransferTimeout(s.timeoutSec * 1000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    reply_ = nam_->post(req, buildRequestBody(s, prompt));
    const int timeout = s.timeoutSec;
    connect(reply_, &QNetworkReply::finished, this, [this, timeout] {
        QNetworkReply* r = reply_;
        reply_ = nullptr;
        r->deleteLater();
        const QByteArray body = r->readAll();
        QUrl imgUrl; QString err;
        const QImage img = parseResponse(body, &imgUrl, &err);
        if (!img.isNull()) { if (!done_) { done_ = true; emit finished(img, {}); } return; }
        if (imgUrl.isValid() && !imgUrl.isEmpty() && err.isEmpty()) {
            QString why2;
            if (!isAllowedBaseUrl(imgUrl, &why2)) { fail(why2); return; }
            QNetworkRequest dr(imgUrl);  // ключ на чужой адрес не отправляем
            dr.setTransferTimeout(timeout * 1000);
            reply_ = nam_->get(dr);
            connect(reply_, &QNetworkReply::finished, this, [this] {
                QNetworkReply* rr = reply_; reply_ = nullptr; rr->deleteLater();
                QImage im; im.loadFromData(rr->readAll());
                if (im.isNull()) fail(rr->error() != QNetworkReply::NoError ? rr->errorString() : QStringLiteral("Не удалось скачать изображение"));
                else if (!done_) { done_ = true; emit finished(im.convertToFormat(QImage::Format_ARGB32_Premultiplied), {}); }
            });
            return;
        }
        if (err.isEmpty() || r->error() == QNetworkReply::OperationCanceledError) {
            err = r->error() == QNetworkReply::OperationCanceledError ? QStringLiteral("Отменено")
                  : (r->error() != QNetworkReply::NoError ? r->errorString() : QStringLiteral("Пустой ответ"));
        } else if (r->error() == QNetworkReply::AuthenticationRequiredError) {
            err = QStringLiteral("Ключ не принят сервисом: ") + err;
        }
        fail(err);
    });
}

}  // namespace nexus::ai
