#include <QtTest>
#include <QBuffer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QTcpServer>
#include <QTcpSocket>
#include "modules/ai/AiAssist.h"
#include "modules/ai/ImageGen.h"

using namespace nexus;

static QByteArray pngBase64(QColor c) {
    QImage im(8, 8, QImage::Format_ARGB32); im.fill(c);
    QByteArray b; QBuffer buf(&b); buf.open(QIODevice::WriteOnly); im.save(&buf, "PNG");
    return b.toBase64();
}

static QByteArray okJson(QColor c) { return "{\"data\":[{\"b64_json\":\"" + pngBase64(c) + "\"}]}"; }

// Мини-сервер: читает запрос, отвечает заданным телом. Запоминает заголовки и тело запроса.
struct MockServer : QTcpServer {
    QByteArray reply, request; int status = 200;
    MockServer() {
        connect(this, &QTcpServer::newConnection, this, [this] {
            auto* s = nextPendingConnection();
            connect(s, &QTcpSocket::readyRead, s, [this, s] {
                request += s->readAll();
                const int he = request.indexOf("\r\n\r\n");
                if (he < 0) return;
                const int cl = QString::fromLatin1(request.left(he)).section("ontent-Length:", 1).section("\r\n", 0, 0).trimmed().toInt();
                if (request.size() < he + 4 + cl) return;
                s->write(QByteArray("HTTP/1.1 ") + QByteArray::number(status) + " X\r\nContent-Type: application/json\r\nContent-Length: " +
                         QByteArray::number(reply.size()) + "\r\nConnection: close\r\n\r\n" + reply);
                s->disconnectFromHost();
            });
        });
        listen(QHostAddress::LocalHost, 0);
    }
};

class TstAi : public QObject {
    Q_OBJECT
private slots:
    void removeBackgroundKeepsInnerWhite() {
        QImage im(40, 40, QImage::Format_ARGB32); im.fill(Qt::white);
        QPainter p(&im);
        p.fillRect(QRect(8, 8, 24, 24), QColor(30, 30, 160));
        p.fillRect(QRect(16, 16, 8, 8), Qt::white);   // «глаз» внутри — не фон
        p.end();
        const QImage r = ai::removeBackground(im, 20, 0);
        QCOMPARE(qAlpha(r.pixel(2, 2)), 0);
        QCOMPARE(qAlpha(r.pixel(10, 10)), 255);
        QCOMPARE(qAlpha(r.pixel(20, 20)), 255);       // белое внутри осталось
    }
    void removeBackgroundWorksOnColoredBackground() {
        QImage im(30, 30, QImage::Format_ARGB32); im.fill(QColor(20, 200, 60));
        QPainter p(&im); p.fillRect(QRect(10, 10, 10, 10), Qt::red); p.end();
        const QImage r = ai::removeBackground(im, 15, 1);
        QCOMPARE(qAlpha(r.pixel(1, 1)), 0);
        QVERIFY(qAlpha(r.pixel(15, 15)) > 250);
    }
    void cleanLineArtMakesUniformLines() {
        QImage im(60, 60, QImage::Format_ARGB32); im.fill(QColor(235, 232, 225));  // сероватая «бумага»
        QPainter p(&im); p.setPen(QPen(QColor(70, 70, 80), 3)); p.drawRect(10, 10, 40, 40); p.end();
        im.setPixelColor(3, 3, QColor(120, 120, 120));                              // одиночная пылинка
        const QImage r = ai::cleanLineArt(im, QColor(10, 20, 30), -1, 6);
        QVERIFY(qAlpha(r.pixel(30, 11)) > 200);          // линия есть
        QCOMPARE(qAlpha(r.pixel(30, 30)), 0);             // фон прозрачный
        QCOMPARE(qAlpha(r.pixel(3, 3)), 0);               // пылинка убрана
    }
    void colorizeFillsClosedAreasOnly() {
        QImage im(60, 60, QImage::Format_ARGB32); im.fill(Qt::transparent);
        QPainter p(&im); p.setPen(QPen(Qt::black, 2)); p.setBrush(Qt::NoBrush); p.drawRect(10, 10, 30, 30); p.end();
        const QImage r = ai::colorizeLineArt(im, {qRgb(255, 0, 0)}, 2);
        QCOMPARE(qAlpha(r.pixel(25, 25)), 255);
        QCOMPARE(qRed(r.pixel(25, 25)), 255);
        QCOMPARE(qAlpha(r.pixel(3, 3)), 0);               // снаружи — пусто
    }
    void colorizeClosesSmallGaps() {
        QImage im(60, 60, QImage::Format_ARGB32); im.fill(Qt::transparent);
        QPainter p(&im); p.setPen(QPen(Qt::black, 2));
        p.drawLine(10, 10, 40, 10); p.drawLine(10, 10, 10, 40); p.drawLine(40, 10, 40, 40);
        p.drawLine(10, 40, 24, 40); p.drawLine(27, 40, 40, 40);   // щель 2–3 px
        p.end();
        const QImage r = ai::colorizeLineArt(im, {qRgb(0, 200, 0)}, 4);
        QCOMPARE(qAlpha(r.pixel(25, 25)), 255);
        const QImage noClose = ai::colorizeLineArt(im, {qRgb(0, 200, 0)}, 0);
        QCOMPARE(qAlpha(noClose.pixel(25, 25)), 0);        // без закрытия щели область «вытекает»
    }
    void requestAndUrl() {
        ai::GenSettings s; s.baseUrl = "https://example.com/v1/"; s.model = "m"; s.size = 512; s.transparent = true;
        QCOMPARE(ai::generationUrl(s).toString(), QString("https://example.com/v1/images/generations"));
        const auto o = QJsonDocument::fromJson(ai::buildRequestBody(s, "кот")).object();
        QCOMPARE(o["prompt"].toString(), QString("кот"));
        QCOMPARE(o["size"].toString(), QString("512x512"));
        QCOMPARE(o["background"].toString(), QString("transparent"));
        QVERIFY(!o.contains("apiKey"));
    }
    void onlyHttpsExceptLocalhost() {
        QVERIFY(ai::isAllowedBaseUrl(QUrl("https://api.example.com/v1")));
        QVERIFY(ai::isAllowedBaseUrl(QUrl("http://localhost:8080/v1")));
        QVERIFY(!ai::isAllowedBaseUrl(QUrl("http://example.com/v1")));
        QVERIFY(!ai::isAllowedBaseUrl(QUrl("ftp://example.com")));
    }
    void parseResponses() {
        QString err; QUrl u;
        QImage im = ai::parseResponse(okJson(Qt::red), &u, &err);
        QVERIFY(!im.isNull()); QVERIFY(err.isEmpty());
        im = ai::parseResponse("{\"data\":[{\"url\":\"https://x.y/a.png\"}]}", &u, &err);
        QVERIFY(im.isNull()); QCOMPARE(u.toString(), QString("https://x.y/a.png"));
        im = ai::parseResponse("{\"error\":{\"message\":\"Billing limit\"}}", &u, &err);
        QCOMPARE(err, QString("Billing limit"));
        im = ai::parseResponse("<html>", &u, &err);
        QVERIFY(im.isNull()); QVERIFY(!err.isEmpty());
    }
    void generateAgainstLocalServer() {
        MockServer srv; srv.reply = okJson(QColor(10, 200, 30));
        ai::GenSettings s; s.baseUrl = QString("http://127.0.0.1:%1/v1").arg(srv.serverPort()); s.apiKey = "sk-test-123"; s.timeoutSec = 10;
        ai::ImageGenerator g; QSignalSpy spy(&g, &ai::ImageGenerator::finished);
        g.generate(s, "зелёный слайм");
        QVERIFY(spy.wait(8000));
        const QImage img = spy.at(0).at(0).value<QImage>();
        QVERIFY2(spy.at(0).at(1).toString().isEmpty(), qPrintable(spy.at(0).at(1).toString()));
        QCOMPARE(img.size(), QSize(8, 8));
        QVERIFY(srv.request.contains("POST /v1/images/generations"));
        QVERIFY(srv.request.contains("Bearer sk-test-123"));
        QVERIFY(srv.request.contains("слайм"));
    }
    void generateReportsServerErrors() {
        MockServer srv; srv.status = 401; srv.reply = "{\"error\":{\"message\":\"Incorrect API key\"}}";
        ai::GenSettings s; s.baseUrl = QString("http://127.0.0.1:%1/v1").arg(srv.serverPort()); s.apiKey = "bad";
        ai::ImageGenerator g; QSignalSpy spy(&g, &ai::ImageGenerator::finished);
        g.generate(s, "x");
        QVERIFY(spy.wait(8000));
        QVERIFY(spy.at(0).at(1).toString().contains("Incorrect API key"));
    }
    void generateRefusesBadInput() {
        ai::ImageGenerator g; QSignalSpy spy(&g, &ai::ImageGenerator::finished);
        ai::GenSettings s; s.apiKey = "k"; s.baseUrl = "http://evil.example/v1";
        g.generate(s, "x");
        QCOMPARE(spy.count(), 1); QVERIFY(spy.at(0).at(1).toString().contains("https"));
        g.generate(ai::GenSettings{}, "x");     // без ключа
        QCOMPARE(spy.count(), 2); QVERIFY(!spy.at(1).at(1).toString().isEmpty());
    }
};
QTEST_MAIN(TstAi)
#include "tst_ai.moc"
