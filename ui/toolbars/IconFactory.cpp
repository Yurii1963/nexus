#include "ui/toolbars/IconFactory.h"

#include <QHash>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QtMath>
#include <functional>

namespace nexus::ui {

namespace {
using Draw = std::function<void(QPainter&, const QColor&, const QColor&)>;  // (painter, line, accent) в сетке 24x24

QPen linePen(const QColor& c, double w = 1.8) {
    QPen p(c, w);
    p.setCapStyle(Qt::RoundCap);
    p.setJoinStyle(Qt::RoundJoin);
    return p;
}
void setup(QPainter& p, const QColor& c) { p.setPen(linePen(c)); p.setBrush(Qt::NoBrush); }
void arrowHead(QPainter& p, QPointF tip, double ang, double len = 4) {
    const double a1 = ang + M_PI * 0.8, a2 = ang - M_PI * 0.8;
    p.drawLine(tip, tip + QPointF(std::cos(a1), std::sin(a1)) * len);
    p.drawLine(tip, tip + QPointF(std::cos(a2), std::sin(a2)) * len);
}
QPolygonF tri(QPointF a, QPointF b, QPointF c) { return QPolygonF({a, b, c}); }

const QHash<QString, Draw>& table() {
    static const QHash<QString, Draw> t = [] {
        QHash<QString, Draw> m;
        m["brush"] = [](QPainter& p, const QColor& c, const QColor& a) {
            setup(p, c); p.setPen(linePen(c, 3)); p.drawLine(QPointF(19, 5), QPointF(11, 13));
            p.setPen(Qt::NoPen); p.setBrush(a); QPainterPath b; b.moveTo(10, 12); b.cubicTo(6, 11, 4, 15, 4.5, 18);
            b.cubicTo(5, 20.5, 8, 20.5, 10.5, 18); b.cubicTo(12.5, 16, 12.5, 13.5, 10, 12); p.drawPath(b); };
        m["pencil"] = [](QPainter& p, const QColor& c, const QColor& a) {
            setup(p, c); p.drawPolygon(QPolygonF({{4, 20}, {5, 15}, {16, 4}, {20, 8}, {9, 19}}));
            p.drawLine(QPointF(14, 6), QPointF(18, 10)); p.setPen(Qt::NoPen); p.setBrush(a); p.drawPolygon(tri({4, 20}, {5.2, 15.5}, {8.5, 18.8})); };
        m["eraser"] = [](QPainter& p, const QColor& c, const QColor& a) {
            setup(p, c); p.save(); p.translate(12, 11); p.rotate(-45); p.drawRoundedRect(QRectF(-9, -4.5, 18, 9), 2, 2);
            p.drawLine(QPointF(-2, -4.5), QPointF(-2, 4.5)); p.setPen(Qt::NoPen); p.setBrush(a); p.drawRect(QRectF(-8.5, -4, 6, 8)); p.restore();
            p.setPen(linePen(c)); p.drawLine(QPointF(5, 21), QPointF(19, 21)); };
        m["fill"] = [](QPainter& p, const QColor& c, const QColor& a) {
            setup(p, c); p.save(); p.translate(11, 12); p.rotate(-25); p.drawRoundedRect(QRectF(-6, -4, 11, 11), 1.5, 1.5);
            p.drawArc(QRectF(-3, -9, 7, 8), 0, 180 * 16); p.restore();
            p.setPen(Qt::NoPen); p.setBrush(a); p.drawEllipse(QPointF(19.5, 16), 2, 2.4); p.drawPolygon(tri({19.5, 11.5}, {17.8, 14.5}, {21.2, 14.5})); };
        m["gradient"] = [](QPainter& p, const QColor& c, const QColor& a) {
            QLinearGradient g(4, 0, 20, 0); g.setColorAt(0, c.lighter(150)); g.setColorAt(1, a);
            p.setPen(Qt::NoPen); p.setBrush(g); p.drawRoundedRect(QRectF(4, 5, 16, 14), 2, 2);
            setup(p, c); p.drawRoundedRect(QRectF(4, 5, 16, 14), 2, 2); };
        m["eyedropper"] = [](QPainter& p, const QColor& c, const QColor& a) {
            setup(p, c); p.setPen(linePen(c, 3)); p.drawLine(QPointF(14, 10), QPointF(7, 17)); setup(p, c);
            p.drawEllipse(QPointF(17, 7), 3.6, 3.6); p.setPen(Qt::NoPen); p.setBrush(a); p.drawPolygon(tri({4, 20.5}, {5.5, 16.5}, {7.5, 18.5})); };
        m["line"] = [](QPainter& p, const QColor& c, const QColor& a) {
            setup(p, c); p.drawLine(QPointF(6, 18), QPointF(18, 6)); p.setPen(Qt::NoPen); p.setBrush(a);
            p.drawEllipse(QPointF(5, 19), 2.2, 2.2); p.drawEllipse(QPointF(19, 5), 2.2, 2.2); };
        m["rect"] = [](QPainter& p, const QColor& c, const QColor&) { setup(p, c); p.drawRoundedRect(QRectF(4.5, 6.5, 15, 11), 1.5, 1.5); };
        m["ellipse"] = [](QPainter& p, const QColor& c, const QColor&) { setup(p, c); p.drawEllipse(QPointF(12, 12), 8, 5.8); };
        m["selrect"] = [](QPainter& p, const QColor& c, const QColor&) {
            QPen pen = linePen(c, 1.6); pen.setStyle(Qt::DashLine); p.setPen(pen); p.setBrush(Qt::NoBrush); p.drawRect(QRectF(5, 5, 14, 14)); };
        m["sellasso"] = [](QPainter& p, const QColor& c, const QColor&) {
            QPen pen = linePen(c, 1.6); pen.setStyle(Qt::DashLine); p.setPen(pen); p.setBrush(Qt::NoBrush);
            QPainterPath b; b.moveTo(6, 8); b.cubicTo(10, 2, 20, 5, 19, 11); b.cubicTo(18, 17, 10, 14, 9, 19); b.cubicTo(5, 20, 3, 12, 6, 8); p.drawPath(b); };
        m["move"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); p.drawLine(QPointF(12, 3.5), QPointF(12, 20.5)); p.drawLine(QPointF(3.5, 12), QPointF(20.5, 12));
            arrowHead(p, {12, 3.5}, M_PI / 2 * 3, 3.6); arrowHead(p, {12, 20.5}, M_PI / 2, 3.6);
            arrowHead(p, {3.5, 12}, M_PI, 3.6); arrowHead(p, {20.5, 12}, 0, 3.6); };
        m["transform"] = [](QPainter& p, const QColor& c, const QColor& a) {
            setup(p, c); p.drawRect(QRectF(6, 6, 12, 12)); p.setPen(Qt::NoPen); p.setBrush(a);
            for (QPointF q : {QPointF(6, 6), {18, 6}, {6, 18}, {18, 18}, {12, 6}, {12, 18}, {6, 12}, {18, 12}}) p.drawRect(QRectF(q.x() - 2, q.y() - 2, 4, 4)); };
        m["plus"] = [](QPainter& p, const QColor& c, const QColor&) { setup(p, c); p.drawLine(QPointF(12, 5), QPointF(12, 19)); p.drawLine(QPointF(5, 12), QPointF(19, 12)); };
        m["minus"] = [](QPainter& p, const QColor& c, const QColor&) { setup(p, c); p.drawLine(QPointF(5, 12), QPointF(19, 12)); };
        m["trash"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); p.drawLine(QPointF(5, 7), QPointF(19, 7)); p.drawLine(QPointF(9.5, 7), QPointF(10.5, 4)); p.drawLine(QPointF(14.5, 7), QPointF(13.5, 4)); p.drawLine(QPointF(10.5, 4), QPointF(13.5, 4));
            p.drawPolygon(QPolygonF({{7, 7}, {8, 20}, {16, 20}, {17, 7}})); p.drawLine(QPointF(10.5, 10), QPointF(10.8, 17)); p.drawLine(QPointF(13.5, 10), QPointF(13.2, 17)); };
        m["copy"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); p.drawRoundedRect(QRectF(8.5, 8.5, 11, 11), 1.5, 1.5); p.drawLine(QPointF(15.5, 5.5), QPointF(6.5, 5.5)); p.drawLine(QPointF(5.5, 6.5), QPointF(5.5, 15.5));
            p.drawLine(QPointF(5.5, 6.5), QPointF(6.5, 5.5)); };
        m["up"] = [](QPainter& p, const QColor& c, const QColor&) { setup(p, c); p.drawLine(QPointF(12, 19), QPointF(12, 5)); arrowHead(p, {12, 5}, M_PI / 2 * 3, 5); };
        m["down"] = [](QPainter& p, const QColor& c, const QColor&) { setup(p, c); p.drawLine(QPointF(12, 5), QPointF(12, 19)); arrowHead(p, {12, 19}, M_PI / 2, 5); };
        m["left"] = [](QPainter& p, const QColor& c, const QColor&) { setup(p, c); p.drawLine(QPointF(19, 12), QPointF(5, 12)); arrowHead(p, {5, 12}, M_PI, 5); };
        m["right"] = [](QPainter& p, const QColor& c, const QColor&) { setup(p, c); p.drawLine(QPointF(5, 12), QPointF(19, 12)); arrowHead(p, {19, 12}, 0, 5); };
        m["eye"] = [](QPainter& p, const QColor& c, const QColor& a) {
            setup(p, c); QPainterPath e; e.moveTo(2.5, 12); e.quadTo(12, 3, 21.5, 12); e.quadTo(12, 21, 2.5, 12); p.drawPath(e);
            p.setPen(Qt::NoPen); p.setBrush(a); p.drawEllipse(QPointF(12, 12), 3, 3); };
        m["eyeoff"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); QPainterPath e; e.moveTo(2.5, 12); e.quadTo(12, 3, 21.5, 12); e.quadTo(12, 21, 2.5, 12); p.drawPath(e); p.drawLine(QPointF(4, 20), QPointF(20, 4)); };
        m["lock"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); p.drawRoundedRect(QRectF(6, 11, 12, 9), 1.5, 1.5); p.drawArc(QRectF(8, 4, 8, 10), 0, 180 * 16); p.drawLine(QPointF(8, 9), QPointF(8, 11)); p.drawLine(QPointF(16, 9), QPointF(16, 11)); };
        m["unlock"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); p.drawRoundedRect(QRectF(6, 11, 12, 9), 1.5, 1.5); p.drawArc(QRectF(8, 4, 8, 10), 0, 180 * 16); p.drawLine(QPointF(8, 9), QPointF(8, 7.5)); p.drawLine(QPointF(16, 9), QPointF(16, 11)); p.drawLine(QPointF(8, 7.5), QPointF(8.2, 7)); };
        m["play"] = [](QPainter& p, const QColor& c, const QColor&) { p.setPen(Qt::NoPen); p.setBrush(c); p.drawPolygon(tri({7, 4.5}, {7, 19.5}, {19, 12})); };
        m["pause"] = [](QPainter& p, const QColor& c, const QColor&) { p.setPen(Qt::NoPen); p.setBrush(c); p.drawRoundedRect(QRectF(6.5, 5, 4, 14), 1, 1); p.drawRoundedRect(QRectF(13.5, 5, 4, 14), 1, 1); };
        m["stop"] = [](QPainter& p, const QColor& c, const QColor&) { p.setPen(Qt::NoPen); p.setBrush(c); p.drawRoundedRect(QRectF(6, 6, 12, 12), 1.5, 1.5); };
        m["next"] = [](QPainter& p, const QColor& c, const QColor&) { p.setPen(Qt::NoPen); p.setBrush(c); p.drawPolygon(tri({6, 5}, {6, 19}, {16, 12})); p.drawRect(QRectF(16.5, 5, 2.5, 14)); };
        m["prev"] = [](QPainter& p, const QColor& c, const QColor&) { p.setPen(Qt::NoPen); p.setBrush(c); p.drawPolygon(tri({18, 5}, {18, 19}, {8, 12})); p.drawRect(QRectF(5, 5, 2.5, 14)); };
        m["last"] = [](QPainter& p, const QColor& c, const QColor&) { p.setPen(Qt::NoPen); p.setBrush(c); p.drawPolygon(tri({4, 5}, {4, 19}, {12, 12})); p.drawPolygon(tri({11, 5}, {11, 19}, {19, 12})); p.drawRect(QRectF(19, 5, 2, 14)); };
        m["first"] = [](QPainter& p, const QColor& c, const QColor&) { p.setPen(Qt::NoPen); p.setBrush(c); p.drawPolygon(tri({20, 5}, {20, 19}, {12, 12})); p.drawPolygon(tri({13, 5}, {13, 19}, {5, 12})); p.drawRect(QRectF(3, 5, 2, 14)); };
        m["loop"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); p.drawArc(QRectF(4.5, 4.5, 15, 15), 40 * 16, 270 * 16); arrowHead(p, {17.8, 7.2}, qDegreesToRadians(60.0) , 4.5); };
        m["onion"] = [](QPainter& p, const QColor& c, const QColor& a) {
            p.setPen(linePen(a)); p.setBrush(Qt::NoBrush); p.drawEllipse(QPointF(9.5, 12), 6, 6); setup(p, c); p.drawEllipse(QPointF(14.5, 12), 6, 6); };
        m["new"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); p.drawPolyline(QPolygonF({{14, 3.5}, {6, 3.5}, {6, 20.5}, {18, 20.5}, {18, 8}, {14, 3.5}, {14, 8}, {18, 8}})); };
        m["open"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); p.drawPolyline(QPolygonF({{3.5, 7}, {3.5, 19}, {18, 19}, {21, 10}, {7, 10}, {3.5, 19}})); p.drawPolyline(QPolygonF({{3.5, 7}, {3.5, 5}, {9, 5}, {11, 7}, {18, 7}, {18, 10}})); };
        m["save"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); p.drawPolygon(QPolygonF({{4.5, 4.5}, {17, 4.5}, {19.5, 7}, {19.5, 19.5}, {4.5, 19.5}})); p.drawRect(QRectF(8, 4.5, 7, 5)); p.drawRect(QRectF(7.5, 13.5, 9, 6)); };
        m["export"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); p.drawPolyline(QPolygonF({{8, 9}, {5, 9}, {5, 20}, {19, 20}, {19, 9}, {16, 9}})); p.drawLine(QPointF(12, 14), QPointF(12, 3.5)); arrowHead(p, {12, 3.5}, M_PI / 2 * 3, 4); };
        m["import"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); p.drawPolyline(QPolygonF({{8, 9}, {5, 9}, {5, 20}, {19, 20}, {19, 9}, {16, 9}})); p.drawLine(QPointF(12, 3.5), QPointF(12, 14)); arrowHead(p, {12, 14}, M_PI / 2, 4); };
        m["undo"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); QPainterPath b; b.moveTo(7, 9); b.cubicTo(14, 4, 21, 9, 18, 17); p.drawPath(b); p.drawLine(QPointF(7, 9), QPointF(7.2, 4)); p.drawLine(QPointF(7, 9), QPointF(12, 9.5)); };
        m["redo"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); QPainterPath b; b.moveTo(17, 9); b.cubicTo(10, 4, 3, 9, 6, 17); p.drawPath(b); p.drawLine(QPointF(17, 9), QPointF(16.8, 4)); p.drawLine(QPointF(17, 9), QPointF(12, 9.5)); };
        m["zoomin"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); p.drawEllipse(QPointF(10.5, 10.5), 6, 6); p.drawLine(QPointF(15, 15), QPointF(20, 20)); p.drawLine(QPointF(7.5, 10.5), QPointF(13.5, 10.5)); p.drawLine(QPointF(10.5, 7.5), QPointF(10.5, 13.5)); };
        m["zoomout"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); p.drawEllipse(QPointF(10.5, 10.5), 6, 6); p.drawLine(QPointF(15, 15), QPointF(20, 20)); p.drawLine(QPointF(7.5, 10.5), QPointF(13.5, 10.5)); };
        m["fit"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); for (auto pts : {QPolygonF({{4, 9}, {4, 4}, {9, 4}}), QPolygonF({{15, 4}, {20, 4}, {20, 9}}), QPolygonF({{20, 15}, {20, 20}, {15, 20}}), QPolygonF({{9, 20}, {4, 20}, {4, 15}})}) p.drawPolyline(pts); p.drawRect(QRectF(9, 9, 6, 6)); };
        m["grid"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); p.setPen(linePen(c, 1.5)); p.drawRect(QRectF(4.5, 4.5, 15, 15)); p.drawLine(QPointF(9.5, 4.5), QPointF(9.5, 19.5)); p.drawLine(QPointF(14.5, 4.5), QPointF(14.5, 19.5));
            p.drawLine(QPointF(4.5, 9.5), QPointF(19.5, 9.5)); p.drawLine(QPointF(4.5, 14.5), QPointF(19.5, 14.5)); };
        m["layers"] = [](QPainter& p, const QColor& c, const QColor& a) {
            setup(p, c); p.drawPolygon(QPolygonF({{12, 4}, {21, 9}, {12, 14}, {3, 9}})); p.setPen(linePen(a)); p.drawPolyline(QPolygonF({{3, 13}, {12, 18}, {21, 13}})); };
        m["filter"] = [](QPainter& p, const QColor& c, const QColor& a) {
            setup(p, c); for (double y : {6.0, 12.0, 18.0}) p.drawLine(QPointF(4, y), QPointF(20, y));
            p.setPen(Qt::NoPen); p.setBrush(a); p.drawEllipse(QPointF(8, 6), 2.4, 2.4); p.drawEllipse(QPointF(15, 12), 2.4, 2.4); p.drawEllipse(QPointF(10, 18), 2.4, 2.4); };
        m["sheet"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); p.drawRect(QRectF(4.5, 4.5, 15, 15)); p.drawLine(QPointF(12, 4.5), QPointF(12, 19.5)); p.drawLine(QPointF(4.5, 12), QPointF(19.5, 12)); };
        m["module"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); p.drawRect(QRectF(4.5, 8.5, 15, 11)); p.drawLine(QPointF(9, 8.5), QPointF(9, 4.5)); p.drawLine(QPointF(15, 8.5), QPointF(15, 4.5)); p.drawLine(QPointF(7, 4.5), QPointF(17, 4.5)); };
        m["rotate"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); p.drawArc(QRectF(4.5, 4.5, 15, 15), 100 * 16, 250 * 16); arrowHead(p, {7.8, 6.2}, qDegreesToRadians(-20.0), 4.5); };
        m["frameadd"] = [](QPainter& p, const QColor& c, const QColor& a) {
            setup(p, c); p.drawRoundedRect(QRectF(3.5, 6.5, 14, 11), 1.5, 1.5); p.setPen(linePen(a)); p.drawLine(QPointF(20, 4), QPointF(20, 10)); p.drawLine(QPointF(17, 7), QPointF(23, 7)); };
        m["paper"] = [](QPainter& p, const QColor& c, const QColor& a) {
            setup(p, c); p.drawPolyline(QPolygonF({{14, 3.5}, {5.5, 3.5}, {5.5, 20.5}, {18.5, 20.5}, {18.5, 8}})); p.drawPolyline(QPolygonF({{14, 3.5}, {14, 8}, {18.5, 8}}));
            p.setPen(linePen(a)); p.drawLine(QPointF(8.5, 12.5), QPointF(15.5, 12.5)); p.drawLine(QPointF(8.5, 16), QPointF(13, 16)); };
        m["folder"] = [](QPainter& p, const QColor& c, const QColor& a) {
            setup(p, c); p.drawPolyline(QPolygonF({{3.5, 18.5}, {3.5, 6.5}, {9, 6.5}, {11, 8.5}, {20.5, 8.5}, {20.5, 18.5}, {3.5, 18.5}}));
            p.setPen(linePen(a)); p.drawLine(QPointF(3.5, 11.5), QPointF(20.5, 11.5)); };
        m["mask"] = [](QPainter& p, const QColor& c, const QColor& a) {
            setup(p, c); p.drawRect(QRectF(4.5, 4.5, 15, 15)); p.setPen(Qt::NoPen); p.setBrush(a); p.drawEllipse(QPointF(12, 12), 4.2, 4.2); };
        m["key"] = [](QPainter& p, const QColor& c, const QColor& a) {
            setup(p, c); p.setPen(Qt::NoPen); p.setBrush(a); p.drawPolygon(QPolygonF({{12, 3.5}, {20.5, 12}, {12, 20.5}, {3.5, 12}}));
            p.setPen(linePen(c, 1.4)); p.setBrush(Qt::NoBrush); p.drawPolygon(QPolygonF({{12, 3.5}, {20.5, 12}, {12, 20.5}, {3.5, 12}})); };
        m["chevron_down"] = [](QPainter& p, const QColor& c, const QColor&) { setup(p, c); p.drawPolyline(QPolygonF({{7, 9.5}, {12, 14.5}, {17, 9.5}})); };
        m["chevron_right"] = [](QPainter& p, const QColor& c, const QColor&) { setup(p, c); p.drawPolyline(QPolygonF({{9.5, 7}, {14.5, 12}, {9.5, 17}})); };
        m["text"] = [](QPainter& p, const QColor& c, const QColor&) {
            setup(p, c); p.drawLine(QPointF(5, 6), QPointF(19, 6)); p.drawLine(QPointF(12, 6), QPointF(12, 19)); p.drawLine(QPointF(9, 19), QPointF(15, 19)); };
        m["film"] = [](QPainter& p, const QColor& c, const QColor& a) {
            setup(p, c); p.drawRoundedRect(QRectF(3.5, 5.5, 17, 13), 1.5, 1.5); p.setPen(linePen(a));
            for (double y : {9.0, 12.0, 15.0}) { p.drawLine(QPointF(6, y), QPointF(7.5, y)); p.drawLine(QPointF(16.5, y), QPointF(18, y)); } };
        m["app"] = [](QPainter& p, const QColor& c, const QColor& a) {
            p.setPen(Qt::NoPen); p.setBrush(a); p.drawRoundedRect(QRectF(2, 2, 20, 20), 5, 5); setup(p, Qt::white); p.setPen(linePen(Qt::white, 2.4));
            p.drawPolyline(QPolygonF({{8, 17}, {8, 7}, {16, 17}, {16, 7}})); (void)c; };
        return m;
    }();
    return t;
}
}  // namespace

QStringList iconNames() { return table().keys(); }

QIcon icon(const QString& name) {
    static QHash<QString, QIcon> cache;
    auto it = cache.constFind(name);
    if (it != cache.constEnd()) return *it;
    QIcon out;
    auto d = table().constFind(name);
    if (d == table().constEnd()) {
        qWarning("Неизвестная иконка: %s", qPrintable(name));
        cache.insert(name, out);
        return out;
    }
    const QColor line(0xd5, 0xd9, 0xe2), accent(0x4d, 0xa3, 0xff);
    for (int s : {16, 20, 24, 32, 48, 64}) {
        for (int mode = 0; mode < 3; ++mode) {
            QPixmap pm(s * 2, s * 2);
            pm.fill(Qt::transparent);
            QPainter p(&pm);
            p.setRenderHint(QPainter::Antialiasing, true);
            p.scale(s * 2 / 24.0, s * 2 / 24.0);
            QColor l = line, a = accent;
            if (mode == 1) { l = QColor(0x6c, 0x71, 0x7c); a = QColor(0x55, 0x59, 0x63); }          // disabled
            if (mode == 2) { l = QColor(0xff, 0xff, 0xff); a = QColor(0x9a, 0xd0, 0xff); }          // active/selected
            (*d)(p, l, a);
            p.end();
            pm.setDevicePixelRatio(2);
            out.addPixmap(pm, mode == 1 ? QIcon::Disabled : (mode == 2 ? QIcon::Active : QIcon::Normal));
            if (mode == 2) out.addPixmap(pm, QIcon::Normal, QIcon::On);
        }
    }
    cache.insert(name, out);
    return out;
}

}  // namespace nexus::ui
