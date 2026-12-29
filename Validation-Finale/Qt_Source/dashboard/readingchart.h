#pragma once
#include "weatherdata.h"
#include "apptheme.h"
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWidget>
#include <optional>
#include <algorithm>

// A missing sample breaks the line. Equal spacing denotes individual samples,
// not elapsed time. In particular a measured zero is different from no pulse data.
class ReadingChart final : public QWidget {
    QVector<WeatherReading> data;
    int channel=0, cursor=-1;
    std::optional<double> sample(const WeatherReading &r) const {
        if(channel==0 && r.hasTemperature)return r.temperatureC;
        if(channel==1 && r.hasHumidity)return r.humidityPct;
        if(channel==2 && (r.rain=="OUI" || r.rain=="NON"))return r.rain=="OUI"?1.:0.;
        if(channel==3 && r.speedRpm>=0)return r.speedRpm;
        return std::nullopt;
    }
    QRectF plot() const {return {72,39,qreal(width()-92),qreal(height()-70)};}
    QString format(double value) const {
        if(channel==2)return value?"Wet":"Dry";
        return QString::number(value,'f',channel==1?0:1);
    }
    void mouseMoveEvent(QMouseEvent *event) override {
        if(data.isEmpty())return;
        const auto area=plot();
        cursor=qBound(0,qRound((event->position().x()-area.left())/area.width()*(data.size()-1)),int(data.size()-1));
        update();
    }
    void leaveEvent(QEvent *e) override {cursor=-1;update();QWidget::leaveEvent(e);}
public:
    ReadingChart(){
        setMinimumHeight(185);setMouseTracking(true);
        setAccessibleName("Measurement history, oldest sample first");
    }
    void select(int index){channel=index;cursor=-1;update();}
    void setReadings(const QVector<WeatherReading> &rows){
        data=rows;std::reverse(data.begin(),data.end());if(cursor>=data.size())cursor=-1;update();
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        const auto area=plot();
        const QColor ink=AppTheme::dark()?"#e3eeff":"#142d51";
        const QColor muted=AppTheme::dark()?"#a9bdd7":"#526981";
        const QColor grid=AppTheme::dark()?"#30445d":"#dfebf6";
        static const QColor colors[]={"#2871ee","#008ca9","#6854df","#008c72"};
        const QColor color=AppTheme::dark()?colors[channel].lighter(145):colors[channel];
        auto draw=[&](QRectF r,QString value,QColor tint,Qt::Alignment align,bool bold=false){
            QFont f("Segoe UI");f.setPixelSize(bold?13:11);f.setWeight(bold?QFont::DemiBold:QFont::Medium);
            p.setFont(f);p.setPen(tint);p.drawText(r,align|Qt::AlignVCenter,value);
        };
        static const QString names[]={"Temperature (°C)","Humidity (%)","Rain detection","Speed (RPM)"};
        draw({0,0,200,22},names[channel],ink,Qt::AlignLeft,true);
        double lo=1e12,hi=-1e12;int n=0;
        for(const auto &r:data)if(auto v=sample(r)){lo=qMin(lo,*v);hi=qMax(hi,*v);++n;}
        if(!n){
            draw(area,"No valid readings for this measurement",muted,Qt::AlignCenter,true);return;
        }
        QString stats=QString("%1 of %2 valid").arg(n).arg(data.size());
        if(channel!=2)stats=QString("Min %1     Max %2     ·     ").arg(format(lo),format(hi))+stats;
        draw({190,0,qreal(width()-190),22},stats,muted,Qt::AlignRight);
        if(channel==2){lo=0;hi=1;}
        else {
            const double pad=qMax((hi-lo)*.12,channel==1?1.:.2);
            lo-=pad;hi+=pad;
            if(channel==1 || channel==3)lo=qMax(0.,lo);
            if(channel==1)hi=qMin(100.,hi);
        }
        const int lines=channel==2?1:2;
        for(int i=0;i<=lines;++i) {
            const qreal y=area.bottom()-area.height()*i/lines;
            p.setPen(QPen(grid,1,Qt::DashLine));p.drawLine(QPointF(area.left(),y),QPointF(area.right(),y));
            draw({0,y-10,62,20},format(lo+(hi-lo)*i/lines),muted,Qt::AlignRight);
        }
        auto xAt=[&](int i){return data.size()==1?area.center().x():area.left()+area.width()*i/(data.size()-1);};
        QLinearGradient fill(0,area.top(),0,area.bottom());
        auto tint=color;tint.setAlpha(63);fill.setColorAt(0,tint);tint.setAlpha(3);fill.setColorAt(1,tint);
        QPainterPath line;QVector<QPointF> points;
        auto finish=[&] {
            if(points.isEmpty())return;
            auto shape=line;shape.lineTo(points.last().x(),area.bottom());shape.lineTo(points.first().x(),area.bottom());
            p.fillPath(shape,fill);
            p.setPen(QPen(color,2.4,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));p.setBrush(Qt::NoBrush);p.drawPath(line);
            p.setPen(Qt::NoPen);p.setBrush(color);
            for(const auto &pt:points)p.drawEllipse(pt,2.7,2.7);
            points.clear();line=QPainterPath();
        };
        for(int i=0;i<data.size();++i){
            if(i && data[i-1].measuredAt.secsTo(data[i].measuredAt)>6)finish();
            auto v=sample(data[i]);
            if(!v){finish();continue;}
            const QPointF pt(xAt(i),area.bottom()-(*v-lo)/(hi-lo)*area.height());
            if(points.isEmpty())line.moveTo(pt);
            else {if(channel==2)line.lineTo(pt.x(),points.last().y());line.lineTo(pt);}
            points.append(pt);
        }
        finish();
        const int step=qMax(1,qCeil(qreal(data.size()-1)/qMax(1,qFloor(area.width()/105.))));
        const QString timeFormat=data.first().measuredAt.date()!=data.last().measuredAt.date()?"dd MMM HH:mm":"HH:mm:ss";
        for(int i=data.size()-1;i>=0;i-=step){
            const qreal x=qBound(0.,xAt(i)-48,width()-96.);
            draw({x,area.bottom()+9,96,20},data[i].measuredAt.toString(timeFormat),muted,Qt::AlignCenter);
        }
        if(cursor>=0){
            const auto &r=data[cursor];const auto v=sample(r);
            const qreal x=xAt(cursor);
            p.setPen(QPen(color,1.3,Qt::DashLine));p.drawLine(QPointF(x,area.top()),QPointF(x,area.bottom()));
            if(v){p.setPen(QPen(color,2.4));p.setBrush(Qt::white);p.drawEllipse(QPointF(x,area.bottom()-(*v-lo)/(hi-lo)*area.height()),4.5,4.5);}
            const QString text=r.measuredAt.toString("HH:mm:ss")+"     "+(v?format(*v):"No data");
            QRectF tip(x>area.center().x()?x-161:x+8,area.top()+5,153,28);
            p.setPen(Qt::NoPen);p.setBrush(QColor("#10294c"));p.drawRoundedRect(tip,7,7);
            draw(tip,text,Qt::white,Qt::AlignCenter,true);
        }
    }
};
