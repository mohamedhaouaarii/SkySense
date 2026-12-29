#pragma once
#include <QWidget>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

// Original vector panorama for the dashboard and the supplier workflow.
// The landscape is decorative and independent of the station measurements.
class SkyHeader final : public QWidget {
    QPixmap background;
    void drawScene(QPainter &p) const {
        const qreal w=width(), h=height();
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath mask; mask.addRoundedRect(QRectF(0,0,w,h),16,16);p.setClipPath(mask);
        QLinearGradient sky(0,0,0,h);
        sky.setColorAt(0,QColor("#164caa")); sky.setColorAt(.46,QColor("#51baff"));
        sky.setColorAt(.76,QColor("#ffcd99")); sky.setColorAt(1,QColor("#ffe1ac"));
        p.fillRect(rect(),sky);
        const qreal x=w-qMin(w*.24,h*2.05);
        const QPointF sun(x,h*.63);
        QRadialGradient glow(sun,h*1.75);
        glow.setColorAt(0,QColor("#fffad6"));glow.setColorAt(.21,QColor(255,211,155,175));
        glow.setColorAt(.62,QColor(255,189,150,48));glow.setColorAt(1,Qt::transparent);
        p.fillRect(rect(),glow);
        p.setPen(Qt::NoPen);p.setBrush(QColor("#fffde1"));p.drawEllipse(sun,h*.16,h*.16);
        for(int i=0;i<19;++i){
            qreal u=w-(i*117%610),v=h*(.12+(i*37%49)*.01);
            p.setBrush(QColor(239,249,255,20+i%4*10));
            p.drawEllipse(QPointF(u,v),qreal(12+i%5*8),.55+i%3*.36);
        }
        const qreal mast=w-.94*h;
        auto terrain=[=](qreal t,int layer) {
            qreal v=.53+layer*.118;
            v+=.092*qSin(t/h*3+layer*4)+.037*qCos(t/h*9+layer)+.018*qSin(t*.21+layer);
            v+=.009*qSin(t*.72)*qCos(t*.41+layer)+.005*qSin(t*2.8+layer);
            if(layer<2)v+=.21*qExp(-qPow((t-x)/(.76*h),2));
            if(layer==3)v-=.19*qExp(-qPow((t-mast)/(.78*h),2));
            return v*h;
        };
        const QColor ridges[]={"#669ad2","#417ebe","#1e5696","#0c326a"};
        for(int i=0;i<4;++i){
            QPainterPath m;m.moveTo(0,h);
            for(int t=0;t<=width();++t)m.lineTo(t,terrain(t,i));
            m.lineTo(w,h);m.closeSubpath();
            QLinearGradient g(0,h*.25,0,h);g.setColorAt(0,ridges[i]);g.setColorAt(1,ridges[i].lighter(118));
            p.fillPath(m,g);
            if(i>=2) for(int j=0;j<190;++j) {
                const qreal a=w-(j*43%630), b=terrain(a,i)+1, d=(2+j*7%8)*h/140.;
                QPainterPath tree;tree.moveTo(a-1.7,b);tree.lineTo(a,b-d);tree.lineTo(a+1.7,b);
                p.fillPath(tree,ridges[i]);
            }
        }
        p.save();p.translate(mast,h*.16);p.scale(h/144.,h/144.);
        const QColor steel("#092754");
        p.setPen(QPen(steel,2,Qt::SolidLine,Qt::RoundCap));p.setBrush(steel);
        p.drawLine(0,3,0,126);p.drawLine(0,29,-14,122);p.drawLine(0,29,14,122);
        p.drawLine(-22,26,22,26);p.drawRect(QRectF(-25,20,7,6));
        p.drawEllipse(QPointF(20,18),3,3);p.drawLine(20,18,20,26);
        p.drawLine(-11,6,10,6);p.drawEllipse(QPointF(-11,6),3,1.7);
        p.drawEllipse(QPointF(11,6),3,1.7);p.drawLine(0,0,0,24);
        p.setPen(QPen(steel,1.1));
        for(int i=0;i<6;++i){
            int y=32+i*14;p.drawLine(-i*2,y,i*2+2,y+14);p.drawLine(i*2,y,-i*2-2,y+14);
        }
        p.drawLine(0,43,-38,124);p.drawLine(0,43,38,124);
        p.setPen(QPen(QColor("#d7fbff"),1.5));p.setBrush(Qt::NoBrush);
        for(int r:{20,26,32})p.drawArc(QRectF(-r,6-r,2*r,2*r),-24*16,48*16);
        p.restore();
        QLinearGradient shade(0,0,w,0);
        shade.setColorAt(0,QColor("#0b2048"));shade.setColorAt(.28,QColor("#103575"));
        shade.setColorAt(.48,QColor(14,56,123,212));shade.setColorAt(.73,Qt::transparent);
        p.fillRect(rect(),shade);
    }
public:
    explicit SkyHeader(int heightHint=134) { setMinimumHeight(heightHint);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Minimum); }
protected:
    void paintEvent(QPaintEvent *) override {
        const qreal dpi=devicePixelRatioF();
        if(background.size()!=size()*dpi || background.devicePixelRatio()!=dpi) {
            background=QPixmap(size()*dpi);background.setDevicePixelRatio(dpi);
            background.fill(Qt::transparent);QPainter renderer(&background);drawScene(renderer);
        }
        QPainter p(this);p.drawPixmap(0,0,background);
    }
};
