#include "stationdisplay.h"
#include "stationlink.h"
#include "dashboardui.h"
#include "skyline.h"
#include "readingchart.h"
#include <QButtonGroup>
#include <QStackedWidget>
#include "dashboarddata.h"
#include "connection.h"
#include "apptheme.h"
#include "appsession.h"
#include "weatherdata.h"
#include <QElapsedTimer>
#include <QSettings>
#include "sensorhealth.h"
#include "monitoring.h"
#include <QAbstractButton>
#include <QByteArray>
#include <QComboBox>
#include <QDateTime>
#include <QAbstractItemView>
#include <QHash>
#include <QHeaderView>
#include <QGridLayout>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QScrollArea>
#include <QShowEvent>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTime>
#include <QTimer>
#include <QApplication>
#include <QVariantAnimation>
#include <QVBoxLayout>
#include <QtMath>

// Equipment, live measurements and authorized operational summaries.
namespace {
QColor ink() { return QColor(AppTheme::dark() ? "#edf4ff" : "#142942"); }
QColor muted() { return QColor(AppTheme::dark() ? "#9eb3cb" : "#62778c"); }
QColor edge() { return QColor(AppTheme::dark() ? "#2b405a" : "#e0e8f1"); }
QColor surface() { return QColor(AppTheme::dark() ? "#18283d" : "#ffffff"); }
const QColor cyan("#0ca3b4"), blue("#2169ed"), green("#0aaf87"), amber("#e89023"), red("#e75169"), violet("#8063ef");
// Meme couleur par type que la gestion Equipement.
QColor typeTint(const QString &type)
{
    static const QStringList types{"Weather Station","Anemometer","Rain Gauge","Pyranometer","Barometer","Sky Camera"};
    static const QStringList palette{"#2f6fe0","#0ea5a4","#0284c7","#f59e0b","#7c3aed","#db2777"};
    const int index=types.indexOf(type);
    return QColor(index>=0?palette[index]:QStringLiteral("#2f6fe0"));
}
void words(QPainter &p, QRectF r, const QString &s, int size, QColor color,
           int weight = QFont::Normal, int alignment = Qt::AlignLeft | Qt::AlignVCenter) {
    QFont font("Segoe UI"); font.setPixelSize(size); font.setWeight(QFont::Weight(weight));
    p.setFont(font); p.setPen(color);
    p.drawText(r, alignment, p.fontMetrics().elidedText(s, Qt::ElideRight, int(r.width())));
}
// 1 equipement, 2 horloge, 5 en ligne, 6 hors ligne, 7 maintenance
void drawIcon(QPainter &p, QPointF at, int kind, QColor color) {
    p.save(); p.translate(at); p.setPen(QPen(color,1.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin)); p.setBrush(Qt::NoBrush);
    if(kind==1) {
        p.drawRoundedRect(QRectF(-8,-8,16,16),3,3); p.drawRect(QRectF(-3,-3,6,6));
        for(int a:{-5,0,5}) {p.drawLine(QPointF(a,-11),QPointF(a,-8));p.drawLine(QPointF(a,8),QPointF(a,11));}
    } else if(kind==2) {
        p.drawEllipse(QPointF(0,0),8,8);p.drawLine(QPointF(0,-5),QPointF(0,0));p.drawLine(QPointF(0,0),QPointF(4,3));
    } else if(kind==5 || kind==6) {
        p.drawArc(QRectF(-10,-7,20,20),40*16,100*16); p.drawArc(QRectF(-6,-3,12,12),40*16,100*16);
        p.setBrush(color); p.drawEllipse(QPointF(0,6),1.6,1.6); p.setBrush(Qt::NoBrush);
        if(kind==6) p.drawLine(QPointF(-8,-8),QPointF(8,8));
    } else {
        QPainterPath path; path.moveTo(4,-9); path.cubicTo(-2,-11,-4,-5,-1,-2); path.lineTo(-8,5); path.lineTo(-5,8);
        path.lineTo(2,1); path.cubicTo(7,4,11,-2,9,-6); path.lineTo(5,-2); path.lineTo(2,-5); path.closeSubpath(); p.drawPath(path);
    }
    p.restore();
}
class Panel : public QWidget {
public:
    explicit Panel(QWidget *parent=nullptr):QWidget(parent) { setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Minimum); }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        p.setPen(edge());p.setBrush(surface());p.drawRoundedRect(rect().adjusted(1,1,-1,-1),18,18);
    }
};
// Pastille ronde teintee avec une icone (meme style que les cartes Equipement).
class IconChip final : public QWidget {
    int kind; QColor color;
public:
    IconChip(int symbol,QColor tint):kind(symbol),color(tint) { setFixedSize(40,40); setAttribute(Qt::WA_TransparentForMouseEvents); }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        QColor fill=color; fill.setAlpha(AppTheme::dark()?52:30); QColor ring=color; ring.setAlpha(AppTheme::dark()?120:80);
        p.setPen(QPen(ring,1.4)); p.setBrush(fill); p.drawEllipse(QRectF(rect()).adjusted(1.5,1.5,-1.5,-1.5));
        drawIcon(p,QPointF(width()/2.,height()/2.),kind,AppTheme::dark()?color.lighter(140):color.darker(108));
    }
};
// Pastille de statut d'un equipement.
class StatusPill final : public QWidget {
    QString text; QColor tone;
public:
    StatusPill(QString value,QColor color):text(std::move(value)),tone(color) {
        setFixedSize(112,28);setAttribute(Qt::WA_TransparentForMouseEvents);setAccessibleName(text);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        const QColor shown=AppTheme::dark()?tone.lighter(135):tone.darker(118);
        QColor fill=tone;fill.setAlpha(AppTheme::dark()?34:24);QColor border=tone;border.setAlpha(110);
        p.setBrush(fill);p.setPen(border);p.drawRoundedRect(rect().adjusted(1,1,-1,-1),13,13);
        p.setPen(Qt::NoPen);p.setBrush(tone);p.drawEllipse(QPointF(15,height()/2.),3.5,3.5);
        words(p,{24,0,qreal(width()-30),qreal(height())},text,11,shown,QFont::DemiBold,Qt::AlignCenter);
    }
};
// Jauge horizontale avec pourcentage.
class ShareBar final : public QWidget {
    QColor color; qreal ratio=-1;
public:
    explicit ShareBar(QColor tint):color(tint) { setFixedHeight(16); setMinimumWidth(160); }
    void setRatio(qreal value) { ratio=value; update(); }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        const QRectF track(0,5,width()-48,7);
        QColor rail=color; rail.setAlpha(AppTheme::dark()?55:38);
        p.setPen(Qt::NoPen); p.setBrush(rail); p.drawRoundedRect(track,3.5,3.5);
        if(ratio<0) return;
        if(ratio>0) {
            QLinearGradient fill(track.topLeft(),track.topRight()); fill.setColorAt(0,color.lighter(125)); fill.setColorAt(1,color);
            p.setBrush(fill); p.drawRoundedRect(QRectF(track.x(),track.y(),qMax(7.0,track.width()*ratio),track.height()),3.5,3.5);
        }
        words(p,{qreal(width()-44),0,44,16},QString("%1%").arg(qRound(ratio*100)),11,AppTheme::dark()?color.lighter(140):color.darker(115),QFont::DemiBold,Qt::AlignRight|Qt::AlignVCenter);
    }
};
// Status totals and proportions use the same snapshot as both charts.
class Metric final : public QAbstractButton {
public:
    QString title,number="—",note;
    QColor accent; int kind; qreal ratio=-1;
    Metric(QString name,QColor tint,int symbol):title(name),accent(tint),kind(symbol) {
        setFixedHeight(116);setMinimumWidth(155);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        setCursor(Qt::PointingHandCursor);setFocusPolicy(Qt::StrongFocus);setAccessibleName("Open equipment: "+title);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        const qreal w=width();
        const auto shade=AppTheme::dark()?accent.lighter(145):accent.darker(118);
        p.setPen(QPen(underMouse()||hasFocus()?accent:edge(),hasFocus()?2:1));p.setBrush(surface());
        p.drawRoundedRect(rect().adjusted(1,1,-1,-1),15,15);
        QColor wash=accent;wash.setAlpha(AppTheme::dark()?50:24);
        p.setPen(Qt::NoPen);p.setBrush(wash);p.drawRoundedRect(QRectF(15,13,30,30),9,9);
        p.save();p.translate(30,28);p.scale(.79,.79);drawIcon(p,{0,0},kind,shade);p.restore();
        words(p,{54,15,w-62,25},title,13,ink(),QFont::DemiBold);
        words(p,{16,46,w-82,38},number,30,ink(),QFont::Bold);
        words(p,{16,84,w-24,20},note,12,muted());
        if(ratio>=0){
            const QRectF circle(w-62,43,43,43);
            p.setPen(QPen(wash,4.5));p.setBrush(Qt::NoBrush);p.drawEllipse(circle);
            p.setPen(QPen(accent,4.5,Qt::SolidLine,Qt::RoundCap));
            if(ratio>0)p.drawArc(circle,90*16,-qRound(360*16*ratio));
            words(p,circle,QString("%1%").arg(qRound(ratio*100)),11,shade,QFont::DemiBold,Qt::AlignCenter);
        }else if(kind==1) {
            p.setPen(QPen(shade,1.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
            p.drawLine(QPointF(w-41,71),QPointF(w-26,56));p.drawLine(QPointF(w-39,56),QPointF(w-26,56));
            p.drawLine(QPointF(w-26,56),QPointF(w-26,69));
        }
    }
    void enterEvent(QEnterEvent *e) override {QAbstractButton::enterEvent(e);update();}
    void leaveEvent(QEvent *e) override {QAbstractButton::leaveEvent(e);update();}
};
class OperationCard final : public QAbstractButton {
    QStringList lines;
    QColor accent;
public:
    const QString module;
    explicit OperationCard(const QString &name):module(name){
        setFixedHeight(136);setMinimumWidth(155);
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        setCursor(Qt::PointingHandCursor);setFocusPolicy(Qt::StrongFocus);
        setAccessibleName("Open "+module);
    }
    void display(const OperationSummary &item){
        lines.clear();
        accent=muted();
        if(!item.loaded)lines<<"Data unavailable";
        else if(!item.total)lines<<"No records";
        else {
            lines<<QString::number(item.primary)+" "+item.primaryLabel
                 <<QString("%1 %2 / %3 total").arg(item.secondary).arg(item.secondaryLabel).arg(item.total)
                 <<item.detail;
            const QColor tint=item.primary?(module=="Staff"?amber:red):green;
            accent=AppTheme::dark()?tint.lighter(145):tint.darker(155);
        }
        setAccessibleDescription(lines.join(", "));
        setToolTip((module+" — "+lines.join(" · ")).toHtmlEscaped());
        update();
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        const qreal w=width();
        p.setPen(QPen(hasFocus()||underMouse()?blue:edge(),hasFocus()?2:1));
        p.setBrush(surface());p.drawRoundedRect(rect().adjusted(1,1,-1,-1),15,15);
        words(p,{15,9,w-46,24},module,15,ink(),QFont::DemiBold);
        words(p,{w-30,9,24,24},"→",17,muted());
        words(p,{15,38,w-26,25},lines.value(0),15,accent,QFont::DemiBold);
        words(p,{15,65,w-26,21},lines.value(1),12,muted());
        if(lines.size()>2){
            p.setPen(edge());p.drawLine(15,94,width()-15,94);
            words(p,{15,100,w-26,25},lines.last(),12,ink(),QFont::Medium);
        }
    }
};

class HealthChart final : public QWidget {
public:
    DashboardSnapshot snapshot; qreal progress=1;
    HealthChart(){setFixedHeight(191);setAccessibleName("Equipment by recorded status");}
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        const qreal w=width(),d=qMin(148.,w*.39);
        const QRectF ring(12,(height()-d)/2.,d,d);
        const int counts[]={snapshot.online,snapshot.offline,snapshot.servicing,snapshot.other};
        const QColor colors[]={green,red,amber,violet};
        const bool ready=snapshot.available && snapshot.monitored();
        p.setPen(QPen(edge(),15));p.drawEllipse(ring);
        qreal angle=90;
        if(ready)for(int i=0;i<4;++i) {
            if(!counts[i])continue;
            const qreal span=360.*counts[i]/snapshot.monitored()*progress;
            const qreal gap=counts[i]==snapshot.monitored()?0:qMin(3.,span*.18);
            p.setPen(QPen(colors[i],16,Qt::SolidLine,Qt::FlatCap));
            p.drawArc(ring,qRound((angle-gap/2)*16),-qRound((span-gap)*16));angle-=span;
        }
        const QString ratio=ready?QString::number(qRound(100.*snapshot.online/snapshot.monitored()))+"%":"—";
        words(p,{ring.x(),ring.center().y()-25,d,35},ratio,d<130?23:30,ink(),QFont::Bold,Qt::AlignCenter);
        words(p,{ring.x(),ring.center().y()+9,d,19},"online",12,muted(),QFont::Medium,Qt::AlignCenter);
        const QStringList labels{"Online","Offline","Maintenance","Other"};
        const qreal x=d+qMax(28.,w*.09);
        for(int i=0;i<4;++i) {
            const qreal y=32+i*42;
            p.setPen(Qt::NoPen);p.setBrush(colors[i]);p.drawRoundedRect(QRectF(x,y-5,10,10),3,3);
            words(p,{x+17,y-13,w-x-52,26},labels[i],12,ink(),QFont::Medium);
            words(p,{w-35,y-13,34,26},snapshot.available?QString::number(counts[i]):"—",14,ink(),QFont::Bold,Qt::AlignRight|Qt::AlignVCenter);
            if(i<3){p.setPen(edge());p.drawLine(QPointF(x,y+21),QPointF(w-1,y+21));}
        }
    }
};
class TypeChart final : public QWidget {
public:
    DashboardSnapshot snapshot; qreal progress=1;
    TypeChart(){setFixedHeight(191);setAccessibleName("Equipment count by type");}
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
        if(!snapshot.available||snapshot.types.isEmpty()) {
            drawIcon(p,{width()/2.,78},1,blue);
            words(p,{0,106,qreal(width()),26},snapshot.available?"No equipment registered yet":"Waiting for equipment data",13,muted(),QFont::Normal,Qt::AlignCenter);
            return;
        }
        const int shown=qMin(6,int(snapshot.types.size()));
        const int maximum=qMax(1,snapshot.types.first().count);
        const qreal step=qMin(42.,height()/qreal(shown)),w=width(),start=qMin(137.,w*.39);
        for(int i=0;i<shown;++i) {
            const auto &t=snapshot.types[i];const qreal y=(height()-shown*step)/2+(i+.5)*step;
            const QColor tint=typeTint(t.type);
            words(p,{0,y-12,start-8,24},t.type,12,ink(),QFont::Medium);
            words(p,{w-32,y-12,31,24},QString::number(t.count),13,ink(),QFont::Bold,Qt::AlignRight|Qt::AlignVCenter);
            const QRectF track(start,y-5,w-start-39,10);
            p.setBrush(edge());p.setPen(Qt::NoPen);p.drawRoundedRect(track,5,5);
            QLinearGradient g(track.topLeft(),track.topRight());g.setColorAt(0,tint);g.setColorAt(1,tint.lighter(124));
            p.setBrush(g);p.drawRoundedRect(QRectF(track.x(),track.y(),track.width()*t.count/maximum*progress,10),5,5);
        }
    }
};
QLabel *label(const QString &text,int size=13,bool bold=false) {
    auto *l=new QLabel(text);l->setTextFormat(Qt::PlainText);
    l->setStyleSheet(QString("background:transparent;color:#536c86;font-family:'Segoe UI';font-size:%1px;font-weight:%2;border:0;").arg(size).arg(bold?600:400));
    return l;
}
QLabel *title(const QString &text,int size) {
    auto *l=label(text,size,true);
    l->setStyleSheet(QString("background:transparent;color:#172f4d;font-family:'Segoe UI';font-size:%1px;font-weight:600;border:0;").arg(size));
    return l;
}
QPushButton *button(const QString &text) {
    auto *b=new QPushButton(text);b->setCursor(Qt::PointingHandCursor);b->setMinimumHeight(34);
    b->setStyleSheet("QPushButton{background:#edf5fd;color:#1a668c;border:1px solid #d8e7f2;border-radius:9px;padding:6px 14px;font-size:12px;font-weight:600;}QPushButton:hover{background:#d9eefb;border-color:#66accf;}QPushButton:focus{border:2px solid #287cbd;}");
    return b;
}

class WeatherPanel final : public Panel {
public:
    explicit WeatherPanel(QWidget *parent = nullptr)
        : Panel(parent), serial(new QSerialPort(this)) {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(20, 17, 20, 18);
        layout->setSpacing(11);

        auto *heading = new QHBoxLayout;
        auto *headingText = new QVBoxLayout;
        headingText->setSpacing(2);
        headingText->addWidget(title("Station readings", 18));
        headingText->addWidget(label("Select a reading to see its history.", 11));
        heading->addLayout(headingText, 1);
        lcdState->setWordWrap(true);
        lcdState->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
        lcdState->setStyleSheet("color:#24548c;background:#eaf3ff;font:600 12px 'Segoe UI';border-radius:7px;padding:6px 10px;");
        lcdState->setSizePolicy(QSizePolicy::Maximum,QSizePolicy::Preferred);
        heading->addWidget(lcdState);
        layout->addLayout(heading);

        auto *controls = new QHBoxLayout;
        controls->setSpacing(8);
        stationBox->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        stationBox->setMinimumWidth(164);
        stationBox->setMinimumHeight(35);
        stationBox->setAccessibleName("Station receiving measurements");
        portBox->setMinimumWidth(105);
        portBox->setMinimumHeight(35);
        portBox->setAccessibleName("Station connection port");
        styleCombo(stationBox);
        styleCombo(portBox);
        auto *reload = button("↻ Ports");
        reloadButton=reload;
        reload->setToolTip("Refresh available connection ports");
        connectButton->setText("Connect station");
        connectButton->setObjectName("weatherConnectButton");
        controls->addWidget(label("Station", 11, true));
        controls->addWidget(stationBox, 1);
        controls->addWidget(label("Port", 11, true));
        controls->addWidget(portBox);
        controls->addWidget(reload);
        controls->addWidget(connectButton);
        layout->addLayout(controls);

        connectButton->setCursor(Qt::PointingHandCursor);
        connectButton->setStyleSheet("QPushButton{background:#235adc;color:white;border:0;border-radius:8px;padding:10px 15px;font:600 12px 'Segoe UI';}QPushButton:hover,QPushButton:focus{background:#1747aa;}");
        auto *values = new QGridLayout;
        values->setSpacing(8);
        temperatureValue = valueTile(values, 0, "Temperature", "—", "#2871ee");
        humidityValue = valueTile(values, 1, "Humidity", "—", "#008ca9");
        rainValue = valueTile(values, 2, "Rain", "—", "#6854df");
        speedValue = valueTile(values, 3, "Speed", "—", "#008c72");
        layout->addLayout(values);
        auto *signalsPanel=new SensorHealth(this);
        signalsPanel->hide();
        layout->addWidget(signalsPanel);
        connect(stationBox,&QComboBox::currentTextChanged,signalsPanel,[signalsPanel](const QString &station){
            signalsPanel->setVisible(station.startsWith("Station Ariana · ",Qt::CaseInsensitive));
        });

        status->setWordWrap(true);
        status->setText("Select a station and its connection port to start monitoring.");
        layout->addWidget(status);

        history->setColumnCount(5);
        history->setHorizontalHeaderLabels({"Date and time", "Temp (°C)", "Humidity (%)", "Rain", "Speed (RPM)"});
        history->setEditTriggers(QAbstractItemView::NoEditTriggers);
        history->setSelectionBehavior(QAbstractItemView::SelectRows);
        history->setAlternatingRowColors(true);
        history->verticalHeader()->hide();
        history->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        history->horizontalHeader()->setSectionResizeMode(0,QHeaderView::ResizeToContents);
        history->horizontalHeader()->setMinimumSectionSize(104);
        history->verticalHeader()->setDefaultSectionSize(34);
        history->setMinimumHeight(205);
        history->setShowGrid(false);
        history->setStyleSheet("QTableWidget{background:#ffffff;alternate-background-color:#f4f8fe;border:1px solid #e0e8f1;border-radius:8px;color:#223f64;selection-background-color:#d8e9ff;selection-color:#153f74;font:12px 'Segoe UI';} QHeaderView::section{background:#edf4fc;color:#335779;border:0;padding:8px;font:600 12px 'Segoe UI';} QTableWidget::item{padding:5px;}");
        auto *views=new QHBoxLayout;
        views->addWidget(label("Reading history",14,true));views->addStretch();
        auto *switcher=new QButtonGroup(this);
        for(int i=0;i<2;++i){
            auto *choice=button(i?"Table":"Chart");
            choice->setCheckable(true);choice->setChecked(!i);
            choice->setStyleSheet("QPushButton{color:#35516e;border:1px solid #d7e3f3;background:white;font:600 12px 'Segoe UI';border-radius:8px;padding:4px 14px;}QPushButton:hover,QPushButton:focus{border-color:#2361d8;}QPushButton:checked{background:#184ec0;border-color:#184ec0;color:white;}");
            switcher->addButton(choice,i);views->addWidget(choice);
        }
        layout->addLayout(views);
        auto *stack=new QStackedWidget;stack->addWidget(chart);stack->addWidget(history);layout->addWidget(stack);
        connect(switcher,&QButtonGroup::idClicked,stack,&QStackedWidget::setCurrentIndex);
        connect(channels,&QButtonGroup::idClicked,this,[=](int i){
            chart->select(i);switcher->button(0)->setChecked(true);stack->setCurrentIndex(0);
        });

        connect(reload, &QPushButton::clicked, this, [this] { refreshPorts(); });
        connect(connectButton, &QPushButton::clicked, this, [this] { toggleConnection(); });
        connect(stationBox, qOverload<int>(&QComboBox::currentIndexChanged), this,
                [this] { loadHistory(); });
        connect(serial, &QSerialPort::readyRead, this, [this] {
            const auto bytes=serial->readAll();
            if(AppSession::active() && !linkLost) consumeBytes(bytes);
        });
        connect(serial, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError error) {
            if (error == QSerialPort::NoError || !serial->isOpen()) return;
            if(error==QSerialPort::ResourceError || error==QSerialPort::DeviceNotFoundError ||
               error==QSerialPort::ReadError) {
                linkLost=true;
                notifyUsbLoss();
                QTimer::singleShot(0,this,[this]{ if(linkLost) checkLink(); });
            }
            status->setText("Station connection error: " + serial->errorString());
        });
        refreshPorts();
        loadStations();
        QSettings usb(QCoreApplication::applicationDirPath()+"/weather-usb.ini",QSettings::IniFormat);
        usbId=usb.value("Weather/serial").toString().trimmed();
        const int idx=stationBox->findData(usb.value("Weather/station").toString());
        if(!usbId.isEmpty() && idx>=0) {
            stationBox->setCurrentIndex(idx);
            setRequested(true);
        }
        auto *watch=new QTimer(this);
        connect(watch,&QTimer::timeout,this,[this]{
            if(!serial->isOpen() || usbId.isEmpty() || linkLost) checkLink();
            lcdState->setText(lcd.tick());
        });
        watch->start(1000);
        // Some USB drivers remove the port without reporting a serial error.
        auto *presence=new QTimer(this);
        connect(presence,&QTimer::timeout,this,[this]{
            if(requested && serial->isOpen() && !usbId.isEmpty() && !linkLost) checkLink();
        });
        presence->start(250);
    }

    ~WeatherPanel() override {
        StationLink::disconnectSensor();
        QObject::disconnect(serial,nullptr,this,nullptr);
        if (serial->isOpen()) serial->close();
    }

    void reloadStations() { loadStations(); }
    void refreshMeasurements() { loadHistory(); }

private:
    StationDisplay lcd;
    QLabel *lcdState = label("Station display · Connecting…",11,true);
    QSerialPort *serial = nullptr;
    QPushButton *reloadButton=nullptr;
    QString usbId;
    bool stopped=false;
    bool requested=false,linkLost=false,silenceRetried=false;
    QElapsedTimer lastFrame;
    QComboBox *stationBox = new QComboBox;
    QComboBox *portBox = new QComboBox;
    QPushButton *connectButton = new QPushButton;
    QLabel *status = label("");
    QLabel *temperatureValue = nullptr;
    QLabel *humidityValue = nullptr;
    QLabel *rainValue = nullptr;
    QLabel *speedValue = nullptr;
    QTableWidget *history = new QTableWidget;
    ReadingChart *chart=new ReadingChart;
    QButtonGroup *channels=new QButtonGroup(this);
    QByteArray serialBuffer;
    WeatherData weatherData;

    static void styleCombo(QComboBox *combo) {
        combo->setStyleSheet("QComboBox{background:#edf5fd;border:1px solid #d8e7f2;border-radius:8px;padding:6px 28px 6px 12px;color:#245675;font-size:12px;} QComboBox::drop-down{border:0;width:22px;}QComboBox::down-arrow{image:url(:/assets/icons/chevron_down.svg);width:12px;height:12px;}");
    }

    QLabel *valueTile(QGridLayout *grid, int column, const QString &name,
                      const QString &initial, const QString &color) {
        auto *tile=new QPushButton;
        tile->setObjectName("measurement"+QString::number(column));
        tile->setCheckable(true);channels->addButton(tile,column);tile->setChecked(column==0);
        tile->setCursor(Qt::PointingHandCursor);tile->setMinimumHeight(78);
        tile->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        tile->setAccessibleName(name+" history");
        tile->setStyleSheet(QString("QPushButton{background:#f7faff;border:1px solid #dce5f0;border-radius:11px;} QPushButton:hover,QPushButton:focus{border-color:%1;} QPushButton:checked{background:#eef5ff;border:2px solid %1;}").arg(color));
        auto *v=new QVBoxLayout(tile);v->setContentsMargins(14,9,10,9);v->setSpacing(1);
        auto *caption=label(name,12,true);
        auto *number=title(initial,20);
        for(auto *l:{caption,number}){
            l->setAttribute(Qt::WA_TransparentForMouseEvents);
            l->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);v->addWidget(l);
        }
        caption->setStyleSheet(QString("background:transparent;color:%1;font:600 12px 'Segoe UI';").arg(QColor(color).darker(122).name()));
        grid->addWidget(tile, 0, column);
        grid->setColumnStretch(column, 1);
        return number;
    }

    void refreshPorts() {
        const QString selected = portBox->currentData().toString();
        portBox->clear();
        for (const auto &info : QSerialPortInfo::availablePorts()) {
            if(info.serialNumber()==StationDisplay::id()) continue;
            portBox->addItem(info.portName(), info.portName());
        }
        const int oldIndex = portBox->findData(selected);
        if (oldIndex >= 0) portBox->setCurrentIndex(oldIndex);
        if (portBox->count() == 0) portBox->addItem("No COM port found", QString());
    }

    void loadStations() {
        const QString previous = stationBox->currentData().toString();
        QVector<WeatherStation> stations;
        QString error;
        stationBox->clear();
        if (!weatherData.stations(&stations, &error)) {
            stationBox->addItem("Stations unavailable", QString());
            status->setText( "Could not load stations. " + error);
            return;
        }
        for (const auto &station : stations)
            stationBox->addItem(station.name + " · " + station.id, station.id);
        const int previousIndex = stationBox->findData(previous);
        if (previousIndex >= 0) stationBox->setCurrentIndex(previousIndex);
        if (stationBox->count() == 0) {
            stationBox->addItem("No station available", QString());
            status->setText("Register a station before connecting.");
        } else {
            loadHistory();
        }
    }

    QString selectedStation() const { return stationBox->currentData().toString(); }

    void showReading(const WeatherReading &reading) {
        temperatureValue->setText(reading.hasTemperature ? QString::number(reading.temperatureC, 'f', 1) + " °C" : "—");
        humidityValue->setText(reading.hasHumidity ? QString::number(reading.humidityPct, 'f', 0) + " %" : "—");
        rainValue->setText(reading.rain=="OUI"?"Wet":reading.rain=="NON"?"Dry":"—");
        speedValue->setText(reading.speedRpm >= 0.0 ? QString::number(reading.speedRpm, 'f', 1) + " RPM" : "—");
    }

    void loadHistory(bool afterCommit=false) {
        auto clearReadings=[this] {
            history->setRowCount(0);chart->setReadings({});
            for(auto *l:{temperatureValue,humidityValue,rainValue,speedValue})l->setText("—");
        };
        if (selectedStation().isEmpty()) {clearReadings();return;}
        QVector<WeatherReading> rows;
        QString error;
        if (!weatherData.recentReadings(selectedStation(), &rows, &error)) {
            clearReadings();
            if(afterCommit) lcd.dataUnavailable();
            status->setText("Measurement history unavailable. " + error);
            return;
        }
        const bool waiting=requested && (!serial->isOpen() || (StationLink::recentlyUnplugged() && selectedStation()==StationLink::arianaId()));
        if(!stopped && !waiting && !linkLost && !rows.isEmpty() && rows.first().fresh) {
            const auto &saved=rows.first();
            showReading(saved);
            // Only count new commits as samples. Timer refreshes reread the same row.
            if(afterCommit) {
                lcd.update(saved);
                status->setText(stationBox->currentText().section(" · ",0,0) + " · Live · " + saved.measuredAt.toString("HH:mm:ss"));
            }
            if(!serial->isOpen() && !waiting) status->setText("Last reading · "+rows.first().measuredAt.toString("HH:mm:ss"));
        } else {
            for(auto *tile:{temperatureValue,humidityValue,rainValue,speedValue}) tile->setText("—");
            if(!stopped && !waiting && !rows.isEmpty()) status->setText("No recent signal · last reading "+rows.first().measuredAt.toString("yyyy-MM-dd HH:mm:ss"));
        }
        if(afterCommit && (rows.isEmpty() || !rows.first().fresh || stopped || waiting || linkLost)) {
            lcd.dataUnavailable();
            status->setText("No recent measurement available.");
        }
        chart->setReadings(rows);
        history->setRowCount(rows.size());
        for (int i = 0; i < rows.size(); ++i) {
            const auto &reading = rows.at(i);
            const QString values[] = {
                reading.measuredAt.isValid() ? reading.measuredAt.toString("yyyy-MM-dd HH:mm:ss") : QStringLiteral("—"),
                reading.hasTemperature ? QString::number(reading.temperatureC, 'f', 1) : QStringLiteral("—"),
                reading.hasHumidity ? QString::number(reading.humidityPct, 'f', 0) : QStringLiteral("—"),
                reading.rain=="OUI"?"Wet":reading.rain=="NON"?"Dry":"—",
                reading.speedRpm >= 0 ? QString::number(reading.speedRpm, 'f', 1) : QStringLiteral("—")
            };
            for (int column = 0; column < 5; ++column)
                if(!history->item(i,column) || history->item(i,column)->text()!=values[column])
                {
                    auto *cell=new QTableWidgetItem(values[column]);
                    cell->setTextAlignment(Qt::AlignCenter);
                    history->setItem(i,column,cell);
                }
        }
        if (rows.isEmpty() && !requested && !stopped) status->setText("No readings recorded for this station.");
    }

    void setRequested(bool on) {
        stopped=!on;
        requested=on;
        silenceRetried=false;
        stationBox->setEnabled(!on);
        portBox->setEnabled(!on);
        reloadButton->setEnabled(!on);
        connectButton->setText(on?"Disconnect":"Connect station");
    }

    void notifyUsbLoss() {
        if(!requested || !AppSession::active() || !StationLink::markUsbLost()) return;
        lcd.reset();
        lcd.send();
        for(auto *tile:{temperatureValue,humidityValue,rainValue,speedValue}) tile->setText("—");
        emit Monitoring::updates()->stationDisconnected();
    }

    void closeLink() {
        StationLink::disconnectSensor();
        lcd.reset();
        lcd.send();
        if(serial->isOpen()) serial->close();
        serialBuffer.clear();
        linkLost=false;
        lastFrame.invalidate();
    }

    void checkLink() {
        if(!requested) return;
        if(!AppSession::active() || qApp->property("oraclePreview").toBool()) {
            if(serial->isOpen()) closeLink();
            return;
        }
        if(usbId.isEmpty()) {
            if(linkLost || !serial->isOpen()) {
                closeLink();
                setRequested(false);
                status->setText("Station link lost. Reconnect the cable and select the port again.");
            }
            return;
        }
        // Never fall back to the first port: the second Uno runs the LCD.
        QString port;
        for(const auto &info:QSerialPortInfo::availablePorts()) {
            if(info.serialNumber()!=usbId) continue;
            if(!port.isEmpty()) { port.clear(); break; }
            port=info.portName();
        }
        if(port.isEmpty() || linkLost) {
            notifyUsbLoss();
            silenceRetried=false;
        }
        if(serial->isOpen() && (linkLost || port!=serial->portName())) closeLink();
        if(serial->isOpen() && !silenceRetried && lastFrame.isValid() && lastFrame.elapsed()>12000) {
            silenceRetried=true;
            closeLink();
        }
        if(serial->isOpen()) return;
        if(port.isEmpty()) {
            status->setText("Station link lost · Reconnecting automatically…");
            return;
        }
        if(portBox->currentData().toString()!=port || linkLost) {
            refreshPorts();
            portBox->setCurrentIndex(portBox->findData(port));
        }
        openLink(port);
    }

    void toggleConnection() {
        if (requested) {
            notifyUsbLoss();
            setRequested(false);
            closeLink();
            loadHistory();
            status->setText("Station monitoring stopped.");
            return;
        }
        if (selectedStation().isEmpty()) {
            status->setText("Select a station before connecting.");
            return;
        }
        const QString portName = portBox->currentData().toString();
        if (portName.isEmpty()) {
            refreshPorts();
            status->setText("No connection port found. Check the station cable and refresh the port list.");
            return;
        }
        usbId=QSerialPortInfo(portName).serialNumber();
        setRequested(true);
        openLink(portName);
    }

    void openLink(const QString &portName) {
        if(QSerialPortInfo(portName).serialNumber()==StationDisplay::id()) return;
        linkLost=false;
        serial->setPortName(portName);
        serial->setBaudRate(QSerialPort::Baud9600);
        serial->setDataBits(QSerialPort::Data8);
        serial->setParity(QSerialPort::NoParity);
        serial->setStopBits(QSerialPort::OneStop);
        serial->setFlowControl(QSerialPort::NoFlowControl);
        if (!serial->open(QIODevice::ReadOnly)) {
            status->setText("Could not open " + portName + ": " + serial->errorString() +
                            (usbId.isEmpty()?QString():QStringLiteral(" · retrying automatically")));
            if(usbId.isEmpty()) setRequested(false);
            return;
        }
        serialBuffer.clear();
        lastFrame.start();
        status->setText("Connected · Waiting for data…");
    }

    void consumeBytes(const QByteArray &bytes) {
        serialBuffer += bytes;
        if (serialBuffer.size() > 8192) serialBuffer = serialBuffer.right(2048);
        int newline = -1;
        while ((newline = serialBuffer.indexOf('\n')) >= 0) {
            const QByteArray line = serialBuffer.left(newline).trimmed();
            serialBuffer.remove(0, newline + 1);
            if (!line.isEmpty()) consumeLine(QString::fromLatin1(line));
        }
    }

    void consumeLine(const QString &line) {
        const QStringList parts = line.split(';', Qt::SkipEmptyParts);
        if (parts.isEmpty() || parts.first().trimmed() != QStringLiteral("METEO")) return;
        lastFrame.restart();
        silenceRetried=false;
        QHash<QString, QString> fields;
        for (int i = 1; i < parts.size(); ++i) {
            const int equals = parts.at(i).indexOf('=');
            if (equals > 0) fields.insert(parts.at(i).left(equals).trimmed(), parts.at(i).mid(equals + 1).trimmed());
        }

        WeatherReading reading;
        bool ok = false;
        const QString temperature = fields.value(QStringLiteral("TEMP_C"));
        if (temperature.compare("—", Qt::CaseInsensitive) != 0) {
            const double value = temperature.toDouble(&ok);
            if (ok && qIsFinite(value) && value >= -40.0 && value <= 80.0) {
                reading.temperatureC = value;
                reading.hasTemperature = true;
            }
        }
        const QString humidity = fields.value(QStringLiteral("HUM_PCT"));
        if (humidity.compare("—", Qt::CaseInsensitive) != 0) {
            const double value = humidity.toDouble(&ok);
            if (ok && qIsFinite(value) && value >= 0.0 && value <= 100.0) {
                reading.humidityPct = value;
                reading.hasHumidity = true;
            }
        }
        const QString rain = fields.value(QStringLiteral("PLUIE")).toUpper();
        if (rain == "OUI" || rain == "NON") reading.rain = rain;
        const double speed = fields.value(QStringLiteral("VITESSE_RPM")).toDouble(&ok);
        if (ok && qIsFinite(speed) && speed >= 0.0 && speed <= 999999.99) reading.speedRpm = speed;
        if (!reading.hasTemperature && !reading.hasHumidity && reading.rain == "NA" && reading.speedRpm < 0.0) {
            status->setText("No valid measurements received. Check the station sensors.");
            return;
        }


        QString error;
        if (!weatherData.insertReading(selectedStation(), reading, &error)) {
            lcd.dataUnavailable();
            for(auto *tile:{temperatureValue,humidityValue,rainValue,speedValue}) tile->setText("—");
            status->setText("Measurement received but could not be saved. " + error);
            return;
        }
        StationLink::reading(usbId, selectedStation());
        // insertReading returns true only after Oracle commits the transaction.
        loadHistory(true);
        emit Monitoring::updates()->readingSaved();

    }
};
}

struct DashboardPage::Content {
    DashboardPage *owner;
    DashboardSnapshot snapshot;
    std::function<void(const QString &)> navigate;
    SkyHeader *banner=new SkyHeader;
    HealthChart *health=new HealthChart;
    TypeChart *types=new TypeChart;
    QVector<Metric*> metrics;
    QLabel *updated=label("Loading equipment…",11), *notice=label(""), *freshness=label(""), *watchSummary=label(""), *greeting=label("",12);
    ShareBar *freshnessBar=new ShareBar(green);
    QComboBox *filter=new QComboBox;
    QGridLayout *metricGrid=new QGridLayout, *chartGrid=new QGridLayout;
    QGridLayout *operationGrid=new QGridLayout;
    QVector<OperationCard*> links;
    QStringList layoutKey;
    void arrangeOperations(){
        const int cols=columns>=40?4:2;
        QStringList key{QString::number(cols)};
        for(auto *link:links)if(AppSession::canOpen(link->module))key<<link->module;
        if(key==layoutKey)return;
        layoutKey=key;
        int i=0;
        for(auto *link:links){
            operationGrid->removeWidget(link);
            const bool allowed=key.contains(link->module);
            if(allowed){
                operationGrid->addWidget(link,i/cols,i%cols);
                ++i;
            }
            link->setVisible(allowed);
        }
        for(int j=0;j<4;++j)operationGrid->setColumnStretch(j,j<qMin(i,cols)?1:0);
    }
    QVBoxLayout *watchRows=new QVBoxLayout;
    Panel *healthPanel=new Panel, *typePanel=new Panel;
    WeatherPanel *weatherPanel=nullptr;
    int columns=0;
    QVariantAnimation entrance;
    Content(DashboardPage *page,std::function<void(const QString &)> nav):owner(page),navigate(std::move(nav)){}
    void openInventory(const QString &status={},const QString &id={}) {
        if(!AppSession::canOpen("Equipment"))return;
        navigate("Equipment");
        emit Monitoring::updates()->inventoryRequested(status,id);
    }
    QStringList watchKey;
    void fillWatchList() {
        QStringList key{QString::number(filter->currentIndex()),QString::number(snapshot.available),QString::number(AppSession::canOpen("Equipment"))};
        for(const auto &item:snapshot.watchList)
            key << item.id << item.type << item.model << item.follower << item.status << QString::number(item.unavailable)
                << item.updated.toString(Qt::ISODate) << QString::number(item.ageDays);
        if(watchKey==key)return;
        watchKey=key;
        while(auto *item=watchRows->takeAt(0)){delete item->widget();delete item;}
        int shown=0,total=0;
        for(const auto &item:snapshot.watchList) {
            const QString status=item.status.toCaseFolded();
            if(filter->currentIndex()==1 && status!="offline") continue;
            if(filter->currentIndex()==2 && status!="maintenance") continue;
            if(filter->currentIndex()==3 && !(item.ageDays<0||item.ageDays>=staleDays)) continue;
            if(filter->currentIndex()==4 && !item.unavailable)continue;
            ++total;if(shown++>=5)continue;
            auto *row=button("");row->setMinimumHeight(66);row->setObjectName("dashboardWatchRow");
            row->setStyleSheet("QPushButton{background:#f6f9fd;border:1px solid #e6edf5;border-radius:10px;}QPushButton:hover{background:#e9f3fc;border-color:#7eb6d3;}QPushButton:focus{border:2px solid #287cbd;}");
            auto *h=new QHBoxLayout(row);h->setContentsMargins(12,9,14,9);h->setSpacing(12);
            h->addWidget(new IconChip(1,typeTint(item.type)));
            auto *texts=new QVBoxLayout;texts->setSpacing(2);
            auto *name=title(item.id+"  ·  "+item.type,13);name->setWordWrap(true);name->setToolTip(name->text());
            texts->addWidget(name);
            QString detail=item.model.isEmpty()?QString():item.model+"  ·  ";
            detail+=item.follower.isEmpty()?QStringLiteral("Unassigned"):"Assigned to "+item.follower;
            if(item.updated.isValid()) detail+="  ·  Updated "+QLocale(QLocale::English).toString(item.updated,"dd MMM yyyy");
            auto *description=label(detail,11);
            description->setWordWrap(true);
            description->setTextFormat(Qt::PlainText);
            texts->addWidget(description);
            if(item.ageDays<0||item.ageDays>=staleDays) {
                auto *age=label("",11,true);age->setTextFormat(Qt::RichText); // couleur visible dans les deux themes
                age->setText(QString("<span style='color:#e5566c;font-weight:600;'>%1</span>")
                             .arg(item.ageDays<0?QStringLiteral("No update recorded"):QString("Last update %1 days ago").arg(item.ageDays)));
                texts->addWidget(age);
            }
            h->addLayout(texts,1);
            const bool offline=status=="offline", servicing=status=="maintenance";
            h->addWidget(new StatusPill(offline?"Offline":servicing?"Maintenance":item.unavailable?"Unavailable":"Needs update",offline?red:amber));
            h->addWidget(label("  →",18));
            row->setAccessibleName(item.id+": "+item.type+", "+item.status);
            row->setEnabled(AppSession::canOpen("Equipment"));
            row->setToolTip("Open "+item.id+" in Equipment");
            for(auto *l:row->findChildren<QLabel*>()) l->setAttribute(Qt::WA_TransparentForMouseEvents);
            QObject::connect(row,&QPushButton::clicked,owner,[this,id=item.id]{openInventory({},id);});
            watchRows->addWidget(row);
        }
        if(!total) {
            auto *empty=label(snapshot.available?"No matching alerts.":"Equipment status unavailable.",13);
            empty->setMinimumHeight(72);empty->setAlignment(Qt::AlignCenter);watchRows->addWidget(empty);
        } else {
            watchRows->addWidget(label(QString("Showing %1 of %2").arg(qMin(5,total)).arg(total),11));
        }
    }
    void render() {
        const bool canOpen=AppSession::canOpen("Equipment");
        for(auto *m:metrics){
            m->setEnabled(canOpen);m->setCursor(canOpen?Qt::PointingHandCursor:Qt::ArrowCursor);
        }
        if(auto *open=owner->findChild<QPushButton*>("dashboardOpenInventory"))open->setVisible(canOpen);
        const bool firstLoad=snapshot.available && !health->snapshot.available;
        health->snapshot=snapshot;types->snapshot=snapshot;
        const bool ok=snapshot.available&&snapshot.monitored()>0;
        const int counts[]={snapshot.equipment,snapshot.online,snapshot.offline,snapshot.servicing};
        const QStringList notes{QString("%1 reserve · %2 retired").arg(snapshot.reserve).arg(snapshot.retired),
                                QString("%1 usable").arg(snapshot.usable()),snapshot.offline?"Needs attention":"No offline devices",snapshot.servicing?"Out of service":"No repairs underway"};
        for(int i=0;i<metrics.size();++i){
            metrics[i]->number=snapshot.available?QString::number(counts[i]):"—";
            metrics[i]->note=snapshot.available?notes[i]:"Waiting for connection";
            metrics[i]->ratio=i==0||!ok?-1:qreal(counts[i])/snapshot.monitored();
            metrics[i]->update();
        }
        updated->setStyleSheet(QString("color:%1;font:600 12px 'Segoe UI';background:transparent;").arg(snapshot.available?"#a1f7e5":"#ffcf92"));
        updated->setText(snapshot.available? "Updated "+snapshot.refreshed.toString("HH:mm:ss"):"Data unavailable");
        greeting->setText(QLocale(QLocale::English).toString(QDate::currentDate(),"dddd, dd MMMM yyyy"));
        watchSummary->setText(snapshot.available?QString("%1 offline  ·  %2 in maintenance  ·  %3 overdue  ·  %4 online but unavailable")
                              .arg(snapshot.offline).arg(snapshot.servicing).arg(snapshot.stale).arg(snapshot.unavailableOnline)
                              :"Status unavailable");
        for(auto *link:links)link->display(snapshot.operations.value(link->module));
        arrangeOperations();
        const int fresh=snapshot.monitored()-snapshot.stale;
        freshness->setText(snapshot.available?QString("%1 of %2 devices updated in the last %3 days").arg(fresh).arg(snapshot.monitored()).arg(staleDays)
                           :"Update history unavailable.");
        freshnessBar->setRatio(ok?qreal(fresh)/snapshot.monitored():-1);
        fillWatchList();
        health->update(); types->update();
        if(!firstLoad)return;
        entrance.stop();entrance.setDuration(650);entrance.setStartValue(0.);entrance.setEndValue(1.);
        entrance.setEasingCurve(QEasingCurve::OutCubic);entrance.start();
    }
};

DashboardPage::DashboardPage(std::function<void(const QString &)> navigate,QWidget *parent)
    :QWidget(parent),content(std::make_unique<Content>(this,std::move(navigate))) {
    auto &c=*content;setObjectName("dashboardPage");
    setStyleSheet("QWidget#dashboardPage{background:#f2f6fb;}QScrollArea{background:transparent;border:0;}");
    auto *root=new QVBoxLayout(this);root->setContentsMargins(0,0,0,0);
    auto *scroll=new QScrollArea;scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);root->addWidget(scroll);
    auto *body=new QWidget;body->setObjectName("dashboardBody");body->setStyleSheet("QWidget#dashboardBody{background:#f2f6fb;}");

    auto *layout=new QVBoxLayout(body);layout->setContentsMargins(22,18,22,24);layout->setSpacing(14);
    layout->setSizeConstraint(QLayout::SetMinAndMaxSize);
    scroll->setWidget(body);
    auto *head=new QVBoxLayout(c.banner);head->setContentsMargins(24,15,24,16);head->setSpacing(3);
    auto *heading=title("Operations overview",28);
    heading->setStyleSheet("color:white;font:700 28px 'Segoe UI';background:transparent;");
    c.greeting->setStyleSheet("color:#d6e9ff;font:500 13px 'Segoe UI';background:transparent;");
    c.greeting->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);

    head->addWidget(heading);head->addWidget(c.greeting);head->addStretch();
    auto *state=new QHBoxLayout;state->setSpacing(15);
    auto *refreshButton=button("↻   Refresh");refreshButton->setObjectName("dashboardRefreshButton");
    refreshButton->setToolTip("Reload all dashboard data");
    refreshButton->setMinimumHeight(0);
    refreshButton->setStyleSheet("QPushButton{background:rgba(255,255,255,24);color:white;border:1px solid rgba(255,255,255,90);border-radius:7px;padding:5px 12px;font:600 12px 'Segoe UI';}QPushButton:hover,QPushButton:focus{background:#2460af;}");
    state->addWidget(c.updated);state->addWidget(refreshButton);state->addStretch();head->addLayout(state);
    connect(refreshButton,&QPushButton::clicked,this,[this]{content->weatherPanel->refreshMeasurements();refresh();});
    auto *liveRefresh = new QTimer(this);
    liveRefresh->setInterval(1000);
    auto synchronize = [this,liveRefresh,warmup=QElapsedTimer{}]() mutable {
        if(!liveRefresh->interval()) liveRefresh->setInterval(1000);
        if(qApp->property("oraclePreview").toBool() || !AppSession::active()) {
            warmup.invalidate();
            return;
        }
        if(!warmup.isValid()) warmup.start();
        QString error;
        if(!WeatherData::syncSensorStatus(&error)) {
            if(isVisible()){content->weatherPanel->refreshMeasurements();refresh();}
            content->notice->setText("Sensor status could not be updated.");
            content->notice->setToolTip(error);
            content->notice->show();
            return;
        }
        // Give the Uno one timeout window to boot before recording incidents.
        const bool urgent=StationLink::recentlyUnplugged();
        const bool monitoringReady=(!urgent && warmup.elapsed()<7000) || Monitoring::tick(&error);
        emit Monitoring::updates()->synchronized();
        if (isVisible() && !QApplication::activeModalWidget()) {
            content->weatherPanel->refreshMeasurements();
            refresh();
            if(!monitoringReady) {
                content->notice->setText("Failure history is unavailable.");
                content->notice->setToolTip(error);
                content->notice->show();
            }
        }
    };
    connect(liveRefresh, &QTimer::timeout, this, synchronize);
    connect(Monitoring::updates(), &Monitoring::Updates::stationDisconnected, this, [liveRefresh]{
        liveRefresh->start(0);
    });
    connect(Monitoring::updates(), &Monitoring::Updates::readingSaved, this, [liveRefresh] {
        // Coalesce serial bursts and resume the watchdog after the immediate update.
        liveRefresh->start(0);
    });
    liveRefresh->start();
    c.notice->setWordWrap(true);c.notice->setStyleSheet("background:#fff3de;color:#865918;border:1px solid #efdbb4;border-radius:9px;padding:10px;font-size:12px;");
    c.notice->hide();layout->addWidget(c.notice);layout->addWidget(c.banner);

    c.weatherPanel = new WeatherPanel(this);
    c.weatherPanel->setObjectName("dashboardWeatherPanel");


    const QStringList names{"Total devices","Online","Offline","Maintenance"};
    const QColor colors[]={blue,green,red,amber};
    const int kinds[]={1,5,6,7};
    c.metricGrid->setSpacing(12);layout->addLayout(c.metricGrid);
    for(int i=0;i<names.size();++i) {
        auto *tile=new Metric(i==3?QStringLiteral("Under repair"):names[i],colors[i],kinds[i]);tile->setObjectName(QString("dashboardMetric%1").arg(i));c.metrics.append(tile);
        const auto filter=i?names[i]:QString();
        tile->setToolTip(i?"View "+filter.toLower()+" equipment":"View all equipment");
        connect(tile,&QAbstractButton::clicked,this,[this,filter]{content->openInventory(filter);});
    }
    c.operationGrid->setSpacing(12);layout->addLayout(c.operationGrid);
    for(const QString &module:QStringList{"Stations","Services","Maintenance","Staff"}){
        auto *link=new OperationCard(module);
        link->setParent(c.banner->parentWidget());
        link->setObjectName("dashboard"+module);
        connect(link,&QAbstractButton::clicked,this,[this,module]{if(AppSession::canOpen(module))content->navigate(module);});
        c.links<<link;
    }
    layout->addWidget(c.weatherPanel);
    auto configurePanel=[&](Panel *panel,const QString &heading,QWidget *chart){
        panel->setMinimumHeight(263);
        auto *v=new QVBoxLayout(panel);v->setContentsMargins(20,17,20,12);v->setSpacing(4);
        v->addWidget(title(heading,17));v->addWidget(chart);
    };
    configurePanel(c.healthPanel,"Devices by status",c.health);
    configurePanel(c.typePanel,"Devices by type",c.types);
    c.chartGrid->setSpacing(14);layout->addLayout(c.chartGrid);
    auto *watch=new Panel;auto *wLayout=new QVBoxLayout(watch);wLayout->setContentsMargins(20,18,20,18);wLayout->setSpacing(12);
    auto *wHeader=new QHBoxLayout;auto *wTitles=new QVBoxLayout;wTitles->setSpacing(3);
    wTitles->addWidget(title("Needs attention",17));wTitles->addWidget(c.watchSummary);
    c.watchSummary->setWordWrap(true);wHeader->addLayout(wTitles,1);c.filter->addItems({"All","Offline","Maintenance","Needs update","Unavailable online"});c.filter->setMinimumHeight(35);
    c.filter->setAccessibleName("Filter alerts");c.filter->setObjectName("dashboardWatchFilter");
    c.filter->setStyleSheet("QComboBox{background:#edf5fd;border:1px solid #d8e7f2;border-radius:8px;padding:6px 30px 6px 14px;color:#245675;min-width:130px;font-size:12px;}"
                            "QComboBox::drop-down{subcontrol-origin:padding;subcontrol-position:center right;width:26px;border:none;background:transparent;}"
                            "QComboBox::down-arrow{image:url(:/assets/icons/chevron_down.svg);width:12px;height:12px;}");
    wHeader->addWidget(c.filter);wLayout->addLayout(wHeader);wLayout->addLayout(c.watchRows);layout->addWidget(watch);

    auto *freshPanel=new Panel;auto *fLayout=new QHBoxLayout(freshPanel);fLayout->setContentsMargins(20,14,20,14);fLayout->setSpacing(16);
    fLayout->addWidget(new IconChip(2,green));
    auto *fTexts=new QVBoxLayout;fTexts->setSpacing(6);
    fTexts->addWidget(title("Recent updates",15));fTexts->addWidget(c.freshnessBar);fTexts->addWidget(c.freshness);
    fLayout->addLayout(fTexts,1);
    auto *openEquipment=button("View inventory");openEquipment->setObjectName("dashboardOpenInventory");fLayout->addWidget(openEquipment);
    connect(openEquipment,&QPushButton::clicked,this,[this]{content->openInventory();});
    layout->addWidget(freshPanel);

    layout->addStretch();
    connect(c.filter,qOverload<int>(&QComboBox::currentIndexChanged),this,[this]{content->fillWatchList();});
    connect(&c.entrance,&QVariantAnimation::valueChanged,this,[this](QVariant value){
        content->health->progress=value.toReal();content->types->progress=value.toReal();
        content->health->update();content->types->update();
    });
    connect(AppTheme::instance(),&AppTheme::changed,this,[this]{update();for(auto *child:findChildren<QWidget*>())child->update();});
    c.render();
}
DashboardPage::~DashboardPage()=default;
void DashboardPage::refresh() {
    QString error;
    const bool success=loadDashboardSnapshot(Connection::createInstance().database(),&content->snapshot,&error);
    content->notice->setVisible(!success);
    content->notice->setText(Connection::createInstance().isConnected()?
        "The overview could not be refreshed. Check the database connection, then select Refresh.":
        "Database connection lost. Reconnect and refresh the dashboard.");
    content->notice->setToolTip(error);
    content->render();
}
void DashboardPage::showEvent(QShowEvent *event) {QWidget::showEvent(event);refresh();}
void DashboardPage::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    const int cols=width()>=824?4:2;
    auto &c=*content;
    const int mode=cols*10+(width()>=830?2:1);
    if(c.columns==mode)return;
    c.columns=mode;
    c.arrangeOperations();
    for(auto *m:c.metrics)c.metricGrid->removeWidget(m);
    for(int i=0;i<c.metrics.size();++i)c.metricGrid->addWidget(c.metrics[i],i/cols,i%cols);
    for(int i=0;i<4;++i)c.metricGrid->setColumnStretch(i,i<cols?1:0);
    c.chartGrid->removeWidget(c.healthPanel);c.chartGrid->removeWidget(c.typePanel);
    c.chartGrid->addWidget(c.healthPanel,0,0);
    c.chartGrid->addWidget(c.typePanel,width()>=830?0:1,width()>=830?1:0);
    c.chartGrid->setColumnStretch(0,1);c.chartGrid->setColumnStretch(1,width()>=830?1:0);
    c.banner->parentWidget()->layout()->activate();
}
