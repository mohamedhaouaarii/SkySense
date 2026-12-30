#include <QDir>
#include <QLockFile>
#include <QSaveFile>
#include "apptheme.h"
#include "equipmentui.h"
#include "replacementview.h"
#include "stationlabels.h"
#include <QButtonGroup>
#include "appsession.h"
#include "sensorhealth.h"
#include "monitoring.h"
#include <QPointer>
#include "equipmentdata.h"
#include "connection.h"
#include <QFileDialog>
#include <QSqlQuery>
#include <QSqlError>
#include <QFileInfo>
#include <QDesktopServices>
#include <QUrl>
#include <QTimer>
#include <cmath>
#include <QSignalBlocker>
#include <QScreen>
#include <QCloseEvent>
#include <QApplication>
#include <QComboBox>
#include <QDateTime>
#include <QDateEdit>
#include <QEnterEvent>
#include <QCalendarWidget>
#include <QSpinBox>
#include <QLocale>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QImageReader>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QBuffer>
#include <QCheckBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLinearGradient>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMap>
#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QVariantAnimation>
#include <QPushButton>
#include <QProgressDialog>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QStyledItemDelegate>
#include <QTableWidget>
#include <QTextCharFormat>
#include <QToolButton>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <QtMath>
#include <algorithm>
#include <QTextDocumentFragment>
#include <QTextBrowser>
#include <QScreen>
#include <QClipboard>
#include <functional>
#include <QCompleter>
#include "marketsearch.h"

namespace {
const QColor navy("#091b40"), muted("#5d77ad"), blue("#0785ff");
qreal equipmentStatusPulse=0.0;
void symbol(QPainter &p, const QString &name, QColor color, bool adaptToTheme=true)
{
    p.setRenderHint(QPainter::Antialiasing);
    const QPen stroke(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(adaptToTheme ? AppTheme::pen(p, stroke) : stroke);
    p.setBrush(Qt::NoBrush);
    QPainterPath path;
    if (name == "equipment") {
        for (int y : {4, 14}) { p.drawRoundedRect(QRectF(3,y,18,6),1,1); p.drawPoint(6,y+3); p.drawLine(16,y+3,18,y+3); }
    } else if (name == "home") {
        path.moveTo(2,11); path.lineTo(12,2); path.lineTo(22,11); path.moveTo(5,9); path.lineTo(5,22); path.lineTo(19,22); path.lineTo(19,9); p.drawPath(path); p.drawRect(QRectF(10,15,4,7));
    } else if (name == "pin") {
        p.drawEllipse(QRectF(5,2,14,14)); p.drawEllipse(QRectF(9,6,6,6)); p.drawLine(6,13,12,23); p.drawLine(12,23,18,13);
    } else if (name == "people" || name == "user") {
        p.drawEllipse(QRectF(8,2,8,8)); path.moveTo(3,22); path.cubicTo(3,9,21,9,21,22); p.drawPath(path);
        if (name == "people") { p.drawArc(QRectF(17,4,6,7),-90*16,180*16); p.drawArc(QRectF(17,13,10,14),0,90*16); }
    } else if (name == "grid") {
        for(int x : {3,14}) for(int y : {3,14}) p.drawRoundedRect(QRectF(x,y,7,7),1,1);
    } else if (name == "tool") {
        path.moveTo(15,3); path.cubicTo(6,0,8,10,10,11); path.lineTo(2,19); path.lineTo(5,22); path.lineTo(14,13); path.cubicTo(23,15,25,6,21,4); path.lineTo(17,8); path.lineTo(14,6); path.closeSubpath(); p.drawPath(path);
    } else if (name == "search") {
        p.drawEllipse(QRectF(3,3,13,13)); p.drawLine(15,15,22,22);
    } else if (name == "calendar") {
        p.drawRoundedRect(QRectF(3,5,18,17),1,1); p.drawLine(3,10,21,10); p.drawLine(7,2,7,7); p.drawLine(17,2,17,7); p.drawLine(9,15,14,15); p.drawLine(14,15,14,19);
    } else if (name == "down") {
        p.drawLine(7,10,12,15); p.drawLine(12,15,17,10);
    } else if (name == "export") {
        p.drawLine(12,2,12,15); p.drawLine(7,10,12,15); p.drawLine(12,15,17,10); p.drawLine(3,16,3,21); p.drawLine(3,21,21,21); p.drawLine(21,21,21,16);
    } else if (name == "plus") { p.drawLine(3,12,21,12); p.drawLine(12,3,12,21);
    } else if (name == "chart") {
        p.drawLine(3,21,21,21); p.drawLine(4,21,4,4);
        p.drawRoundedRect(QRectF(7,13,3,6),1,1); p.drawRoundedRect(QRectF(12,9,3,10),1,1); p.drawRoundedRect(QRectF(17,5,3,14),1,1);
    } else if (name == "edit") {
        path.moveTo(4,17); path.lineTo(15,6); path.lineTo(19,10); path.lineTo(8,21); path.lineTo(3,22); path.closeSubpath();
        p.drawPath(path); p.drawLine(13,8,17,12); p.drawLine(4,17,8,21); p.drawLine(3,22,8,21);
    } else if (name == "delete") {
        p.drawLine(4,7,20,7); p.drawLine(9,4,15,4); p.drawLine(6,8,7,21); p.drawLine(18,8,17,21);
        p.drawLine(7,21,17,21); p.drawLine(10,10,10,18); p.drawLine(14,10,14,18);
    } else if (name == "wifi" || name == "offline") {
        p.drawArc(QRectF(0,4,24,20),35*16,110*16); p.drawArc(QRectF(5,9,14,12),35*16,110*16); p.drawEllipse(QPointF(12,20),1,1);
        if(name == "offline") p.drawLine(2,2,22,22);
    } else if (name == "gear") {
        p.drawEllipse(QRectF(5,5,14,14)); p.drawEllipse(QRectF(9,9,6,6));
        for(int i=0;i<8;++i) { qreal a=i*M_PI/4; p.drawLine(QPointF(12+8*qCos(a),12+8*qSin(a)),QPointF(12+11*qCos(a),12+11*qSin(a))); }
    } else if (name == "thermometer") {
        path.moveTo(9,16); path.lineTo(9,5); path.cubicTo(9,0,15,0,15,5); path.lineTo(15,16); path.cubicTo(22,24,2,24,9,16); p.drawPath(path); p.drawLine(12,7,12,19); p.drawLine(15,8,18,8); p.drawLine(15,12,18,12);
    } else if (name == "drop" || name == "rain") {
        path.moveTo(12,2); path.cubicTo(9,8,4,11,4,16); path.cubicTo(4,25,20,25,20,16); path.cubicTo(20,11,15,8,12,2); p.drawPath(path);
    } else if (name == "wind" || name == "anemometer") {
        p.drawLine(12,6,12,23); p.drawLine(12,12,4,14); p.drawLine(12,12,20,14);
        p.drawEllipse(QPointF(12,4),2.5,2.5); p.drawEllipse(QPointF(3,15),2.5,2.5); p.drawEllipse(QPointF(21,15),2.5,2.5);
    } else if (name == "sun") {
        p.drawEllipse(QRectF(7,7,10,10));
        for(int i=0;i<8;++i) { qreal a=i*M_PI/4; p.drawLine(QPointF(12+8*qCos(a),12+8*qSin(a)),QPointF(12+11*qCos(a),12+11*qSin(a))); }
    } else if (name == "gauge") {
        p.drawArc(QRectF(2,3,20,20),0,180*16); p.drawLine(2,13,5,21); p.drawLine(5,21,19,21); p.drawLine(19,21,22,13); p.drawLine(12,14,17,8);
        p.drawLine(6,8,7,10); p.drawLine(12,5,12,7);
    } else if (name == "camera") {
        p.drawRoundedRect(QRectF(2,6,20,15),2,2); p.drawEllipse(QRectF(8,9,8,8)); p.drawLine(7,6,8,3); p.drawLine(8,3,16,3); p.drawLine(16,3,17,6);
    } else if (name == "check") { p.drawLine(5,12,10,17); p.drawLine(10,17,20,6);
    } else if (name == "bulb") {
        p.drawEllipse(QRectF(6,2,12,14)); p.drawLine(9,16,9,20); p.drawLine(15,16,15,20); p.drawLine(9,20,15,20); p.drawLine(10,23,14,23);
    } else if (name == "external") {
        p.drawLine(13,3,21,3); p.drawLine(21,3,21,11); p.drawLine(21,3,11,13); path.moveTo(9,5); path.lineTo(3,5); path.lineTo(3,21); path.lineTo(19,21); path.lineTo(19,15); p.drawPath(path);
    } else if (name == "replace") {
        p.drawLine(4,8,17,8); p.drawLine(14,4,18,8); p.drawLine(18,8,14,12);
        p.drawLine(20,16,7,16); p.drawLine(10,12,6,16); p.drawLine(6,16,10,20);
    }
}
QIcon icon(const QString &name, QColor color=blue)
{
    QPixmap px(48,48); px.fill(Qt::transparent); QPainter p(&px); p.scale(2,2); symbol(p,name,color); p.end(); px.setDevicePixelRatio(2); return QIcon(px);
}
QLabel *text(const QString &value, const char *role="body")
{
    auto *label=new QLabel(value); label->setProperty("role",role); label->setWordWrap(true);
    label->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Preferred); return label;
}
class PremiumButton final : public QPushButton {
    QGraphicsDropShadowEffect *shadow = nullptr;
    QPropertyAnimation *blurAnimation = nullptr;
    QPropertyAnimation *offsetAnimation = nullptr;

    void animateShadow(qreal blur, const QPointF &offset)
    {
        blurAnimation->stop();
        blurAnimation->setStartValue(shadow->blurRadius());
        blurAnimation->setEndValue(blur);
        blurAnimation->start();
        offsetAnimation->stop();
        offsetAnimation->setStartValue(shadow->offset());
        offsetAnimation->setEndValue(offset);
        offsetAnimation->start();
    }

public:
    explicit PremiumButton(const QString &title, QWidget *parent = nullptr)
        : QPushButton(title, parent)
    {
        shadow = new QGraphicsDropShadowEffect(this);
        shadow->setBlurRadius(12);
        shadow->setOffset(0, 3);
        shadow->setColor(QColor(9, 27, 64, 48));
        setGraphicsEffect(shadow);
        blurAnimation = new QPropertyAnimation(shadow, "blurRadius", this);
        blurAnimation->setDuration(150);
        blurAnimation->setEasingCurve(QEasingCurve::OutCubic);
        offsetAnimation = new QPropertyAnimation(shadow, "offset", this);
        offsetAnimation->setDuration(150);
        offsetAnimation->setEasingCurve(QEasingCurve::OutCubic);
    }

protected:
    void enterEvent(QEnterEvent *event) override
    {
        QPushButton::enterEvent(event);
        animateShadow(20, QPointF(0, 6));
    }
    void leaveEvent(QEvent *event) override
    {
        QPushButton::leaveEvent(event);
        animateShadow(12, QPointF(0, 3));
    }
    void mousePressEvent(QMouseEvent *event) override
    {
        QPushButton::mousePressEvent(event);
        animateShadow(7, QPointF(0, 1));
    }
    void mouseReleaseEvent(QMouseEvent *event) override
    {
        QPushButton::mouseReleaseEvent(event);
        const bool hovered = rect().contains(event->pos());
        animateShadow(hovered ? 20 : 12, QPointF(0, hovered ? 6 : 3));
    }
};

QPushButton *button(const QString &title, const QString &glyph, bool primary=false)
{
    auto *b=new PremiumButton(title); b->setIcon(icon(glyph,primary?Qt::white:navy)); b->setIconSize(QSize(20,20));
    b->setProperty("primary",primary); b->setCursor(Qt::PointingHandCursor); b->setMinimumHeight(42); return b;
}
QFrame *card(const char *role="card")
{
    auto *f=new QFrame; f->setProperty("role",role);
    auto *shadow = new QGraphicsDropShadowEffect(f);
    shadow->setBlurRadius(18);
    shadow->setOffset(0, 5);
    shadow->setColor(QColor(18, 48, 88, 24));
    f->setGraphicsEffect(shadow);
    return f;
}
QLineEdit *search(const QString &placeholder)
{
    auto *edit=new QLineEdit; edit->setPlaceholderText(placeholder); edit->setMinimumWidth(160); edit->setFixedHeight(40);
    edit->addAction(icon("search",muted),QLineEdit::LeadingPosition); return edit;
}
class Selector final : public QComboBox {
protected:
    void paintEvent(QPaintEvent *event) override {
        QComboBox::paintEvent(event);
        QPainter p(this); p.translate(width()-23, height()/2-8); p.scale(16.0/24,16.0/24); symbol(p,"down",muted);
    }
};
QComboBox *selector(const QString &title, bool small=false)
{
    auto *combo=new Selector; combo->addItem(title); combo->setProperty("small",small);
    combo->setFixedHeight(small?25:40); combo->setMinimumWidth(small?108:124); return combo;
}
class Glyph final : public QWidget {
    QString name; QColor color; bool bubble; bool animated=false;
    QTimer pulseTimer; qreal pulse=.5; int pulseTick=0; qreal phase=0;
public:
    Glyph(QString n,QColor c=blue,int size=28,bool circle=false,bool animate=false)
        :name(n),color(c),bubble(circle),animated(animate) {
        setFixedSize(size,size);
        if(animated) {
            static int sequence=0;
            phase=(sequence++%4)*1.57079632679;
            pulseTimer.setInterval(34);
            QObject::connect(&pulseTimer,&QTimer::timeout,this,[this]{
                pulse=.5+.5*qSin(pulseTick*.14+phase);
                ++pulseTick;
                update();
            });
        }
    }
protected:
public:
    void setSymbol(const QString &n,const QColor &c) { name=n; color=c; update(); }
protected:
    void showEvent(QShowEvent *event) override { QWidget::showEvent(event); if(animated)pulseTimer.start(); }
    void hideEvent(QHideEvent *event) override { pulseTimer.stop(); QWidget::hideEvent(event); }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        if(bubble && animated) {
            // The icon stays opaque; only its ring pulses. Resolve the theme once:
            // AppTheme::pen would mistake a pale violet icon for a dark border.
            const bool dark=AppTheme::dark();
            const QColor ink=dark
                ? QColor::fromHslF(color.hslHueF(), .82, .72)
                : color.darker(135);
            QColor fill=color; fill.setAlpha(dark?52:34);
            QColor ring=ink; ring.setAlpha(qRound((dark?110:85)+70*pulse));
            p.setPen(QPen(ring,1.6)); p.setBrush(fill); p.drawEllipse(QRectF(rect()).adjusted(1.5,1.5,-1.5,-1.5));
            const qreal m=width()*.25; p.translate(m,m); p.scale((width()-2*m)/24.0,(height()-2*m)/24.0);
            symbol(p,name,ink,false);
            return;
        }
        if(bubble) {
            QLinearGradient surface(0, 0, width(), height());
            surface.setColorAt(0, color.lighter(165));
            surface.setColorAt(0.55, color.lighter(125));
            surface.setColorAt(1, color.darker(108));
            p.setPen(AppTheme::pen(p, QPen(QColor(255,255,255,205), 1)));
            p.setBrush(AppTheme::brush(p, surface));
            p.drawEllipse(rect().adjusted(1,1,-1,-1));
            p.setPen(AppTheme::pen(p, QPen(QColor(255,255,255,95), 1)));
            p.drawArc(rect().adjusted(4,3,-4,-4), 25*16, 130*16);
        }
        qreal margin=bubble?width()*.25:2;
        p.translate(margin,margin);
        p.scale((width()-2*margin)/24.0,(height()-2*margin)/24.0);
        QColor ink=bubble&&!animated?QColor(Qt::white):color;
        if(animated) {
            ink=AppTheme::dark()?color.lighter(100+qRound(28*pulse)):color.darker(118-qRound(18*pulse));
            p.setOpacity(.42+.58*pulse);
        }
        symbol(p,name,ink);
    }
};
class MiniBars final : public QWidget {
    QColor color;
    qreal currentProgress=0.0;
public:
    explicit MiniBars(QColor c):color(c) { setFixedSize(54,54); setToolTip("Share of total equipment"); }
    qreal progress() const { return currentProgress; }
    void setProgress(qreal value) { currentProgress=qBound(0.0,value,1.0); update(); }
protected:
    // Jauge circulaire : part reelle de l'inventaire (aucun historique n'est stocke, donc pas de courbe).
    void paintEvent(QPaintEvent *) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        const QRectF ring=QRectF(rect()).adjusted(5,5,-5,-5);
        QColor track=color; track.setAlpha(AppTheme::dark()?55:38);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(track,5,Qt::SolidLine,Qt::RoundCap)); p.drawEllipse(ring);
        if(currentProgress>0.0) {
            QConicalGradient sweep(ring.center(),90); sweep.setColorAt(0,color.lighter(135)); sweep.setColorAt(1,color);
            p.setPen(QPen(QBrush(sweep),5,Qt::SolidLine,Qt::RoundCap));
            p.drawArc(ring,90*16,-qRound(360*16*currentProgress));
        }
        QFont f("Segoe UI"); f.setPixelSize(11); f.setWeight(QFont::DemiBold); p.setFont(f);
        p.setPen(AppTheme::dark()?color.lighter(150):color.darker(115));
        p.drawText(rect(),Qt::AlignCenter,QString("%1%").arg(qRound(currentProgress*100)));
    }
};
QWidget *metricCard(const QString &title,const QString &value,const QString &total,const QString &trend,const QString &glyph,const QColor &accent,const char *tone)
{
    auto *f=card("metric"); f->setProperty("tone",tone); f->setMinimumHeight(118);
    auto *row=new QHBoxLayout(f); row->setContentsMargins(14,16,12,14); row->setSpacing(12);
    row->addWidget(new Glyph(glyph,accent,48,true,true),0,Qt::AlignTop);
    auto *copy=new QVBoxLayout; copy->setSpacing(4); copy->addWidget(text(title,"metricTitle"));
    auto *numbers=new QHBoxLayout; numbers->setSpacing(6); auto *valueLabel=text(value,"number"); valueLabel->setObjectName("metricValue"); auto *totalLabel=text(total,"muted"); totalLabel->setObjectName("metricTotal"); numbers->addWidget(valueLabel); numbers->addWidget(totalLabel,1,Qt::AlignBottom); copy->addLayout(numbers);
    auto *change=text(trend,"trend"); change->setObjectName("metricTrend"); change->setProperty("tone",tone); copy->addWidget(change); row->addLayout(copy,1);
    auto *insight=new QVBoxLayout; insight->setSpacing(5); insight->setAlignment(Qt::AlignCenter);
    auto *share=text("—%","share"); share->setObjectName("metricShare"); share->setAlignment(Qt::AlignRight|Qt::AlignVCenter); insight->addWidget(share); share->hide(); // le pourcentage est dans la jauge
    auto *meter=new MiniBars(accent); meter->setObjectName("metricMeter"); insight->addWidget(meter); row->addLayout(insight,0); return f;
}
const QStringList types=[]{
    QStringList list;
    for(const auto &kind:weatherKinds)list<<kind.type;
    return list;
}();
QString typeIcon(const QString &type){
    if(type.contains("Camera"))return "camera";
    if(type.contains("Rain") || type.contains("Water") || type.contains("Humidity"))return "drop";
    if(type.contains("Wind") || type.contains("Anemometer"))return "anemometer";
    if(type.contains("Solar") || type.startsWith("Pyr"))return "sun";
    if(type=="Barometer")return "gauge";
    if(type=="Weather Station" || type.contains("Temperature"))return "thermometer";
    return "equipment";
}
QColor typeColor(const QString &type){
    static const QStringList palette{"#2f6fe0","#0ea5a4","#0284c7","#f59e0b","#7c3aed","#db2777"};
    return QColor(palette.at(qMax(0,types.indexOf(type))%palette.size()));
}
EquipmentStore inventory;
// Local, per-user journal. Preview mode never reads or writes the production file.
static QJsonArray previewReplacements;
static QString replacementPath(){
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/equipment-replacements.json";
}
static bool readReplacements(QJsonArray &events){
    if(qApp->property("oraclePreview").toBool()){events=previewReplacements;return true;}
    QFile file(replacementPath());
    if(!file.exists())return true;
    if(!file.open(QIODevice::ReadOnly))return false;
    auto doc=QJsonDocument::fromJson(file.readAll());
    if(!doc.isArray())return false;
    events=doc.array();
    return true;
}
static bool commitReplacement(const EquipmentRecord &oldDevice,const EquipmentRecord &next,bool reserve,
                              const QString &time,const std::function<bool()> &save, QWidget *parent){
    const auto path=replacementPath();
    const bool preview=qApp->property("oraclePreview").toBool();
    QLockFile lock(path+".lock");
    QJsonArray log;
    if((!preview && (!QDir().mkpath(QFileInfo(path).absolutePath()) || !lock.tryLock(500))) || !readReplacements(log)){
        QMessageBox::warning(parent,"Replacement history","Cannot open the local history. No replacement was made.");
        return false;
    }
    log.prepend(QJsonObject{{"date",time},{"old",oldDevice.serialNumber},{"new",next.serialNumber},
        {"station",oldDevice.stationName},{"id",oldDevice.stationId},{"type",oldDevice.storedType()},
        {"reason",oldDevice.status=="Online"?"Unavailable":oldDevice.status},
        {"source",reserve?"Central reserve":"On site"},{"user",AppSession::displayName()},
        {"technician",reserve?oldDevice.station:next.station}});
    QSaveFile output(path);
    if(!preview){
        const auto bytes=QJsonDocument(log).toJson(QJsonDocument::Compact);
        if(!output.open(QIODevice::WriteOnly)||output.write(bytes)!=bytes.size()||!output.flush()){
            QMessageBox::warning(parent,"Replacement history","Cannot write the local history. No replacement was made.");
            return false;
        }
    }
    if(!save())return false;
    if(preview)previewReplacements=log;
    else if(!output.commit())QMessageBox::warning(parent,"Replacement saved","Inventory updated, but the local history could not be saved.");
    return true;
}
static void replacementHistory(QWidget *parent){
    QJsonArray log;
    if(!readReplacements(log)){QMessageBox::warning(parent,"History","Unable to read local replacement history.");return;}
    QDialog d(parent);d.setWindowTitle("SkySense | Replacement history");d.resize(990,480);
    auto *layout=new QVBoxLayout(&d);
    layout->addWidget(new QLabel("Confirmed replacements on this PC", &d));
    auto *filter=new QLineEdit;filter->setPlaceholderText("Search by serial number, technician, date or station");
    layout->addWidget(filter);
    auto *grid=new QTableWidget(0,9);grid->setObjectName("replacementLog");
    grid->setHorizontalHeaderLabels({"Date","Station","Removed","Replacement","Reason","Source","Technician","Approved by","Equipment"});
    grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
    grid->setSelectionBehavior(QAbstractItemView::SelectRows);
    grid->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    grid->verticalHeader()->hide();grid->setAlternatingRowColors(true);layout->addWidget(grid,1);
    auto *count=new QLabel;layout->addWidget(count);
    auto render=[&]{
        grid->setRowCount(0);
        for(const auto &entry:log){
            auto e=entry.toObject();
            QStringList cells;
            for(auto key:{"date","station","old","new","reason","source","technician","user","type"})cells<<e.value(key).toString();
            cells[0]=QDateTime::fromString(cells[0],Qt::ISODate).toString("yyyy-MM-dd HH:mm:ss");
            if(!cells.join(" ").contains(filter->text().trimmed(),Qt::CaseInsensitive))continue;
            const int row=grid->rowCount();grid->insertRow(row);
            for(int i=0;i<cells.size();++i)grid->setItem(row,i,new QTableWidgetItem(cells[i]));
        }
        count->setText(QString("%1 of %2 replacements").arg(grid->rowCount()).arg(log.size()));
    };
    QObject::connect(filter,&QLineEdit::textChanged,&d,render);render();
    auto *back=new QPushButton("Back");layout->addWidget(back,0,Qt::AlignRight);
    QObject::connect(back,&QPushButton::clicked,&d,&QDialog::accept);d.exec();
}
const QVector<EquipmentRecord> &equipmentRecords=inventory.records();

QStringList inventoryTypes(){
    QStringList list=types;
    for(const auto &r:equipmentRecords)if(!list.contains(r.type,Qt::CaseInsensitive))list<<r.type;
    return list;
}
QString unitForType(const QString &type){return useUnit(type,{});}
QPixmap equipmentPhoto(const QString &encoded,const QString &type,const QSize &size)
{
    QPixmap photo;
    if(!encoded.isEmpty()) photo.loadFromData(QByteArray::fromBase64(encoded.toLatin1()),"PNG");
    if(!photo.isNull()) return photo.scaled(size,Qt::KeepAspectRatio,Qt::SmoothTransformation);
    QPixmap placeholder(size); placeholder.fill(Qt::transparent); // fond transparent : lisible en theme clair et sombre
    QPainter painter(&placeholder); painter.setRenderHint(QPainter::Antialiasing);
    const int side=qMin(size.width(),size.height())/2;
    painter.translate((size.width()-side)/2,(size.height()-side)/2);
    painter.scale(side/24.0,side/24.0);
    symbol(painter,typeIcon(type),AppTheme::dark()?typeColor(type).lighter(140):typeColor(type));
    return placeholder;
}

bool readEquipmentPhoto(const QString &path,QString *encoded,QString *error)
{
    if(QFileInfo(path).size()>20*1024*1024) { *error="Choose an image smaller than 20 MB."; return false; }
    QImageReader reader(path); reader.setAutoTransform(true);
    const QSize size=reader.size();
    if(!size.isValid() || qint64(size.width())*size.height()>60000000) { *error="Choose a valid image up to 60 megapixels."; return false; }
    reader.setScaledSize(size.scaled(QSize(1000,1000),Qt::KeepAspectRatio));
    QImage photo=reader.read();
    if(photo.isNull()) { *error="This image could not be opened. Choose a PNG, JPG or WebP image."; return false; }
    photo=photo.scaled(QSize(1000,1000),Qt::KeepAspectRatio,Qt::SmoothTransformation);
    QByteArray bytes; QBuffer buffer(&bytes); buffer.open(QIODevice::WriteOnly);
    if(!photo.save(&buffer,"PNG")) { *error="The image could not be prepared."; return false; }
    *encoded=QString::fromLatin1(bytes.toBase64());
    return true;
}

class EquipmentDialog final : public QDialog {
public:
    using QDialog::QDialog;
    bool dirty=false;
    void reject() override {
        if(dirty) {
            QMessageBox box(this); box.setWindowTitle("Unsaved equipment details");
            box.setText("Discard the changes in this form?");
            auto *discard=box.addButton("Discard changes",QMessageBox::DestructiveRole);
            auto *keep=box.addButton("Continue editing",QMessageBox::RejectRole);
            box.setDefaultButton(keep); box.setEscapeButton(keep); box.exec();
            if(box.clickedButton()!=discard) return;
        }
        QDialog::reject();
    }
};
bool showAddEquipmentDialog(QWidget *parent, EquipmentRecord *record, bool editing=false,
                            std::function<bool(const EquipmentRecord &)> save={})
{
    EquipmentDialog dialog(parent);
    dialog.setObjectName("addEquipmentDialog");
    const QString originalId=editing?record->id:QString();
    dialog.setWindowTitle(editing?"Edit Equipment — SkySense":"Add Equipment — SkySense");
    dialog.setWindowModality(Qt::WindowModal);
    dialog.setMinimumSize(620,560);
    dialog.resize(700,qMin(720,QApplication::primaryScreen()->availableGeometry().height()-70));
    dialog.setSizeGripEnabled(true);
    auto *layout=new QVBoxLayout(&dialog);
    layout->setContentsMargins(24,18,24,18);
    layout->setSpacing(12);

    const bool oracle=Connection::createInstance().isConnected();
    auto *header=new QHBoxLayout;
    header->setSpacing(16);
    header->addWidget(new Glyph(editing?"equipment":"plus",blue,54,true),0,Qt::AlignTop);
    auto *heading=new QVBoxLayout;
    heading->setSpacing(5);
    heading->addWidget(text(editing?"Edit Equipment":"Add Equipment","dialogTitle"));
    heading->addWidget(text(editing?"Update the identity, follow-up and status of this device."
                                   :"Register a new device and assign a technician.","dialogSubtitle"));
    header->addLayout(heading,1);
    layout->addLayout(header);

    auto *separator=new QFrame;
    separator->setProperty("role","dialogSeparator");
    separator->setFixedHeight(1);
    layout->addWidget(separator);

    QString generatedId = editing ? originalId : inventory.nextId();
    if (!editing && oracle) {
        QSqlQuery next(Connection::createInstance().database());
        if (!next.exec(QStringLiteral("SELECT SEQ_EQUIPEMENT.NEXTVAL FROM DUAL")) || !next.next()) {
            QMessageBox::critical(parent, "Equipment", "Unable to prepare a new equipment record. " + next.lastError().text());
            return false;
        }
        const qlonglong number=next.value(0).toLongLong();
        generatedId=QStringLiteral("EQP-%1").arg(number, 3, 10, QLatin1Char('0'));
    }
    auto *identifier=new QLineEdit(&dialog); identifier->setObjectName("equipmentIdentifier"); identifier->setMaxLength(30); identifier->hide();
    identifier->setText(generatedId);
    identifier->setClearButtonEnabled(!editing);
    auto *type=new Selector;
    type->setFixedHeight(46);
    type->setMinimumWidth(0);
    type->setObjectName("equipmentType"); type->addItems(inventoryTypes());
    type->setEditable(true);
    type->setInsertPolicy(QComboBox::NoInsert);
    type->setMaxVisibleItems(10);
    type->lineEdit()->setPlaceholderText("Select or type a device type");
    type->completer()->setFilterMode(Qt::MatchContains);
    type->completer()->setCompletionMode(QCompleter::PopupCompletion);
    auto *purpose=new Selector;
    purpose->setObjectName("equipmentIntendedUse");
    purpose->setEditable(true);
    purpose->setInsertPolicy(QComboBox::NoInsert);
    purpose->setMinimumWidth(0);
    purpose->setCompleter(nullptr);
    const QString customType="Enter another type...";
    const QString customUse="Enter another use...";
    auto enableCustomEntry=[&dialog](QComboBox *box,const QString &label){
        QObject::connect(box,&QComboBox::activated,&dialog,[box,label](int index){
            if(box->itemText(index)!=label)return;
            box->setCurrentIndex(-1);
            box->clearEditText();
            box->setFocus(Qt::OtherFocusReason);
        });
    };
    type->addItem(customType);
    enableCustomEntry(type,customType);
    enableCustomEntry(purpose,customUse);
    purpose->lineEdit()->setPlaceholderText("Select or describe its function");
    // SUIVRE (1,1) : chaque equipement est suivi par exactement un membre du personnel.
    auto *station=new Selector;
    station->setObjectName("equipmentFollower");
    station->setFixedHeight(46);
    station->setMinimumWidth(0);
    station->insertItem(0,"Select a technician",QVariant());
    QString followerLoadError;
    const QVector<EquipmentPersonChoice> followers=inventory.followers(&followerLoadError);
    for (const auto &person : followers) station->addItem(person.second,person.first);
    station->setEditable(false);
    station->setCurrentIndex(0);
    // A serialised device may be deployed at one station; the same type can
    // therefore appear at several stations with different serial numbers.
    auto *deploymentStation=new Selector;
    deploymentStation->setObjectName("equipmentStation");
    deploymentStation->setFixedHeight(46);
    deploymentStation->setMinimumWidth(0);
    deploymentStation->addItem("Central reserve / not deployed", QVariant());
    QString stationLoadError;
    const QVector<EquipmentStationChoice> stations=inventory.stations(&stationLoadError);
    for (const auto &site : stations) deploymentStation->addItem(site.second, site.first);
    deploymentStation->setEditable(false);
    deploymentStation->setCurrentIndex(0);
    auto *unit=new QLineEdit(unitForType(type->currentText()));
    unit->setReadOnly(true);
    auto *location=new QLineEdit;
    location->setObjectName("equipmentLocation");
    location->setMaxLength(150);
    location->setPlaceholderText("e.g. North tower, rooftop");
    auto *status=new Selector;
    status->setFixedHeight(46);
    status->setMinimumWidth(0);
    status->setObjectName("equipmentStatus"); status->addItems({"Online","Offline","Maintenance","Stored","Retired"});
    auto *availability=new Selector;
    availability->setFixedHeight(46);
    availability->setMinimumWidth(0);
    availability->setObjectName("equipmentAvailability");
    for(const QString &key:QStringList{"Affecté","En réserve","Indisponible"})
        availability->addItem(availabilityLabel(key),key);
    auto *model=new QLineEdit; model->setObjectName("equipmentModel"); model->setMaxLength(100);
    model->setPlaceholderText("e.g. Vaisala WXT536");
    auto *serial=new QLineEdit; serial->setObjectName("equipmentSerial"); serial->setMaxLength(80);
    serial->setPlaceholderText("e.g. WS536-78423");
    auto updateUse=[=](const QString &value){
        QSignalBlocker block(purpose);
        purpose->clear();
        purpose->addItem("Automatic");
        const auto choices=usesFor(value);
        purpose->addItems(choices);
        for(const auto &r:equipmentRecords)
            if(choices.isEmpty() && r.type.compare(value.simplified(),Qt::CaseInsensitive)==0 && !r.intendedUse.isEmpty() && purpose->findText(r.intendedUse)<0)
                purpose->addItem(r.intendedUse);
        purpose->addItem(customUse);
        purpose->setCurrentIndex(0);
        unit->setReadOnly(false);
        unit->setText(unitForType(value));
    };
    updateUse(type->currentText());
    QObject::connect(type,&QComboBox::currentTextChanged,&dialog,updateUse);
    QObject::connect(purpose,&QComboBox::currentTextChanged,&dialog,[=](const QString &value){
        if(value=="Automatic" || usesFor(type->currentText()).contains(value))
            unit->setText(useUnit(type->currentText(),value));
    });
    unit->setMaxLength(20);
    if(editing) {
        identifier->setText(record->id);
        identifier->setReadOnly(true);
        identifier->setToolTip("Device ID cannot be changed.");
        type->setCurrentText(record->type);
        if(!record->intendedUse.isEmpty())purpose->setCurrentText(record->intendedUse);
        unit->setText(record->unit);
        int followerIndex=record->personnelId>0?station->findData(record->personnelId):-1;
        if(followerIndex<0 && record->personnelId>0){
            // Preserve existing assignments when their owner has changed roles.
            station->addItem(record->station,record->personnelId);
            followerIndex=station->count()-1;
            station->setToolTip("Existing assignment. Select an active technician to reassign.");
        }else if(followerIndex<0)followerIndex=station->findText(record->station,Qt::MatchFixedString);
        station->setCurrentIndex(followerIndex>0?followerIndex:0);
        int deploymentIndex=record->stationId.isEmpty() ? 0 : deploymentStation->findData(record->stationId);
        if(deploymentIndex<0) deploymentIndex=deploymentStation->findText(record->stationName,Qt::MatchFixedString);
        deploymentStation->setCurrentIndex(deploymentIndex>=0?deploymentIndex:0);
        status->setCurrentText(record->status);
        availability->setCurrentIndex(qMax(0,availability->findData(record->availability.trimmed())));
        model->setText(record->model);
        serial->setText(record->serialNumber);
        location->setText(stationLocationLabel(record->location));
    }

    auto syncDeployment=[deploymentStation,availability,status](bool changedStock){
        QSignalBlocker blockAvailability(availability),blockStatus(status);
        if(changedStock && availability->currentData()=="En réserve")
            status->setCurrentText("Stored");
        const auto state=status->currentText();
        const bool reserve=state=="Stored", retired=state=="Retired";
        if(reserve)availability->setCurrentIndex(availability->findData("En réserve"));
        else if(state!="Online")availability->setCurrentIndex(availability->findData("Indisponible"));
        else if(availability->currentData()=="En réserve")availability->setCurrentIndex(availability->findData("Affecté"));
        availability->setEnabled(state=="Online");
        deploymentStation->setEnabled(!reserve && !retired);
        deploymentStation->setItemText(0,reserve?"Central reserve":"Not deployed");
        if(reserve || retired)deploymentStation->setCurrentIndex(0);
    };
    if(editing && record->readySpare())status->setCurrentText("Stored");
    syncDeployment(false);
    QObject::connect(status,&QComboBox::currentIndexChanged,&dialog,[=]{syncDeployment(false);});
    QObject::connect(availability,&QComboBox::currentIndexChanged,&dialog,[=]{syncDeployment(true);});
    for(auto *editor:{identifier,model,serial,location}) QObject::connect(editor,&QLineEdit::textEdited,&dialog,[&dialog]{dialog.dirty=true;});
    for(QComboBox *editor:{type,station,deploymentStation,status,availability}) QObject::connect(editor,&QComboBox::currentIndexChanged,&dialog,[&dialog]{dialog.dirty=true;});
    auto field=[](const QString &caption,QWidget *editor,const QString &hint=QString(),bool required=false) {
        auto *container=new QWidget;
        container->setObjectName("dialogField");
        auto *column=new QVBoxLayout(container);
        column->setContentsMargins(0,0,0,0);
        column->setSpacing(7);
        auto *label=text(required?caption+QString::fromUtf8("  *"):caption,"fieldLabel");
        label->setBuddy(editor);
        column->addWidget(label);
        editor->setMinimumHeight(46);
        column->addWidget(editor);
        auto *fieldError = new QLabel(container);
        fieldError->setObjectName(editor->objectName() + "Error");
        fieldError->setWordWrap(true);
        fieldError->setStyleSheet("color:#c03945;font-size:12px;");
        fieldError->hide();
        column->addWidget(fieldError);
        editor->setProperty("validationLabel", QVariant::fromValue<QObject *>(fieldError));
        if (auto *line = qobject_cast<QLineEdit *>(editor))
            QObject::connect(line, &QLineEdit::textChanged, fieldError, [fieldError] { fieldError->clear(); fieldError->hide(); });
        if (auto *combo = qobject_cast<QComboBox *>(editor))
            QObject::connect(combo, &QComboBox::currentIndexChanged, fieldError, [fieldError] { fieldError->clear(); fieldError->hide(); });
        if(!hint.isEmpty()) { auto *hintLabel=text(hint,"fieldHint"); hintLabel->setWordWrap(true); column->addWidget(hintLabel); }
        return container;
    };
    auto sectionHeader=[](const QString &icon,const QString &title,const QString &subtitle) {
        auto *row=new QHBoxLayout; row->setSpacing(12);
        row->addWidget(new Glyph(icon,blue,34,true),0,Qt::AlignTop);
        auto *copy=new QVBoxLayout; copy->setSpacing(2);
        copy->addWidget(text(title,"dialogSectionTitle"));
        auto *caption=text(subtitle,"fieldHint"); caption->setWordWrap(true); copy->addWidget(caption);
        row->addLayout(copy,1);
        return row;
    };
    auto *content=new QWidget;
    auto *contentLayout=new QVBoxLayout(content);
    contentLayout->setContentsMargins(0,0,6,0);
    contentLayout->setSpacing(14);

    // 1. Photo (facultative dans le schema).
    auto *photoCard=card("dialogSection");
    auto *photoCardLayout=new QVBoxLayout(photoCard); photoCardLayout->setContentsMargins(20,16,20,18); photoCardLayout->setSpacing(12);
    QString photoData=editing?record->photoBase64:QString();
    auto *photoRow=new QHBoxLayout; photoRow->setSpacing(18);
    auto *photoPreview=new QLabel; photoPreview->setObjectName("equipmentPhotoPreview");
    photoPreview->setFixedSize(156,124); photoPreview->setAlignment(Qt::AlignCenter);
    photoPreview->setStyleSheet("background:rgba(23,105,194,0.10);border:1px solid rgba(23,105,194,0.22);border-radius:10px;padding:6px;");
    photoRow->addWidget(photoPreview);
    auto *photoActions=new QVBoxLayout; photoActions->setSpacing(8);
    photoActions->addWidget(text("Equipment photo","dialogSectionTitle"));
    auto *photoHint=text("","fieldHint"); photoHint->setWordWrap(true); photoActions->addWidget(photoHint);
    auto *photoButtons=new QHBoxLayout;
    auto *choosePhoto=button("Choose photo","camera"); choosePhoto->setObjectName("chooseEquipmentPhoto");
    auto *removePhoto=button("Remove","delete"); removePhoto->setObjectName("removeEquipmentPhoto");
    photoButtons->addWidget(choosePhoto); photoButtons->addWidget(removePhoto); photoButtons->addStretch();
    photoActions->addLayout(photoButtons); photoActions->addStretch(); photoRow->addLayout(photoActions,1); photoCardLayout->addLayout(photoRow);
    auto refreshPhoto=[&photoData,photoPreview,photoHint,removePhoto,type]{
        photoPreview->setPixmap(equipmentPhoto(photoData,type->currentText(),QSize(142,110)));
        removePhoto->setEnabled(!photoData.isEmpty());
        photoHint->setText(photoData.isEmpty()?"Optional · PNG, JPG or WebP · Max 20 MB":"Photo attached");
    };
    refreshPhoto();
    QObject::connect(type,&QComboBox::currentTextChanged,&dialog,[refreshPhoto]{refreshPhoto();});
    QObject::connect(choosePhoto,&QPushButton::clicked,&dialog,[&dialog,&photoData,refreshPhoto]{
        const QString path=QFileDialog::getOpenFileName(&dialog,"Choose equipment photo",QString(),"Images (*.png *.jpg *.jpeg *.webp)");
        if(path.isEmpty()) return;
        QString encoded,error;
        if(!readEquipmentPhoto(path,&encoded,&error)) { QMessageBox::warning(&dialog,"Photo unavailable",error); return; }
        photoData=encoded; dialog.dirty=true; refreshPhoto();
    });
    QObject::connect(removePhoto,&QPushButton::clicked,&dialog,[&dialog,&photoData,refreshPhoto]{photoData.clear();dialog.dirty=true;refreshPhoto();});
    contentLayout->addWidget(photoCard);

    // 2. Identification.
    auto *identityCard=card("dialogSection");
    auto *identityLayout=new QVBoxLayout(identityCard); identityLayout->setContentsMargins(20,16,20,20); identityLayout->setSpacing(14);
    identityLayout->addLayout(sectionHeader("equipment","Identification","Use the serial number on the device."));
    auto *identityGrid=new QGridLayout; identityGrid->setHorizontalSpacing(18); identityGrid->setVerticalSpacing(14);
    identityGrid->addWidget(field("Serial number",serial,QString(),true),0,0);
    identityGrid->addWidget(field("Type",type,"Choose or enter a new type.",true),0,1);
    identityGrid->addWidget(field("Model",model,QString(),true),1,0);
    auto *specs=new QLineEdit;
    specs->setObjectName("equipmentSpecifications");
    specs->setMaxLength(80);
    const auto suffix=QRegularExpression(R"( \[([^\[\]]+)\]$)").match(model->text());
    if(suffix.hasMatch()){
        specs->setText(suffix.captured(1));
        model->setText(model->text().left(suffix.capturedStart()));
    }
    auto updateSpecHint=[=]{
        auto family=type->currentText().toLower();
        specs->setPlaceholderText(family.contains("battery")?"e.g. 12V 7Ah AGM":
            family.contains("camera")?"e.g. 4MP Wi-Fi or 2MP PoE":
            family.contains("lcd")?"e.g. 16x2 I2C (match the selected use)":
            family.contains("solar")?"e.g. 12V 50W":
            family.contains("power")?"e.g. 12V 2A":"e.g. RS485, Modbus or 4-20mA");
    };
    updateSpecHint();
    QObject::connect(type,&QComboBox::currentTextChanged,&dialog,[=]{specs->clear();updateSpecHint();});
    QObject::connect(specs,&QLineEdit::textEdited,&dialog,[&dialog]{dialog.dirty=true;});
    identityGrid->addWidget(field("Technical specifications",specs,"Optional. Saved with the model. Check remaining requirements with the supplier."),2,0,1,2);
    identityGrid->addWidget(field("Intended use",purpose,"Select a function or type your own."),1,1);
    for(auto *combo:{type,purpose}){
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        QObject::connect(combo->lineEdit(),&QLineEdit::textEdited,&dialog,[&dialog]{dialog.dirty=true;});
    }
    QObject::connect(unit,&QLineEdit::textEdited,&dialog,[&dialog]{dialog.dirty=true;});
    identityGrid->setAlignment(Qt::AlignTop);
    for(int i=0;i<identityGrid->count();++i) identityGrid->itemAt(i)->setAlignment(Qt::AlignTop);
    identityGrid->setColumnStretch(0,1); identityGrid->setColumnStretch(1,1);
    identityLayout->addLayout(identityGrid);
    contentLayout->addWidget(identityCard);

    // 3. Suivi et etat.
    auto *followCard=card("dialogSection");
    auto *followLayout=new QVBoxLayout(followCard); followLayout->setContentsMargins(20,16,20,20); followLayout->setSpacing(14);
    followLayout->addLayout(sectionHeader("user","Assignment and status","Assign one technician per device."));
    auto *followGrid=new QGridLayout; followGrid->setHorizontalSpacing(18); followGrid->setVerticalSpacing(14);
    const QString followerHint=followers.isEmpty()
        ?(followerLoadError.isEmpty()?QString("No active equipment or maintenance technician found."):followerLoadError)
        :QString("Active equipment and maintenance staff.");
    const QString stationHint=stations.isEmpty()
        ? (stationLoadError.isEmpty() ? QStringLiteral("No station is available yet.") : stationLoadError)
        : QStringLiteral("Required for assigned devices.");
    followGrid->addWidget(field("Responsible technician",station,followerHint,true),0,0);
    followGrid->addWidget(field("Station",deploymentStation,stationHint),0,1);
    followGrid->addWidget(field("Status",status,"Use Stored for a ready spare.",true),1,0);
    followGrid->addWidget(field("Availability",availability,
        "Stored items are held in reserve.",true),1,1);
    followGrid->addWidget(field("Unit",unit,"Adjust to the device specification."),2,0);
    followGrid->addWidget(field("Location",location,"Optional installation site."),2,1);
    followGrid->setAlignment(Qt::AlignTop);
    for(int i=0;i<followGrid->count();++i) followGrid->itemAt(i)->setAlignment(Qt::AlignTop);
    followGrid->setColumnStretch(0,1); followGrid->setColumnStretch(1,1);
    followLayout->addLayout(followGrid);
    contentLayout->addWidget(followCard);
    contentLayout->addStretch(1);
    auto *formScroll=new QScrollArea; formScroll->setWidgetResizable(true); formScroll->setFrameShape(QFrame::NoFrame); formScroll->setWidget(content); layout->addWidget(formScroll,1);

    auto *footer=new QHBoxLayout;
    footer->setSpacing(12);
    footer->addWidget(text(QString::fromUtf8("*  Required field"),"fieldHint"));
    footer->addStretch(1);
    auto *cancelButton=new QPushButton("Cancel");
    cancelButton->setObjectName("dialogCancelButton");
    cancelButton->setMinimumHeight(48);
    auto *saveButton=new QPushButton(editing?"Save Changes":"Add Equipment");
    saveButton->setObjectName("dialogSaveButton");
    saveButton->setProperty("primary",true);
    saveButton->setIcon(icon(editing?"check":"plus",Qt::white));
    saveButton->setIconSize(QSize(18,18));
    saveButton->setMinimumHeight(48);
    saveButton->setMinimumWidth(176);
    saveButton->setDefault(true);
    footer->addWidget(cancelButton);
    footer->addWidget(saveButton);
    layout->addLayout(footer);

    auto *validation=text("","fieldHint"); validation->setObjectName("validationMessage"); validation->setWordWrap(true); validation->setStyleSheet("color:#c03945;font-size:12px;"); layout->insertWidget(layout->count()-1,validation);
    QObject::connect(cancelButton,&QPushButton::clicked,&dialog,&QDialog::reject);
    for(auto *editor:{identifier,model,serial,location}) QObject::connect(editor,&QLineEdit::textChanged,validation,&QLabel::clear);
    QObject::connect(station,&QComboBox::currentIndexChanged,validation,&QLabel::clear);
    QObject::connect(deploymentStation,&QComboBox::currentIndexChanged,validation,&QLabel::clear);
    QObject::connect(availability,&QComboBox::currentIndexChanged,validation,&QLabel::clear);
    if(!editing) serial->setFocus();
    QObject::connect(saveButton,&QPushButton::clicked,&dialog,[&dialog,&photoData,identifier,model,specs,serial,location,originalId,validation,type,purpose,customType,customUse,station,deploymentStation,unit,status,availability,record,editing,save]{
        const QString idValue=identifier->text().trimmed().toUpper();
        const QString serialValue=serial->text().trimmed();
        auto showFieldError=[](QWidget *field, const QString &message) {
            if (auto *label=qobject_cast<QLabel *>(field->property("validationLabel").value<QObject *>())) { label->setText(message); label->show(); }
            field->setFocus();
        };
        if(serialValue.isEmpty()) { showFieldError(serial,"Serial number is required."); return; }
        if(!QRegularExpression("^[A-Za-z0-9][A-Za-z0-9._/-]{0,79}$").match(serialValue).hasMatch()) {
            showFieldError(serial,"Use letters, numbers, dots, hyphens, underscores or / only."); return;
        }
        if(model->text().trimmed().isEmpty()) { showFieldError(model,"Model is required."); return; }
        if(station->currentIndex()<=0) { showFieldError(station,"Select a technician."); return; }
        if(availability->currentData().toString()==QStringLiteral("Affecté") && deploymentStation->currentIndex()<=0) {
            showFieldError(deploymentStation,"Select a station."); return;
        }
        for(const auto &existing:equipmentRecords) {
            if(!editing && existing.id.compare(idValue,Qt::CaseInsensitive)==0) {
                validation->setText("The generated identifier is already used. Refresh the equipment list and retry.");
                identifier->setFocus(); identifier->selectAll();
                return;
            }
            if(existing.id!=originalId && existing.serialNumber.compare(serialValue,Qt::CaseInsensitive)==0) {
                showFieldError(serial,"This serial number already exists. Enter a unique serial number.");
                serial->selectAll();
                return;
            }
        }
        EquipmentRecord candidate;
        candidate.id=editing?originalId:idValue;
        candidate.type=canonicalType(type->currentText());
        if(candidate.type==customType){showFieldError(type,"Enter a device type.");return;}
        if(purpose->currentText().simplified()==customUse || (purpose->currentIndex()<0 && purpose->currentText().trimmed().isEmpty())){
            showFieldError(purpose,"Enter a use or select Automatic.");return;
        }
        for(const auto &existing:equipmentRecords)
            if(existing.type.compare(candidate.type,Qt::CaseInsensitive)==0){candidate.type=existing.type;break;}
        candidate.intendedUse=purpose->currentText().simplified();
        if(candidate.intendedUse.compare("Automatic",Qt::CaseInsensitive)==0)candidate.intendedUse.clear();
        if(candidate.type.isEmpty() || candidate.type.contains('|') || !candidate.type.contains(QRegularExpression("[\\p{L}\\p{N}]"))){
            showFieldError(type,"Enter a device type without the | separator.");return;
        }
        if(candidate.intendedUse.contains('|') || candidate.storedType().toUtf8().size()>50){
            showFieldError(purpose,"Shorten the type or use (50 bytes combined). Avoid |.");return;
        }
        candidate.station=station->currentIndex()>0?station->currentText():QString();
        candidate.personnelId=station->currentIndex()>0?station->currentData().toInt():0;
        candidate.stationId=deploymentStation->currentIndex()>0?deploymentStation->currentData().toString():QString();
        candidate.stationName=deploymentStation->currentIndex()>0?deploymentStation->currentText():QString();
        candidate.unit=unit->text().simplified(); candidate.updated=QDateTime::currentDateTime().toString(Qt::ISODate);
        candidate.status=status->currentText(); candidate.model=model->text().trimmed();
        QString spec=specs->text().simplified();
        if(!spec.isEmpty()){
            if(spec.contains('[')||spec.contains(']')){showFieldError(specs,"Avoid square brackets.");return;}
            candidate.model+=" ["+spec+"]";
        }
        if(candidate.model.toUtf8().size()>100){showFieldError(specs,"Shorten the model and specifications (100 bytes combined).");return;}
        if(candidate.type=="LCD Display"){
            const auto use=candidate.intendedUse.toLower(), full=candidate.model.toLower();
            if((use.contains("parallel") && full.contains("i2c")) || (use.contains("i2c") && full.contains("parallel")) ||
               (use.contains("16x2") && (full.contains("2004")||full.contains("20x4"))) ||
               (use.contains("20x4") && (full.contains("1602")||full.contains("16x2")))){
                showFieldError(specs,"Check the LCD size and interface against Intended use.");return;
            }
        }
        candidate.availability=availability->currentData().toString();
        candidate.serialNumber=serialValue;
        candidate.photoBase64=photoData;
        candidate.location=editing && !location->isModified()?record->location:location->text().trimmed();
        const QString check=validateEquipment({candidate});
        if(!check.isEmpty()) { validation->setText(check); return; }
        if(save && !save(candidate)) return;
        *record=candidate;
        dialog.accept();
    });
    return dialog.exec()==QDialog::Accepted;
}

class EquipmentDelegate final : public QStyledItemDelegate {
public:
    QPointer<SensorHealth> health;
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *p,const QStyleOptionViewItem &o,const QModelIndex &index) const override {
        p->save(); p->setClipRect(o.rect,Qt::IntersectClip); p->setRenderHint(QPainter::Antialiasing); QRect r=o.rect; int col=index.column();
        p->fillRect(r,AppTheme::brush(*p, o.state.testFlag(QStyle::State_Selected)?QColor("#e5f4ff"):Qt::white)); p->setPen(AppTheme::pen(*p, QColor("#e5eef9"))); p->drawLine(r.bottomLeft(),r.bottomRight());
        QFont font("Segoe UI"); font.setPixelSize(13); p->setFont(font); p->setPen(AppTheme::pen(*p, navy));
        EquipmentRecord data;
        const QString id=index.siblingAtColumn(1).data(Qt::UserRole).toString();
        for(const auto &record:equipmentRecords) if(record.id==id) { data=record; break; }
        const bool selected=o.state.testFlag(QStyle::State_Selected);
        if(col==0) {
            if(selected) p->fillRect(QRect(r.left(),r.top(),3,r.height()),AppTheme::brush(*p, blue));
            QRectF box(r.center().x()-8,r.center().y()-8,16,16); p->setPen(AppTheme::pen(*p, QPen(selected?blue:QColor("#8ca7d3"),1.3))); p->setBrush(AppTheme::brush(*p, selected?blue:Qt::white)); p->drawRoundedRect(box,3,3);
            if(selected) { p->translate(box.topLeft()); p->scale(16.0/24,16.0/24); symbol(*p,"check",Qt::white); }
        } else if(col==1) {
            const QString live=health && data.tracked() && data.stationName=="Station Ariana"
                ? health->signalFor(data.serialNumber) : QString();
            font.setBold(true); p->setFont(font);
            p->drawText(r.adjusted(10,0,-4,live.isEmpty()?0:-17),Qt::AlignVCenter,p->fontMetrics().elidedText(data.serialNumber,Qt::ElideMiddle,qMax(0,r.width()-14)));
            if(!live.isEmpty()) {
                font.setPixelSize(11); p->setFont(font);
                const QColor color=live=="Online"?QColor("#047857"):live=="Offline"?QColor("#be123c"):
                    live=="0 RPM"?QColor("#2563eb"):QColor("#a16207");
                p->setPen(AppTheme::pen(*p,AppTheme::dark()?color.lighter(185):color));
                p->drawText(r.adjusted(10,18,-4,0),Qt::AlignVCenter,live);
            }
        } else if(col==2) {
            const QColor tint=typeColor(data.type);
            const QRectF chip(r.left()+8,r.center().y()-16,32,32);
            QColor chipFill=tint; chipFill.setAlpha(AppTheme::dark()?60:30);
            QColor chipEdge=tint; chipEdge.setAlpha(AppTheme::dark()?120:70);
            p->setPen(QPen(chipEdge,1)); p->setBrush(chipFill); p->drawRoundedRect(chip,9,9);
            p->save(); p->translate(chip.left()+6,chip.top()+6); p->scale(20.0/24,20.0/24);
            symbol(*p,typeIcon(data.type),AppTheme::dark()?tint.lighter(140):tint); p->restore();
            const QRect textArea=r.adjusted(50,0,-4,0);
            font.setWeight(QFont::DemiBold); p->setFont(font); p->setPen(AppTheme::pen(*p, navy));
            if(data.model.trimmed().isEmpty()) p->drawText(textArea,Qt::AlignVCenter,p->fontMetrics().elidedText(data.type,Qt::ElideRight,textArea.width()));
            else {
                p->drawText(textArea.adjusted(0,4,0,-textArea.height()/2+2),Qt::AlignVCenter,p->fontMetrics().elidedText(data.type,Qt::ElideRight,textArea.width()));
                QFont small=font; small.setWeight(QFont::Normal); small.setPixelSize(11); p->setFont(small); p->setPen(AppTheme::pen(*p, muted));
                p->drawText(textArea.adjusted(0,textArea.height()/2,0,-4),Qt::AlignVCenter,QFontMetrics(small).elidedText(data.model,Qt::ElideRight,textArea.width()));
            }
        } else if(col==3) {
            const QString station=deploymentLabel(data);
            font.setBold(!data.stationName.trimmed().isEmpty()); p->setFont(font);
            p->setPen(AppTheme::pen(*p,data.stationName.trimmed().isEmpty()?muted:navy));
            p->drawText(r.adjusted(10,0,-5,0),Qt::AlignVCenter,QFontMetrics(font).elidedText(station,Qt::ElideRight,r.width()-18));
        } else if(col==4) { p->setPen(AppTheme::pen(*p, muted)); p->drawText(r.adjusted(10,0,0,0),Qt::AlignVCenter,data.unit.trimmed().isEmpty()?QString::fromUtf8("—"):data.unit);
        } else if(col==5) {
            const QDateTime when=QDateTime::fromString(data.updated,Qt::ISODate);
            if(!when.isValid()) { p->setPen(AppTheme::pen(*p, muted)); p->drawText(r.adjusted(10,0,0,0),Qt::AlignVCenter,QStringLiteral("Not recorded")); }
            else {
                const qint64 days=when.date().daysTo(QDate::currentDate());
                const QString age=days<=0?QStringLiteral("today"):days==1?QStringLiteral("yesterday"):QString("%1 days ago").arg(days);
                const QRect area=r.adjusted(10,0,-4,0);
                font.setWeight(QFont::DemiBold); p->setFont(font); p->setPen(AppTheme::pen(*p, navy));
                p->drawText(area.adjusted(0,4,0,-area.height()/2+2),Qt::AlignVCenter,QLocale(QLocale::English).toString(when.date(),"dd MMM yyyy"));
                QFont small=font; small.setWeight(QFont::Normal); small.setPixelSize(11); p->setFont(small); p->setPen(AppTheme::pen(*p, muted));
                p->drawText(area.adjusted(0,area.height()/2,0,-4),Qt::AlignVCenter,when.toString("HH:mm")+QString::fromUtf8("  ·  ")+age);
            }
        } else if(col==6) {
            const QString availability=data.effectiveAvailability();
            const bool reserve=availability==QStringLiteral("En réserve");
            const bool unavailable=availability==QStringLiteral("Indisponible");
            const QColor ink=reserve?QColor("#0f766e"):unavailable?QColor("#b45309"):QColor("#2563eb");
            const QColor fill=reserve?QColor("#ccfbf1"):unavailable?QColor("#fef3c7"):QColor("#dbeafe");
            const QRectF badge(r.center().x()-51,r.center().y()-13,102,26);
            p->setPen(AppTheme::pen(*p, Qt::NoPen)); p->setBrush(AppTheme::brush(*p, AppTheme::dark()?ink.darker(230):fill));
            p->drawRoundedRect(badge,13,13);
            font.setWeight(QFont::DemiBold); font.setPixelSize(11); p->setFont(font); p->setPen(AppTheme::pen(*p, AppTheme::dark()?ink.lighter(175):ink));
            p->drawText(badge.adjusted(5,0,-5,0),Qt::AlignCenter,availabilityLabel(availability));
        } else if(col==7) {
            const bool offline=data.displayStatus()=="Offline", maintenance=data.displayStatus()=="Maintenance" || !data.tracked();
            QRectF badge(r.center().x()-59,r.center().y()-14,118,28);
            QColor halo=offline?QColor("#ef4444"):maintenance?QColor("#d97706"):QColor("#16a34a");
            halo.setAlpha(qRound(10+19*equipmentStatusPulse));
            p->setPen(AppTheme::pen(*p, Qt::NoPen)); p->setBrush(AppTheme::brush(*p, halo)); p->drawRoundedRect(badge.adjusted(-2,-2,2,2),16,16);
            if(AppTheme::dark()) {
                const QColor ink=offline?QColor("#ffb7c1"):maintenance?QColor("#ffe09a"):QColor("#91f5c4");
                const QColor surface=offline?QColor("#452332"):maintenance?QColor("#40351e"):QColor("#143e35");
                QColor edge=ink;edge.setAlpha(110);
                p->setPen(QPen(edge,1));p->setBrush(surface);p->drawRoundedRect(badge,14,14);
                font.setWeight(QFont::DemiBold);p->setFont(font);p->setPen(ink);
            } else {
                p->setBrush(offline?QColor("#fee2e2"):maintenance?QColor("#fef3c7"):QColor("#dcfce7"));p->drawRoundedRect(badge,14,14);
                p->setPen(offline?QColor("#b91c1c"):maintenance?QColor("#92400e"):QColor("#15803d"));
            }
            const QColor led=offline?QColor("#ef4444"):maintenance?QColor("#f59e0b"):QColor("#22c55e");
            const QPointF ledCenter(badge.left()+14,badge.center().y());
            QColor glow=led; glow.setAlpha(qRound(40+90*equipmentStatusPulse));
            const QPen textPen=p->pen();
            p->setPen(Qt::NoPen); p->setBrush(glow); p->drawEllipse(ledCenter,3.5+2.5*equipmentStatusPulse,3.5+2.5*equipmentStatusPulse);
            p->setBrush(led); p->drawEllipse(ledCenter,3.5,3.5);
            p->setPen(textPen); p->drawText(badge.adjusted(20,0,-4,0),Qt::AlignCenter,data.displayStatus());
        }
        p->restore();
    }
};
enum class PdfExportScope { Cancelled, All, Selected, OutOfStock };

PdfExportScope choosePdfExportScope(QWidget *parent) {
    QDialog dialog(parent); dialog.setObjectName("equipmentExportScopeDialog"); dialog.setWindowTitle("Export equipment report"); dialog.setMinimumSize(510,270); dialog.setAttribute(Qt::WA_StyledBackground,true);
    dialog.setStyleSheet("QDialog#equipmentExportScopeDialog { background:#ffffff; color:#091b40; } QLabel#exportScopeTitle { color:#091b40; font-size:22px; font-weight:700; } QLabel#exportScopeHint { color:#5d77ad; font-size:13px; } QPushButton { min-height:38px; }");
    auto *layout=new QVBoxLayout(&dialog); layout->setContentsMargins(30,28,30,26); layout->setSpacing(12);
    auto *title=new QLabel("Export PDF"); title->setObjectName("exportScopeTitle"); layout->addWidget(title);
    layout->addSpacing(6); auto *buttons=new QHBoxLayout; buttons->setSpacing(10);
    auto *all=button("Export all","export",true); all->setObjectName("exportAllEquipmentButton");
    auto *selected=button("Select devices","",false); selected->setObjectName("chooseEquipmentForExportButton");
    auto *stock=button("Out of stock","",false); stock->setObjectName("exportOutOfStockButton");
    auto *cancel=button("Cancel","",false); cancel->setObjectName("cancelEquipmentExportScopeButton");
    buttons->addWidget(all,1); buttons->addWidget(selected,1); buttons->addWidget(stock,1); buttons->addWidget(cancel); layout->addLayout(buttons);
    PdfExportScope result=PdfExportScope::Cancelled;
    QObject::connect(all,&QPushButton::clicked,&dialog,[&]{result=PdfExportScope::All;dialog.accept();});
    QObject::connect(selected,&QPushButton::clicked,&dialog,[&]{result=PdfExportScope::Selected;dialog.accept();});
    QObject::connect(stock,&QPushButton::clicked,&dialog,[&]{result=PdfExportScope::OutOfStock;dialog.accept();});
    QObject::connect(cancel,&QPushButton::clicked,&dialog,&QDialog::reject);
    return dialog.exec()==QDialog::Accepted?result:PdfExportScope::Cancelled;
}

QVector<EquipmentRecord> chooseEquipmentForPdf(QWidget *parent,const QVector<EquipmentRecord> &records) {
    QDialog dialog(parent); dialog.setObjectName("exportEquipmentSelectionDialog"); dialog.setWindowTitle("Choose equipment for PDF export"); dialog.setMinimumSize(580,510); dialog.setAttribute(Qt::WA_StyledBackground,true);
    dialog.setStyleSheet("QDialog#exportEquipmentSelectionDialog { background:#ffffff; color:#091b40; } QListWidget { background:#ffffff; color:#17366f; border:1px solid #d7e5f7; border-radius:8px; padding:4px; } QListWidget::item { min-height:29px; padding:6px; } QListWidget::item:hover { background:#f1f7ff; } QListWidget::item:alternate { background:#f8fbff; }");
    auto *layout=new QVBoxLayout(&dialog); layout->setContentsMargins(28,24,28,24); layout->setSpacing(12);
    auto *title=text("Choose equipment for the PDF","sectionTitle"); title->setObjectName("exportSelectionTitle"); layout->addWidget(title);
    auto *hint=text("Select the equipment records to include. The report will contain only the selected equipment and its related monitoring profile.","smallMuted"); hint->setWordWrap(true); layout->addWidget(hint);
    auto *searchField=search("Search by serial number, type, model or location..."); searchField->setObjectName("exportEquipmentSearch"); searchField->setClearButtonEnabled(true); layout->addWidget(searchField);
    auto *list=new QListWidget; list->setObjectName("exportEquipmentSelectionList"); list->setAlternatingRowColors(true); list->setSelectionMode(QAbstractItemView::NoSelection); layout->addWidget(list,1);
    for(const auto &record:records) {
        const QString label=QString("%1  |  %2  |  %3  |  %4").arg(record.serialNumber,record.type,deploymentLabel(record),record.model);
        auto *item=new QListWidgetItem(label,list); item->setData(Qt::UserRole,record.id); item->setData(Qt::UserRole+1,(record.serialNumber+" "+record.type+" "+record.model+" "+record.stationName+" "+record.location).toLower());
        item->setFlags(Qt::ItemIsEnabled|Qt::ItemIsUserCheckable); item->setCheckState(Qt::Unchecked); item->setToolTip(record.serialNumber+" - "+record.status);
    }
    auto *selectionInfo=text("0 equipment selected","smallMuted"); selectionInfo->setObjectName("exportSelectionCount"); layout->addWidget(selectionInfo);
    auto *actions=new QHBoxLayout; auto *selectVisible=button("Select visible",""); selectVisible->setObjectName("selectVisibleEquipmentButton"); auto *clearSelection=button("Clear selection",""); clearSelection->setObjectName("clearExportSelectionButton"); auto *cancel=button("Cancel",""); cancel->setObjectName("cancelEquipmentExportButton"); auto *exportSelected=button("Export selected", "export",true); exportSelected->setObjectName("confirmSelectedEquipmentExportButton"); exportSelected->setEnabled(false);
    actions->addWidget(selectVisible); actions->addWidget(clearSelection); actions->addStretch(); actions->addWidget(cancel); actions->addWidget(exportSelected); layout->addLayout(actions);
    auto updateSelection=[&]{ int count=0; for(int i=0;i<list->count();++i) if(list->item(i)->checkState()==Qt::Checked) ++count; selectionInfo->setText(QString("%1 equipment selected").arg(count)); exportSelected->setEnabled(count>0); exportSelected->setText(count?QString("Export %1 selected").arg(count):"Export selected"); };
    QObject::connect(list,&QListWidget::itemChanged,&dialog,[&](QListWidgetItem *){updateSelection();});
    QObject::connect(searchField,&QLineEdit::textChanged,&dialog,[&](const QString &value){ const QString query=value.trimmed().toLower(); for(int i=0;i<list->count();++i) list->item(i)->setHidden(!query.isEmpty() && !list->item(i)->data(Qt::UserRole+1).toString().contains(query)); });
    QObject::connect(selectVisible,&QPushButton::clicked,&dialog,[&]{ for(int i=0;i<list->count();++i) if(!list->item(i)->isHidden()) list->item(i)->setCheckState(Qt::Checked); });
    QObject::connect(clearSelection,&QPushButton::clicked,&dialog,[&]{ for(int i=0;i<list->count();++i) list->item(i)->setCheckState(Qt::Unchecked); });
    QObject::connect(cancel,&QPushButton::clicked,&dialog,&QDialog::reject); QObject::connect(exportSelected,&QPushButton::clicked,&dialog,&QDialog::accept);
    if(dialog.exec()!=QDialog::Accepted) return {};
    QSet<QString> ids; for(int i=0;i<list->count();++i) if(list->item(i)->checkState()==Qt::Checked) ids.insert(list->item(i)->data(Qt::UserRole).toString());
    QVector<EquipmentRecord> selected; for(const auto &record:records) if(ids.contains(record.id)) selected.append(record); return selected;
}


class EquipmentTable final : public QTableWidget {
public:
    QString query, typeFilter, stationFilter, statusFilter;
    int sortColumn=1;
    bool ascending=true;
    std::function<void(const QString &)> changed;
    std::function<void()> selectionChanged;
    explicit EquipmentTable(SensorHealth *health=nullptr):QTableWidget(0,9) {
        setObjectName("equipmentTable");
        setHorizontalHeaderLabels({"","Serial no.","Type / model","Station","Unit","Updated","Availability","Saved status","Actions"});
        verticalHeader()->hide(); verticalHeader()->setDefaultSectionSize(52);
        horizontalHeader()->setFixedHeight(38);
        horizontalHeader()->setDefaultAlignment(Qt::AlignLeft|Qt::AlignVCenter);
        horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
        horizontalHeader()->setSectionsClickable(true);
        horizontalHeader()->setSortIndicatorShown(true);
        horizontalHeader()->setSortIndicator(1,Qt::AscendingOrder);
        auto *delegate=new EquipmentDelegate(this);
        delegate->health=health;
        setItemDelegate(delegate); setShowGrid(false);
        setSelectionMode(QAbstractItemView::SingleSelection); setSelectionBehavior(QAbstractItemView::SelectRows);
        setEditTriggers(QAbstractItemView::NoEditTriggers); setFocusPolicy(Qt::StrongFocus);
        setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed); setMinimumWidth(0);
        auto *statusAnimation=new QVariantAnimation(this); statusAnimation->setStartValue(0.0); statusAnimation->setKeyValueAt(.5,1.0);
        statusAnimation->setEndValue(0.0); statusAnimation->setDuration(2400); statusAnimation->setLoopCount(-1);
        statusAnimation->setEasingCurve(QEasingCurve::InOutSine);
        QObject::connect(statusAnimation,&QVariantAnimation::valueChanged,this,[this](const QVariant &value){equipmentStatusPulse=value.toReal(); viewport()->update();});
        statusAnimation->start();
        QObject::connect(horizontalHeader(),&QHeaderView::sectionClicked,this,[this](int column){
            if(column<1 || column>7) return;
            ascending=column==sortColumn?!ascending:true; sortColumn=column;
            horizontalHeader()->setSortIndicator(column,ascending?Qt::AscendingOrder:Qt::DescendingOrder);
            refresh();
        });
        QObject::connect(this,&QTableWidget::itemSelectionChanged,this,[this]{if(selectionChanged) selectionChanged();});
        QObject::connect(this,&QTableWidget::cellDoubleClicked,this,[this](int,int){editEquipment(selectedId());});
        refresh();
    }
    QString selectedId() const {
        const QModelIndexList rows=selectionModel()->selectedRows();
        const int row=rows.isEmpty() ? -1 : rows.first().row();
        return row>=0 && item(row,1) ? item(row,1)->data(Qt::UserRole).toString() : QString();
    }
    void refresh(const QString &preferredId=QString()) {
        const QString keep=preferredId.isEmpty()?selectedId():preferredId;
        const auto visible=filterEquipment(equipmentRecords,query,typeFilter,stationFilter,statusFilter,sortColumn,ascending);
        {
            QSignalBlocker block(this);
            setRowCount(0); setRowCount(visible.size());
            int selected=-1;
            for(int row=0;row<visible.size();++row) {
                const auto &r=visible[row];
                const QStringList fields{"",r.serialNumber,r.type,deploymentLabel(r),r.unit,r.updated,
                                         availabilityLabel(r.effectiveAvailability()),r.displayStatus(),""};
                for(int c=0;c<9;++c) {
                    auto *cell=new QTableWidgetItem(fields[c]);
                    cell->setToolTip(c==2 ? r.storedType()+" · "+r.model : fields[c]);
                    if(c==1) cell->setData(Qt::UserRole,r.id);
                    setItem(row,c,cell);
                }
                auto *actions=new QWidget;
                auto *layout=new QHBoxLayout(actions); layout->setContentsMargins(3,3,3,3); layout->setSpacing(4);
                layout->setAlignment(Qt::AlignCenter);
                for(const QString &name:{QString("edit"),QString("delete")}) {
                    auto *action=new QToolButton;
                    action->setObjectName(name=="edit"?"editEquipmentButton":"deleteEquipmentButton");
                    action->setIcon(icon(name,name=="edit"?blue:QColor("#e5484d")));
                    action->setFixedSize(30,30); action->setToolTip(name+" "+r.serialNumber);
                    action->setAccessibleName(name+" "+r.serialNumber);
                    const QString id=r.id;
                    QObject::connect(action,&QToolButton::clicked,this,[this,id,name]{
                        if(name=="edit") editEquipment(id); else deleteEquipment(id);
                    });
                    layout->addWidget(action);
                }
                layout->addStretch(); setCellWidget(row,8,actions);
                if(r.id==keep) selected=row;
            }
            if(selected>=0) selectRow(selected);
            else { clearSelection(); setCurrentCell(-1,-1); }
        }
        updateTableGeometry();
        if(selectionChanged) selectionChanged();
    }
    bool commit(const QVector<EquipmentRecord> &candidate,const QString &message,const QString &select=QString()) {
        QString error;
        if(!inventory.save(candidate,&error)) { QMessageBox::critical(this,"Changes were not saved",error); return false; }
        refresh(select);
        if(changed) changed(message);
        return true;
    }
    void addEquipment(const EquipmentRecord &r) {
        auto candidate=equipmentRecords; candidate.append(r);
        commit(candidate,r.serialNumber+" added and saved.",r.id);
    }
    void editEquipment(const QString &id) {
        const int index=findRecord(id); if(index<0) return;
        EquipmentRecord record=equipmentRecords[index];
        showAddEquipmentDialog(this,&record,true,[this,index,id](const EquipmentRecord &updated){
            auto candidate=equipmentRecords; candidate[index]=updated;
            return commit(candidate,updated.serialNumber+" updated and saved.",id);
        });
    }
    void deleteEquipment(const QString &id) {
        const int index=findRecord(id); if(index<0) return;
        const auto record=equipmentRecords[index];
        QMessageBox confirmation(this);
        confirmation.setObjectName("deleteEquipmentConfirmation");
        confirmation.setWindowTitle("Confirm equipment deletion");
        confirmation.setIcon(QMessageBox::Warning); confirmation.setTextFormat(Qt::RichText);
        confirmation.setIconPixmap(equipmentPhoto(record.photoBase64,record.type,QSize(110,96)));
        confirmation.setText(QString("<span style='font-size:16px;font-weight:700;color:#102448;'>Delete serial number %1?</span>").arg(record.serialNumber.toHtmlEscaped()));
        const auto row=[](const QString &label,const QString &value){
            return QString("<tr><td style='color:#5b6f8f;padding-right:14px;'>%1</td><td style='color:#14234b;font-weight:600;'>%2</td></tr>").arg(label,value.toHtmlEscaped());
        };
        confirmation.setInformativeText("<table>"+row("Type",record.type)+row("Model",record.model)+row("Serial number",record.serialNumber)
             +row("Station",deploymentLabel(record))+row("Status",record.status)+"</table>"
            "<p style='color:#b42318;margin-top:10px;'>This removes the equipment from the inventory. This action cannot be undone.</p>");
        auto *remove=confirmation.addButton("Delete equipment",QMessageBox::DestructiveRole);
        remove->setObjectName("confirmDeleteEquipmentButton");
        auto *cancel=confirmation.addButton("Keep equipment",QMessageBox::RejectRole);
        cancel->setObjectName("cancelDeleteEquipmentButton");
        confirmation.setStyleSheet(
            "QMessageBox{background:#ffffff;} QMessageBox QLabel{color:#173052;background:transparent;padding:3px;}"
            "QPushButton{min-height:36px;border-radius:8px;padding:0 18px;font-weight:600;}"
            "QPushButton#confirmDeleteEquipmentButton{color:white;background:#e5484d;border:1px solid #d9363e;}"
            "QPushButton#confirmDeleteEquipmentButton:hover{background:#d9363e;}"
            "QPushButton#cancelDeleteEquipmentButton{color:#334b70;background:#f6f9fe;border:1px solid #d0ddef;}"
            "QPushButton#cancelDeleteEquipmentButton:hover{background:#edf4fc;border-color:#adc4e1;}");
        confirmation.setDefaultButton(cancel); confirmation.setEscapeButton(cancel);
        confirmation.exec();
        if(confirmation.clickedButton()!=remove) return;
        auto candidate=equipmentRecords; candidate.removeAt(index);
        commit(candidate,record.serialNumber+" deleted. Inventory saved.");
    }
protected:
    void resizeEvent(QResizeEvent *e) override { QTableWidget::resizeEvent(e); updateTableGeometry(); }
private:
    int findRecord(const QString &id) const {
        for(int i=0;i<equipmentRecords.size();++i) if(equipmentRecords[i].id==id) return i;
        return -1;
    }
    void updateTableGeometry() {
        const int widths[]{32,130,160,134,65,155,110,126,86};
        const bool narrow=viewport()->width()<998;
        setColumnHidden(4,narrow); setColumnHidden(5,narrow);
        setColumnHidden(3,viewport()->width()<778);
        int total=0; for(int c=0;c<9;++c) if(!isColumnHidden(c)) total+=widths[c];
        const int extra=qMax(0,viewport()->width()-total);
        for(int c=0;c<9;++c) setColumnWidth(c,widths[c]+(c==2?(isColumnHidden(3)?extra:extra-extra/2):c==3?extra/2:0));
        setFixedHeight(40+qMax(2,qMin(rowCount(),15))*52+18); // toute la liste visible jusqu'a 15 equipements
    }
};

class EquipmentBarChart final : public QWidget {
    Q_PROPERTY(qreal reveal READ reveal WRITE setReveal)
    QString title;
    QVector<QPair<QString,int>> values;
    QColor accent;
    qreal animationProgress=0.0;
public:
    EquipmentBarChart(QString chartTitle, QVector<QPair<QString,int>> chartValues, QColor color, QWidget *parent=nullptr)
        : QWidget(parent), title(std::move(chartTitle)), values(std::move(chartValues)), accent(color) {
        setMinimumHeight(245); setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
        setAccessibleName(title);
        QStringList description;
        for (const auto &item : values) description << QString("%1: %2").arg(item.first).arg(item.second);
        setAccessibleDescription(description.join("; "));
        auto *animation=new QVariantAnimation(this); animation->setStartValue(0.0); animation->setEndValue(1.0);
        animation->setDuration(650); animation->setEasingCurve(QEasingCurve::OutCubic);
        QObject::connect(animation,&QVariantAnimation::valueChanged,this,[this](const QVariant &v){setReveal(v.toReal());});
        QTimer::singleShot(90,this,[animation]{animation->start();});
    }
    qreal reveal() const { return animationProgress; }
    void setReveal(qreal value) { animationProgress=qBound(0.0,value,1.0); update(); }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing); p.fillRect(rect(),AppTheme::brush(p,  Qt::transparent));
        QFont titleFont("Segoe UI",10,QFont::DemiBold); p.setFont(titleFont); p.setPen(AppTheme::pen(p, navy));
        p.drawText(QRectF(16,13,width()-32,24),Qt::AlignLeft|Qt::AlignVCenter,title);
        if (values.isEmpty()) {
            p.setPen(AppTheme::pen(p, muted)); p.drawText(rect().adjusted(12,46,-12,-12), Qt::AlignCenter, "No equipment data to display");
            return;
        }
        const int maximum=qMax(1, std::max_element(values.cbegin(),values.cend(),[](const auto &a,const auto &b){ return a.second<b.second; })->second);
        QFont small("Segoe UI"); small.setPixelSize(10); p.setFont(small);
        const qreal rowHeight=qMin(31.0,(height()-56.0)/qMax(1,values.size()));
        const qreal labelWidth=qMin(150.0,qMax(92.0,width()*.34));
        const qreal valueWidth=34.0, gap=10.0;
        const qreal barLeft=labelWidth+gap, barWidth=qMax(20.0,width()-barLeft-valueWidth-22.0);
        for(int i=0;i<values.size();++i) {
            const qreal y=47+i*rowHeight;
            QString label=values[i].first;
            QFontMetrics fm(small); while(label.size()>4 && fm.horizontalAdvance(label)>labelWidth-8) label.chop(1);
            if(label!=values[i].first) label+=QString::fromUtf8("…");
            p.setPen(AppTheme::pen(p, navy)); p.drawText(QRectF(16,y,labelWidth,rowHeight),Qt::AlignLeft|Qt::AlignVCenter,label);
            QRectF track(barLeft,y+rowHeight*.31,barWidth, rowHeight*.38);
            p.setPen(AppTheme::pen(p, Qt::NoPen)); p.setBrush(AppTheme::brush(p, QColor("#edf3fb"))); p.drawRoundedRect(track,5,5);
            QRectF r(track.left(),track.top(),track.width()*values[i].second/maximum*animationProgress,track.height());
            QLinearGradient fill(r.topLeft(),r.topRight()); fill.setColorAt(0,accent.lighter(112)); fill.setColorAt(1,accent);
            p.setBrush(AppTheme::brush(p, fill)); p.drawRoundedRect(r,5,5);
            p.setPen(AppTheme::pen(p, navy)); p.drawText(QRectF(track.right()+8,y,valueWidth,rowHeight),Qt::AlignRight|Qt::AlignVCenter,QString::number(values[i].second));
        }
    }
};

class EquipmentStatusRing final : public QWidget {
    Q_PROPERTY(qreal reveal READ reveal WRITE setReveal)
    int online=0,offline=0,maintenance=0,total=0;
    qreal animationProgress=0.0;
public:
    EquipmentStatusRing(int onlineCount,int offlineCount,int maintenanceCount,QWidget *parent=nullptr)
        : QWidget(parent),online(onlineCount),offline(offlineCount),maintenance(maintenanceCount),
          total(onlineCount+offlineCount+maintenanceCount) {
        setMinimumSize(208,190); setMaximumWidth(250); setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Expanding);
        setAccessibleName("Equipment status distribution");
        setAccessibleDescription(QString("%1 total: %2 online, %3 offline, %4 in maintenance")
                                 .arg(total).arg(online).arg(offline).arg(maintenance));
        auto *animation=new QVariantAnimation(this); animation->setStartValue(0.0); animation->setEndValue(1.0);
        animation->setDuration(850); animation->setEasingCurve(QEasingCurve::OutCubic);
        QObject::connect(animation,&QVariantAnimation::valueChanged,this,[this](const QVariant &v){setReveal(v.toReal());});
        QTimer::singleShot(60,this,[animation]{animation->start();});
    }
    qreal reveal() const { return animationProgress; }
    void setReveal(qreal value) { animationProgress=qBound(0.0,value,1.0); update(); }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        const qreal side=qMin(width()-20,height()-18), x=(width()-side)/2, y=(height()-side)/2;
        const QRectF ring(x,y,side,side); const qreal penWidth=qMax(13.0,side*.12);
        p.setPen(AppTheme::pen(p, QPen(QColor("#eaf0f8"),penWidth,Qt::SolidLine,Qt::RoundCap)));
        p.drawArc(ring,90*16,-360*16);
        if(total>0) {
            const int counts[]{online,offline,maintenance};
            const QColor colors[]{QColor("#18b878"),QColor("#ef5263"),QColor("#ed9b2f")};
            int start=90*16; const int full=qRound(360.0*16*animationProgress);
            int consumed=0;
            for(int i=0;i<3;++i) {
                const int span=(i==2?full-consumed:qRound(full*qreal(counts[i])/total)); consumed+=span;
                if(span<=0) continue;
                p.setPen(AppTheme::pen(p, QPen(colors[i],penWidth,Qt::SolidLine,Qt::RoundCap))); p.drawArc(ring,start,-span);
                start-=span;
            }
        }
        QFont numberFont("Segoe UI",22,QFont::Bold); p.setFont(numberFont); p.setPen(AppTheme::pen(p, QColor("#10284f")));
        p.drawText(QRectF(ring.left(),ring.center().y()-22,ring.width(),32),Qt::AlignCenter,QString::number(total));
        QFont caption("Segoe UI",9,QFont::DemiBold); p.setFont(caption); p.setPen(AppTheme::pen(p, QColor("#7183a0")));
        p.drawText(QRectF(ring.left(),ring.center().y()+9,ring.width(),20),Qt::AlignCenter,"TOTAL DEVICES");
    }
};

void showEquipmentStatistics(QWidget *parent, const QVector<EquipmentRecord> &records)
{
    QMap<QString,int> byStatus, byType, byStation, byAvailability;

    int attention=0,assigned=0,inReserve=0,unavailable=0,stale=0;
    for(const auto &record:records) {
        ++byStatus[record.displayStatus()]; ++byType[record.type];
        const QString availability=record.effectiveAvailability();
        ++byAvailability[availability];
        ++byStation[deploymentLabel(record)];
        const QString follower=record.station.section('\n',0,0).trimmed();
        if(!follower.isEmpty()) ++assigned;
        if(availability==QStringLiteral("En réserve")) ++inReserve;
        else if(availability==QStringLiteral("Indisponible")) ++unavailable;
        const EquipmentAssessment assessment=assessEquipment(record);
        if(assessment.needsReview) ++attention;
        if(record.tracked() && (assessment.daysSinceUpdate>=EquipmentUpdateReviewDays || assessment.daysSinceUpdate<0)) ++stale;
    }
    const auto pairs=[](const QMap<QString,int> &map) { QVector<QPair<QString,int>> result; for(auto it=map.cbegin();it!=map.cend();++it) result.append({it.key(),it.value()}); return result; };
    auto typeValues=pairs(byType);
    std::stable_sort(typeValues.begin(),typeValues.end(),[](const auto &a,const auto &b){return a.second>b.second;});
    if(typeValues.size()>6){
        int other=0;for(int i=5;i<typeValues.size();++i)other+=typeValues[i].second;
        typeValues.resize(5);typeValues.append({"Other types",other});
    }
    QVector<QPair<QString,int>> stationValues=pairs(byStation);
    std::sort(stationValues.begin(),stationValues.end(),[](const auto &a,const auto &b){return a.second==b.second?a.first<b.first:a.second>b.second;});
    if(stationValues.size()>6) {
        int other=0; for(int i=5;i<stationValues.size();++i) other+=stationValues[i].second;
        stationValues.resize(5); stationValues.append({QStringLiteral("Other stations"),other});
    }
    QDialog dialog(parent); dialog.setObjectName("equipmentStatisticsDialog"); dialog.setWindowTitle("Equipment insights | SkySense"); dialog.setMinimumSize(820,650); dialog.resize(980,720);
    auto *layout=new QVBoxLayout(&dialog); layout->setContentsMargins(26,22,26,22); layout->setSpacing(12);
    auto *heading=new QHBoxLayout; heading->addWidget(new Glyph("chart",blue,42,true));
    auto *headingCopy=new QVBoxLayout; headingCopy->setSpacing(2);
    headingCopy->addWidget(text("Equipment Insights","dialogTitle"));
    auto *intro=text("A live operational snapshot from the equipment records currently loaded.","subtitle"); intro->setWordWrap(true); headingCopy->addWidget(intro);
    heading->addLayout(headingCopy,1); layout->addLayout(heading);

    auto *hero=card("detail"); hero->setObjectName("equipmentInsightsHero");
    auto *heroLayout=new QHBoxLayout(hero); heroLayout->setContentsMargins(18,14,18,14); heroLayout->setSpacing(22);
    heroLayout->addWidget(new EquipmentStatusRing(byStatus.value("Online"),byStatus.value("Offline"),byStatus.value("Maintenance")),0,Qt::AlignVCenter);
    auto *legend=new QVBoxLayout; legend->setSpacing(10);
    legend->addWidget(text("In-service status","detailTitle"));
    const QStringList statusNames{"Online","Offline","Maintenance"};
    const int activeCount=byStatus.value("Online")+byStatus.value("Offline")+byStatus.value("Maintenance");
    const QColor statusColors[]{QColor("#18b878"),QColor("#ef5263"),QColor("#ed9b2f")};
    for(int i=0;i<statusNames.size();++i) {
        auto *row=new QHBoxLayout; row->setSpacing(8);
        auto *dot=new QLabel; dot->setFixedSize(10,10); dot->setStyleSheet(QString("background:%1;border-radius:5px;").arg(statusColors[i].name()));
        row->addWidget(dot); row->addWidget(text(statusNames[i],"body"),1);
        const int count=byStatus.value(statusNames[i]);
        auto *value=text(QString("%1  ·  %2%").arg(count).arg(!activeCount?0:qRound(100.0*count/activeCount)),"detailTitle");
        value->setAlignment(Qt::AlignRight|Qt::AlignVCenter); row->addWidget(value); legend->addLayout(row);
    }
    legend->addStretch();
    auto *statusSummary=text(records.isEmpty()?"Add equipment to start monitoring operational status."
        :QString("%1 to review · %2 stored · %3 retired").arg(attention).arg(inReserve).arg(byStatus.value("Retired")),"smallMuted");
    statusSummary->setWordWrap(true); legend->addWidget(statusSummary); heroLayout->addLayout(legend,1);
    auto *divider=new QFrame; divider->setFrameShape(QFrame::VLine); divider->setStyleSheet("color:#e5edf7;"); heroLayout->addWidget(divider);
    auto *insights=new QVBoxLayout; insights->setSpacing(7); insights->addWidget(text("Action overview","detailTitle"));
    const QString freshnessLine=QString("%1 overdue").arg(stale);
    const QString assignmentLine=QString("%1 assigned · %2 unassigned").arg(assigned).arg(qMax(0,records.size()-assigned));
    const QString availabilityLine=QString("%1 assigned  ·  %2 in reserve  ·  %3 unavailable")
        .arg(byAvailability.value(QStringLiteral("Affecté"))).arg(inReserve).arg(unavailable);
    for(const auto &item:QVector<QPair<QString,QString>>{{"Review queue",QString::number(attention)},
            {"Updates",freshnessLine},{"Stock availability",availabilityLine},{"Staff assignments",assignmentLine}}) {
        auto *tile=new QFrame; tile->setProperty("role","insightTile"); auto *tileLayout=new QVBoxLayout(tile); tileLayout->setContentsMargins(10,6,10,6); tileLayout->setSpacing(1);
        tileLayout->addWidget(text(item.first,"smallMuted")); tileLayout->addWidget(text(item.second,"detailTitle")); insights->addWidget(tile);
    }
    insights->addStretch(); heroLayout->addLayout(insights,1); layout->addWidget(hero);

    auto *charts=new QGridLayout; charts->setHorizontalSpacing(12); charts->setVerticalSpacing(12);
    auto *byTypeCard=card("detail"); auto *typeLayout=new QVBoxLayout(byTypeCard); typeLayout->setContentsMargins(12,10,12,12); typeLayout->addWidget(new EquipmentBarChart("Equipment by type",typeValues,QColor("#287bea")));
    auto *byStationCard=card("detail"); auto *stationLayout=new QVBoxLayout(byStationCard); stationLayout->setContentsMargins(12,10,12,12); stationLayout->addWidget(new EquipmentBarChart("Equipment by station · top 5",stationValues,QColor("#8560e8")));
    charts->addWidget(byTypeCard,0,0); charts->addWidget(byStationCard,0,1); charts->setColumnStretch(0,1); charts->setColumnStretch(1,1); layout->addLayout(charts,1);
    auto *footer=new QHBoxLayout; footer->addWidget(text("Counts reflect current records; no historical trend is inferred.","smallMuted"),1);
    auto *close=button("Close",""); close->setObjectName("closeEquipmentStatisticsButton"); footer->addWidget(close); layout->addLayout(footer);
    QObject::connect(close,&QPushButton::clicked,&dialog,&QDialog::accept); dialog.exec();
}



class EquipmentDetailsPanel final : public QFrame {
    Monitoring::Diagnostic *diagnostic=nullptr;
public:
    QPushButton *back=new QPushButton("←  Back");
    explicit EquipmentDetailsPanel(QWidget *parent=nullptr):QFrame(parent) {
        setObjectName("equipmentHealth"); setProperty("role","card");
        auto *box=new QVBoxLayout(this); box->setContentsMargins(14,12,14,12); box->setSpacing(10);
        back->setObjectName("backToEquipment");
        back->setCursor(Qt::PointingHandCursor);
        back->setToolTip("Close details and return to the equipment list");
        back->setAccessibleName("Back to equipment");
        back->setStyleSheet("QPushButton{background:#edf4ff;color:#1853ba;border:1px solid #c6dcfa;border-radius:8px;padding:7px 15px;font:600 13px 'Segoe UI';}QPushButton:hover,QPushButton:focus{background:#dceaff;border-color:#3575db;}");
        box->addWidget(back,0,Qt::AlignLeft);
        auto *banner=new QFrame; banner->setObjectName("equipmentDetailBanner");
        banner->setStyleSheet("QFrame#equipmentDetailBanner{background:qlineargradient(x1:0,y1:0,x2:1,y2:1,stop:0 #0b3a7a,stop:0.55 #0d6efd,stop:1 #17b6c8);border-radius:14px;}"
                              "QLabel#equipmentDetailTitle{color:white;font-size:20px;font-weight:700;background:transparent;}"
                              "QLabel#equipmentDetailSubtitle{color:rgba(255,255,255,0.82);background:transparent;}");
        auto *head=new QHBoxLayout(banner); head->setContentsMargins(18,14,18,14); head->setSpacing(14);
        bannerGlyph=new Glyph("thermometer",QColor("#7fd3ff"),50,true); head->addWidget(bannerGlyph);
        auto *copy=new QVBoxLayout; copy->setSpacing(1);
        auto *bannerTitle=text("Equipment details","sectionTitle"); bannerTitle->setObjectName("equipmentDetailTitle"); copy->addWidget(bannerTitle);
        subtitle=text("Select an equipment item to view its recorded details.","smallMuted"); subtitle->setObjectName("equipmentDetailSubtitle"); copy->addWidget(subtitle); head->addLayout(copy,1);
        state=text("No selection","smallMuted"); state->setObjectName("equipmentHealthStatus"); state->setProperty("role","equipmentStatus"); state->setAlignment(Qt::AlignCenter); state->setFixedSize(124,30);
        auto *statusGlow=new QGraphicsDropShadowEffect(state); statusGlow->setBlurRadius(14); statusGlow->setOffset(0,1); statusGlow->setColor(QColor(22,163,74,38)); state->setGraphicsEffect(statusGlow); head->addWidget(state);
        box->addWidget(banner);

        diagnostic=new Monitoring::Diagnostic(this); box->addWidget(diagnostic);

        cards=new QBoxLayout(QBoxLayout::TopToBottom); cards->setSpacing(12); box->addLayout(cards);
        auto *identity=card("detail"); identity->setObjectName("equipmentIdentityCard");
        auto *identityGrid=new QGridLayout(identity); identityGrid->setContentsMargins(12,10,12,10); identityGrid->setHorizontalSpacing(12); identityGrid->setVerticalSpacing(4);
        photoPreview=new QLabel;
        photoPreview->setObjectName("equipmentPhotoPreview");
        photoPreview->setAlignment(Qt::AlignCenter);
        photoPreview->setFixedSize(200,128);
        photoPreview->setStyleSheet("background:rgba(23,105,194,0.10);border:1px solid rgba(23,105,194,0.22);border-radius:8px;color:#5d77ad;padding:4px;");
        auto *photoRow=new QHBoxLayout; photoRow->setSpacing(12); photoRow->addWidget(photoPreview);
        photoCaption=text("Select an equipment item in the list to see its details.", "smallMuted");
        photoCaption->setWordWrap(true); photoRow->addWidget(photoCaption,1,Qt::AlignVCenter);
        identityGrid->addLayout(photoRow,0,0,1,2);
        const QStringList labels{"Serial no.","Type","Model","Station","Technician","Location","Unit","Availability","Status","Updated"};
        for(int i=0;i<labels.size();++i) {
            auto *name=text(labels[i],"smallMuted"); name->setFixedWidth(130); identityGrid->addWidget(name,i+1,0);
            identityValues << text(QString::fromUtf8("—"),"detailValue");
            if(i!=8) { QFont strong=identityValues.last()->font(); strong.setWeight(QFont::DemiBold); identityValues.last()->setFont(strong); } // la pastille de statut garde son style
            identityValues.last()->setTextFormat(Qt::PlainText);
            identityGrid->addWidget(identityValues.last(),i+1,1,i==8 ? Qt::Alignment(Qt::AlignLeft) : Qt::Alignment());
        }
        identityValues[8]->setProperty("role","equipmentStatus"); identityValues[8]->setAlignment(Qt::AlignCenter); identityValues[8]->setFixedSize(124,28);
        identityGrid->setColumnStretch(0,0); identityGrid->setColumnStretch(1,1);

        auto *recommendations=card("detail"); recommendations->setObjectName("equipmentRecommendationsCard");
        auto *recommendationLayout=new QVBoxLayout(recommendations); recommendationLayout->setContentsMargins(12,10,12,10); recommendationLayout->setSpacing(8);
        recommendationLayout->addWidget(text("Maintenance notes","detailTitle"));
        const QStringList titles{"Last update","Next step","Technician workload"};
        const QStringList glyphs{"calendar","bulb","user"};
        const QColor colors[]{QColor("#0d47a1"),QColor("#ffaf00"),QColor("#7a4fd6")};
        for(int i=0;i<titles.size();++i) {
            auto *row=new QHBoxLayout; row->setSpacing(10); row->addWidget(new Glyph(glyphs[i],colors[i],30,true),0,Qt::AlignTop);
            auto *copyRow=new QVBoxLayout; copyRow->setSpacing(1); copyRow->addWidget(text(titles[i],"detailTitle"));
            recommendationValues << text("—","recommendationCopy"); recommendationValues.last()->setWordWrap(true); copyRow->addWidget(recommendationValues.last());
            row->addLayout(copyRow,1); recommendationLayout->addLayout(row); recommendationLayout->addSpacing(6);
        }
        recommendationLayout->addStretch(1);
        cards->addWidget(identity);
        cards->addWidget(recommendations);
    }
    void setEquipment(const EquipmentRecord *value) {
        setVisible(value!=nullptr);
        selected=value?*value:EquipmentRecord{}; hasSelection=value; updatePanel();
        diagnostic->select(selected.serialNumber,selected.stationName,selected.status);

    }
protected:
    void resizeEvent(QResizeEvent *event) override {
        QFrame::resizeEvent(event);
        const bool compact=width()<900;
        cards->setDirection(compact ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
        cards->setStretch(0,compact?0:1);
        cards->setStretch(1,compact?0:1);
    }
private:
    void updatePanel() {
        if(!hasSelection) {
            subtitle->setText("Select an equipment item to view its recorded details."); state->setText("No selection");
            state->setProperty("tone","neutral"); identityValues[8]->setProperty("tone","neutral");
            state->style()->unpolish(state); state->style()->polish(state);
            identityValues[8]->style()->unpolish(identityValues[8]); identityValues[8]->style()->polish(identityValues[8]);
            photoPreview->setPixmap(QPixmap()); photoPreview->clear(); bannerGlyph->setSymbol("thermometer",QColor("#7fd3ff"));
            photoCaption->setText("Select an equipment item in the list to see its details.");
            for(QLabel *value:identityValues) value->setText("—");
            for(QLabel *value:recommendationValues) value->setText("—");
            return;
        }
        const EquipmentAssessment assessment=assessEquipment(selected);
        const QColor color=selected.displayStatus()=="Online"?QColor("#16a34a"):selected.status=="Offline"?QColor("#ef4444"):QColor("#d97706");
        const QString tone=selected.displayStatus()=="Online"?"online":selected.status=="Offline"?"offline":"maintenance";
        state->setText(selected.displayStatus()); state->setProperty("tone",tone); identityValues[8]->setProperty("tone",tone);
        state->style()->unpolish(state); state->style()->polish(state);
        identityValues[8]->style()->unpolish(identityValues[8]); identityValues[8]->style()->polish(identityValues[8]);
        if(auto *glow=qobject_cast<QGraphicsDropShadowEffect *>(state->graphicsEffect())) glow->setColor(QColor(color.red(),color.green(),color.blue(),42));
        const QDateTime updateDate=QDateTime::fromString(selected.updated,Qt::ISODate);
        const QString updateText=updateDate.isValid()?QLocale(QLocale::English).toString(updateDate,"dd MMM yyyy, HH:mm"):QStringLiteral("Not recorded");
        subtitle->setText(QString("%1  ·  %2").arg(selected.serialNumber,selected.type));
        const QColor tint=typeColor(selected.type);
        bannerGlyph->setSymbol(typeIcon(selected.type),tint.lighter(130));
        photoPreview->setStyleSheet(QString("background:rgba(%1,%2,%3,0.12);border:1px solid rgba(%1,%2,%3,0.30);border-radius:10px;padding:4px;")
                                        .arg(tint.red()).arg(tint.green()).arg(tint.blue()));
        photoCaption->setText(selected.photoBase64.isEmpty()
            ? QStringLiteral("No photo")
            : QStringLiteral("Device photo"));
        photoPreview->setPixmap(equipmentPhoto(selected.photoBase64,selected.type,QSize(188,116)));
        const QStringList identity{selected.serialNumber,selected.storedType(),selected.model,
            deploymentLabel(selected),
            selected.station.simplified().isEmpty()?QStringLiteral("Not assigned"):selected.station.simplified(),
            selected.location.isEmpty()?QStringLiteral("Not specified"):stationLocationLabel(selected.location),
            selected.unit.trimmed().isEmpty()?QStringLiteral("No unit"):selected.unit,
            availabilityLabel(selected.effectiveAvailability()),
            selected.displayStatus(),updateText};
        for(int i=0;i<identity.size();++i) identityValues[i]->setText(identity[i]);
        recommendationValues[0]->setText(assessment.freshness);
        recommendationValues[1]->setText(assessment.recommendation);
        const QString follower=selected.station.simplified();
        int followed=0; for(const auto &r:equipmentRecords) followed+=r.station.simplified()==follower;
        recommendationValues[2]->setText(follower.isEmpty()?QStringLiteral("No technician assigned.")
            :QString("%1 manages %2 device%3.").arg(follower).arg(followed).arg(followed>1?"s":""));
    }
    QLabel *subtitle=nullptr,*state=nullptr,*photoPreview=nullptr,*photoCaption=nullptr;
    Glyph *bannerGlyph=nullptr;
    QList<QLabel *> identityValues,recommendationValues;
    QBoxLayout *cards=nullptr;
    EquipmentRecord selected;
    bool hasSelection=false;
};
struct ReplacementCandidate {
    EquipmentRecord record;
    bool fromReserve=false;
};

using namespace EquipmentMarket;

void showProductResponse(QWidget *parent,const MarketOffer &offer)
{
    using namespace ReplacementView;
    QDialog proof(parent);
    proof.setWindowTitle("SkySense | "+offer.api);
    setup(proof,810,570);
    auto *box=new QVBoxLayout(&proof);box->setContentsMargins(20,18,20,18);box->setSpacing(12);
    box->addWidget(caption(offer.api,"name"));
    auto *context=caption(offer.retailer+"   /   Selected public fields from the product response");
    context->setWordWrap(true);box->addWidget(context);
    auto *line=new QHBoxLayout;
    auto *url=caption(offer.requestUrl.toString(QUrl::FullyEncoded),"accent");
    url->setWordWrap(true);url->setTextInteractionFlags(Qt::TextSelectableByMouse);
    line->addWidget(caption("GET","good"));line->addWidget(url,1);box->addLayout(line);
    auto *json=new QTextBrowser;
    json->setStyleSheet("QTextBrowser{background:#0d2343;color:#c3efff;border-radius:10px;padding:10px;font:13px 'Consolas';}");
    json->setPlainText(QString::fromUtf8(QJsonDocument(offer.product).toJson()));box->addWidget(json,1);
    auto *actions=new QHBoxLayout;
    auto *copy=action("Copy request URL");auto *done=action("Close",true);
    actions->addWidget(copy);actions->addStretch();actions->addWidget(done);box->addLayout(actions);
    QObject::connect(copy,&QPushButton::clicked,&proof,[=]{
        QApplication::clipboard()->setText(url->text());copy->setText("URL copied");
    });
    QObject::connect(done,&QPushButton::clicked,&proof,&QDialog::accept);
    proof.exec();
}

void showMarketOffersDialog(QWidget *parent,const EquipmentRecord &equipment,
                            const MarketSearchResult &result)
{
    using namespace ReplacementView;
    QDialog dialog(parent);dialog.setObjectName("marketDialog");
    dialog.setWindowTitle("SkySense | Compare suppliers");setup(dialog,1040,730);
    auto *layout=new QVBoxLayout(&dialog);layout->setContentsMargins(18,16,18,16);layout->setSpacing(11);
    layout->addWidget(heading("Compare suppliers",equipment.serialNumber+"    /    "+result.query+"    /    Checked "+result.checkedAt));
    auto *sources=new QComboBox;
    sources->setObjectName("marketSuppliers");
    sources->setAccessibleName("Filter by supplier");
    sources->setMinimumHeight(36);
    sources->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    sources->addItem(QString("All suppliers · %1 catalogues").arg(shops.size()));
    for(const auto &shop:shops){
        int count=0,stock=0;
        for(const auto &o:result.offers)if(o.retailer==shop.name){++count;if(o.available)++stock;}
        QString label=shop.name+QString("   ·   %1 offers   ·   %2 in stock").arg(count).arg(stock);
        if(result.failed.contains(shop.name))label+=count?"   ·   Partial results":"   ·   Incomplete search";
        sources->addItem(label,shop.name);
    }
    auto *line=new QHBoxLayout;
    line->addWidget(sources,1);
    line->addWidget(caption("TND · Delivery excluded · Confirm stock before ordering"));
    layout->addLayout(line);
    if(!result.offers.isEmpty() && profileFor(equipment).use==Use::BackupBattery){
        auto *note=caption("Battery candidates only. Include voltage and capacity in Model to filter by V and Ah. Verify charger compatibility.","warning");
        note->setWordWrap(true);
        layout->addWidget(note);
    }
    if(!result.offers.isEmpty() && profileFor(equipment).use==Use::Display &&
       lcdFormats(equipment.model+" "+equipment.intendedUse).isEmpty()){
        auto *note=caption("LCD alternatives only. Set the size and interface in Intended use to narrow the results.","warning");
        note->setWordWrap(true);
        layout->addWidget(note);
    }
    if(!result.failed.isEmpty()){
        auto *partial=caption("Incomplete search: "+result.failed.join(", "),"warning");
        partial->setWordWrap(true);layout->addWidget(partial);
    }
    if(result.offers.isEmpty()){
        auto *empty=panel();auto *v=new QVBoxLayout(empty);v->addStretch();
        v->addWidget(caption("No matching offers","name"),0,Qt::AlignCenter);
        auto *reason=caption("No matching product was found in the catalogues that responded. Check the model or try again later.");
        reason->setWordWrap(true);reason->setAlignment(Qt::AlignCenter);v->addWidget(reason);v->addStretch();
        layout->addWidget(empty,1);
        auto *close=action("Back",true);layout->addWidget(close,0,Qt::AlignRight);
        QObject::connect(close,&QPushButton::clicked,&dialog,&QDialog::accept);dialog.exec();return;
    }
    auto *toolbar=new QHBoxLayout;
    auto *inStock=new QCheckBox("In stock only");inStock->setCursor(Qt::PointingHandCursor);
    inStock->setStyleSheet("QCheckBox{color:#264168;font:600 12px 'Segoe UI';spacing:6px;}");
    auto *order=new QComboBox;order->addItems({"Best match","Lowest fixed price"});order->setAccessibleName("Sort offers");
    auto *count=caption("","accent");
    toolbar->addWidget(inStock);toolbar->addStretch();
    toolbar->addWidget(count);toolbar->addSpacing(5);toolbar->addWidget(order);layout->addLayout(toolbar);
    auto *panels=new QHBoxLayout;panels->setSpacing(10);
    auto *list=choices("marketReplacementOffers");list->setAccessibleName("Supplier offers");
    auto *details=reader();details->setObjectName("supplierDetails");
    panels->addWidget(list,10);panels->addWidget(details,11);layout->addLayout(panels,1);
    auto *buttons=new QHBoxLayout;
    auto *close=action("Back"),*copy=action("Copy link"),*visit=action("View product",true),*api=action("API response");
    api->setObjectName("supplierApiResponse");api->setIcon(icon("gear"));visit->setIcon(icon("external",Qt::white));
    auto *contact=action("Contact");
    buttons->addWidget(close);buttons->addWidget(api);buttons->addStretch();buttons->addWidget(contact);buttons->addWidget(copy);buttons->addWidget(visit);layout->addLayout(buttons);

    auto selected=[&]() -> const MarketOffer * {
        const auto *item=list->currentItem();
        return item?&result.offers.at(item->data(Qt::UserRole).toInt()):nullptr;
    };
    auto describe=[&]{
        const auto *o=selected();copy->setText("Copy link");
        for(auto *b:{copy,visit,api,contact})b->setEnabled(o!=nullptr);
        if(!o){details->setPlainText("No offer matches this filter. Select All suppliers or clear In stock only.");return;}
        visit->setText(o->orderable?"Order on site":"View product");
        visit->setToolTip(o->url.toDisplayString());
        contact->setToolTip(o->contactUrl.toDisplayString());
        const bool best=o==&result.offers.first() && o->available && o->fit==0;
        const auto statusColor=o->available?(AppTheme::dark()?"#68deb9":"#057357"):(AppTheme::dark()?"#ffce83":"#994516");
        QString html="<span style='font-weight:600;color:"+QString(statusColor)+"'>"+o->snippet.toHtmlEscaped()+"</span> &nbsp; / &nbsp; "+o->retailer.toHtmlEscaped()
            +"<p style='margin:8px 0;font-size:17px;font-weight:700'>"+o->title.toHtmlEscaped()+"</p>"
            "<span style='font-size:22px;font-weight:700'>"+o->price.toHtmlEscaped()+"</span> &nbsp; "+o->match.toHtmlEscaped();
        if(best)html+=section("Why this offer?",o->millimes?
            "In stock with the lowest fixed price among the closest available matches.":"Closest available match. Confirm the final price with the supplier.");
        html+=section("Pickup availability",o->branches.isEmpty()?
            QString("Branch stock not confirmed. Call before travelling."):o->branches.join("  •  "));
        html+=section("Ordering",o->orderable?"Online ordering indicated. Complete the purchase on the supplier website.":
            o->snippet=="Out of stock"?"Out of stock. Ask about restocking.":"Check ordering options with the supplier.");
        html+=section("Website",o->url.host());
        html+=section("Before ordering",o->check);
        html+=section(o->retailer+"   /   Supplier contact",o->contact);
        if(!o->description.isEmpty())html+=section("Seller description",o->description);
        details->setHtml(ReplacementView::body(html));details->verticalScrollBar()->setValue(0);
    };
    auto fill=[&] {
        QSignalBlocker block(list);list->clear();
        const int supplier=sources->currentIndex()-1;
        QVector<int> indices;
        for(int i=0;i<result.offers.size();++i){
            const auto &o=result.offers[i];
            if(supplier>=0 && supplier<shops.size() && o.retailer!=shops[supplier].name)continue;
            if(inStock->isChecked()&&!o.available)continue;
            indices<<i;
        }
        if(order->currentIndex()==1)std::stable_sort(indices.begin(),indices.end(),[&](int a,int b){
            if(result.offers[a].available!=result.offers[b].available)return result.offers[a].available;
            const auto x=result.offers[a].millimes,y=result.offers[b].millimes;
            return x>0 && (!y || x<y);
        });
        for(int i:indices){
            const auto &o=result.offers[i];
            const bool best=i==0 && o.available && o.fit==0;
            auto *row=append(list,o.retailer,o.price,o.title,o.snippet,best?"Reference listed":o.match,o.available,best);
            row->setData(Qt::UserRole,i);
        }
        count->setText(QString("%1 offer%2").arg(indices.size()).arg(indices.size()==1?"":"s"));
        if(list->count())list->setCurrentRow(0);
        list->scrollToTop();describe();
    };
    QObject::connect(sources,&QComboBox::currentIndexChanged,&dialog,fill);
    QObject::connect(order,&QComboBox::currentIndexChanged,&dialog,fill);
    QObject::connect(inStock,&QCheckBox::toggled,&dialog,fill);
    QObject::connect(list,&QListWidget::currentRowChanged,&dialog,describe);
    QObject::connect(api,&QPushButton::clicked,&dialog,[&]{if(auto *o=selected())showProductResponse(&dialog,*o);});
    QObject::connect(copy,&QPushButton::clicked,&dialog,[&]{
        if(auto *o=selected()){QApplication::clipboard()->setText(o->url.toString());copy->setText("Link copied");}
    });
    QObject::connect(contact,&QPushButton::clicked,&dialog,[&]{
        if(auto *o=selected())if(!QDesktopServices::openUrl(o->contactUrl))
            QMessageBox::warning(&dialog,"Contact",o->contactUrl.toString());
    });
    QObject::connect(visit,&QPushButton::clicked,&dialog,[&]{
        if(auto *o=selected())if(!QDesktopServices::openUrl(o->url))
            QMessageBox::warning(&dialog,"Product page","Use Copy link to open the page manually.");
    });
    QObject::connect(close,&QPushButton::clicked,&dialog,&QDialog::accept);
    fill();dialog.exec();
}

void showSensorCatalogue(QWidget *parent,EquipmentRecord device)
{
    QString error;
    const auto result=searchMarketForReplacement(device,parent,&error);
    if(!error.isEmpty()) QMessageBox::warning(parent,"Suppliers",error);
    else if(!result.query.isEmpty()) showMarketOffersDialog(parent,device,result);
}

QVector<ReplacementCandidate> replacementCandidatesFor(const EquipmentRecord &equipment)
{
    QVector<ReplacementCandidate> available;
    const auto atStation=compatibleStationReplacements(equipmentRecords,equipment);
    for(const auto &candidate:atStation) available.append({candidate,false});

    const auto inReserve=compatibleReserveReplacements(equipmentRecords,equipment);
    for(const auto &candidate:inReserve) available.append({candidate,true});
    return available;
}

void showReplacementDialog(QWidget *parent, EquipmentRecord equipment,
                           const std::function<bool(const ReplacementCandidate &)> &applyReplacement)
{
    using namespace ReplacementView;
    QDialog dialog(parent);dialog.setObjectName("replacementEquipmentDialog");
    dialog.setWindowTitle("Find replacement — "+equipment.serialNumber);
    const auto candidates=replacementCandidatesFor(equipment);
    const int reserveCount=int(std::count_if(candidates.cbegin(),candidates.cend(),[](const auto &c){return c.fromReserve;}));
    const int localCount=int(candidates.size())-reserveCount;
    setup(dialog,922,candidates.isEmpty()?555:650);
    auto *layout=new QVBoxLayout(&dialog);layout->setContentsMargins(18,16,18,16);layout->setSpacing(12);
    const auto station=equipment.stationName.isEmpty()?QString("Unassigned"):equipment.stationName;
    layout->addWidget(heading("Find replacement",equipment.serialNumber+"    /    "+station));
    auto *source=panel();source->setObjectName("replacementSourceCard");
    auto *sourceLine=new QHBoxLayout(source);sourceLine->setContentsMargins(16,11,16,11);sourceLine->setSpacing(12);
    sourceLine->addWidget(new Glyph(typeIcon(equipment.type),blue,40,true));
    auto *spec=new QVBoxLayout;spec->setSpacing(3);
    spec->addWidget(caption("Device to replace","muted"));
    const QString description=equipment.storedType()+"   /   "+equipment.model+(equipment.unit.trimmed().isEmpty()?"":"   /   "+equipment.unit);
    auto *model=caption(description,"heading");model->setWordWrap(true);model->setToolTip(description);
    spec->addWidget(model);sourceLine->addLayout(spec,1);
    auto *status=caption(equipment.status+" · "+availabilityLabel(equipment.effectiveAvailability()),"warning");
    if(equipment.status=="Offline")status->setStyleSheet("color:#b02744;background:#ffe6ec;border-radius:8px;padding:6px 12px;font:600 12px 'Segoe UI';");
    sourceLine->addWidget(status);layout->addWidget(source);
    auto *stockRow=new QHBoxLayout;stockRow->setSpacing(12);
    auto stockCard=[&](QString symbol,QString title,QString hint,int n){
        auto *box=panel();auto *row=new QHBoxLayout(box);row->setContentsMargins(16,14,16,14);row->setSpacing(12);
        row->addWidget(new Glyph(symbol,n?QColor("#008e70"):QColor("#517099"),38,true));
        auto *info=new QVBoxLayout;info->setSpacing(3);
        info->addWidget(caption(title,"heading"));
        auto *detail=caption(hint);detail->setWordWrap(true);info->addWidget(detail);row->addLayout(info,1);
        row->addWidget(caption(QString::number(n),"count"));stockRow->addWidget(box,1);
    };
    stockCard("pin","At this station","Matching devices in use",localCount);
    stockCard("equipment","Central reserve","Ready to assign",reserveCount);
    layout->addLayout(stockRow);
    auto *market=action("Compare suppliers",candidates.isEmpty());
    market->setIcon(icon("search",candidates.isEmpty()?QColor(Qt::white):blue));
    market->setObjectName("searchMarketReplacementButton");
    market->setToolTip("Search Tunisian catalogues by model and function");
    QObject::connect(market,&QPushButton::clicked,&dialog,[&dialog,equipment]{showSensorCatalogue(&dialog,equipment);});
    auto *actions=new QHBoxLayout;
    auto *cancel=action("Close");QObject::connect(cancel,&QPushButton::clicked,&dialog,&QDialog::reject);
    actions->addWidget(cancel);actions->addStretch();actions->addWidget(market);
    if(candidates.isEmpty()){
        auto *empty=panel();auto *content=new QVBoxLayout(empty);content->setContentsMargins(18,10,18,10);
        content->setSpacing(7);content->addStretch();
        content->addWidget(new Glyph("search",QColor("#1b60d5"),46,true),0,Qt::AlignCenter);
        auto *headline=caption("Out of stock","name");headline->setObjectName("stockShortage");
        content->addWidget(headline,0,Qt::AlignCenter);
        auto *explanation=caption("No online match at this station or in reserve.");
        explanation->setWordWrap(true);explanation->setAlignment(Qt::AlignCenter);
        content->addWidget(explanation);
        auto *next=caption("Compare Tunisian suppliers by model and function","accent");
        next->setAlignment(Qt::AlignCenter);content->addWidget(next);content->addStretch();
        layout->addWidget(empty,1);layout->addLayout(actions);dialog.exec();return;
    }
    auto *sectionLine=new QHBoxLayout;
    sectionLine->addWidget(caption("Internal matches","heading"));sectionLine->addStretch();
    sectionLine->addWidget(caption("Same type, use, model, specifications and unit"));
    layout->addLayout(sectionLine);
    auto *split=new QHBoxLayout;split->setSpacing(10);
    auto *list=choices("replacementList");list->setAccessibleName("Matching devices");
    for(const auto &candidate:candidates){
        const auto &r=candidate.record;
        auto *row=append(list,r.serialNumber,candidate.fromReserve?"Reserve":"On site",r.model,r.displayStatus(),
            candidate.fromReserve?"Ready to assign":"Already assigned",true);
        row->setData(Qt::UserRole,r.id);
    }
    split->addWidget(list,10);
    auto *details=reader();details->setObjectName("replacementCandidateCard");split->addWidget(details,11);
    layout->addLayout(split,1);
    auto *confirm=action("Use selected unit",true);
    confirm->setIcon(icon("replace",Qt::white));confirm->setObjectName("confirmReplacementButton");
    actions->addWidget(confirm);layout->addLayout(actions);
    auto updateCandidate=[&](int row) {
        confirm->setEnabled(row>=0 && row<candidates.size());
        if(!confirm->isEnabled()){details->clear();return;}
        const auto &choice=candidates[row];const auto &r=choice.record;
        const QString actionText=choice.fromReserve?"Assign from reserve":"Use on-site device";
        confirm->setText(actionText);
        QString html="<span style='font-size:18px;font-weight:700'>"+r.serialNumber.toHtmlEscaped()+"</span>";
        html+=section("Matching specifications",r.type+"   /   "+r.model+(r.unit.trimmed().isEmpty()?"":"   /   "+r.unit));
        html+=section("After confirmation",choice.fromReserve?
            r.serialNumber+" will leave central reserve and be assigned to "+station+".":
            r.serialNumber+" is already assigned to "+station+". Check that it can cover both needs. No spare will be issued.");
        html+=section("Original device",equipment.serialNumber+" will leave the station and be marked Unavailable for maintenance.");
        details->setHtml(ReplacementView::body(html));details->verticalScrollBar()->setValue(0);
    };
    QObject::connect(list,&QListWidget::currentRowChanged,&dialog,updateCandidate);
    list->setCurrentRow(reserveCount?localCount:0);

    QObject::connect(confirm,&QPushButton::clicked,&dialog,[&]{
        const int row=list->currentRow(); if(row<0) return;
        const ReplacementCandidate selectedCandidate=candidates[row];
        const QString message=selectedCandidate.fromReserve?
            QString("Assign %1 to %2 from reserve?").arg(selectedCandidate.record.serialNumber,station):
            QString("Use %1, already assigned at %2?").arg(selectedCandidate.record.serialNumber,station);
        QMessageBox review(QMessageBox::Question,"Confirm replacement",message,QMessageBox::Yes|QMessageBox::Cancel,&dialog);
        review.setInformativeText(equipment.serialNumber+" will be unassigned from this station and marked Unavailable for maintenance.");
        review.setDefaultButton(QMessageBox::Cancel);
        if(review.exec()!=QMessageBox::Yes)return;
        if(!applyReplacement(selectedCandidate)) return;
        QMessageBox confirmation(&dialog); confirmation.setWindowTitle("Replacement saved");
        confirmation.setText(selectedCandidate.fromReserve
            ? selectedCandidate.record.serialNumber+" was assigned from reserve."
            : selectedCandidate.record.serialNumber+" is already online at the station and was selected as replacement.");
        confirmation.setInformativeText(equipment.serialNumber+" remains in the inventory and is marked for maintenance.");
        confirmation.exec(); dialog.accept();
    });
    dialog.exec();
}
class ReportCalendar final : public QCalendarWidget {
protected:
    void paintCell(QPainter *painter,const QRect &rect,QDate day) const override {
        painter->save(); painter->setRenderHint(QPainter::Antialiasing);
        const bool selected=day==selectedDate();
        const bool today=day==QDate::currentDate();
        const bool inMonth=day.month()==monthShown() && day.year()==yearShown();
        const QRectF cell=QRectF(rect).adjusted(3,3,-3,-3);
        painter->fillRect(rect,AppTheme::brush(*painter, Qt::white));
        painter->setPen(AppTheme::pen(*painter, today && !selected?QPen(blue,1.3):QPen(Qt::NoPen)));
        painter->setBrush(AppTheme::brush(*painter, selected?blue:today?QColor("#eef6ff"):QColor(Qt::white)));
        painter->drawRoundedRect(cell,8,8);
        QFont font("Segoe UI"); font.setPixelSize(14); font.setBold(selected || today); painter->setFont(font);
        painter->setPen(AppTheme::pen(*painter, selected?Qt::white:!inMonth?QColor("#a1aec0"):day.dayOfWeek()>5?QColor("#62738c"):navy));
        painter->drawText(rect,Qt::AlignCenter,QString::number(day.day()));
        painter->restore();
    }
};

class ReportDateEdit final : public QDateEdit {
public:
    explicit ReportDateEdit(QWidget *parent=nullptr):QDateEdit(QDate::currentDate(),parent) {
        setLocale(QLocale(QLocale::English,QLocale::UnitedStates));
        setDisplayFormat("ddd, dd MMM yyyy");
        setDateRange(QDate(1900,1,1),QDate(2100,12,31));
        setButtonSymbols(QAbstractSpinBox::NoButtons);
        setCursor(Qt::PointingHandCursor);
        popup=new QFrame(this,Qt::Popup);
        popup->setObjectName("reportCalendarPopup");
        popup->setStyleSheet("QFrame#reportCalendarPopup { background:white; border:1px solid #c9def7; border-radius:12px; } QCalendarWidget QAbstractItemView { background:white; selection-background-color:#0785ff; selection-color:white; }");
        auto *box=new QVBoxLayout(popup); box->setContentsMargins(20,18,20,18); box->setSpacing(14);
        auto *title=new QLabel("Choose report date"); title->setProperty("role","sectionTitle"); box->addWidget(title);
        auto *hint=new QLabel("Choose a month and year, then select a day."); hint->setProperty("role","smallMuted"); box->addWidget(hint);
        auto *navigation=new QHBoxLayout;
        auto *previous=new QToolButton; previous->setIcon(icon("down",muted)); previous->setText("‹"); previous->setToolButtonStyle(Qt::ToolButtonTextOnly); previous->setAccessibleName("Previous month");
        month=new Selector; month->setObjectName("reportCalendarMonth");
        for(int i=1;i<=12;++i) month->addItem(QLocale(QLocale::English).monthName(i));
        year=new QSpinBox; year->setObjectName("reportCalendarYear"); year->setRange(1900,2100); year->setFixedWidth(94); year->setAlignment(Qt::AlignCenter);
        auto *next=new QToolButton; next->setText("›"); next->setAccessibleName("Next month");
        previous->setFixedWidth(34); next->setFixedWidth(34);
        previous->setStyleSheet("padding:0;font-size:22px;"); next->setStyleSheet("padding:0;font-size:22px;");
        for(QWidget *w:QList<QWidget *>{previous,month,year,next}) { w->setMinimumHeight(40); w->setCursor(Qt::PointingHandCursor); }
        navigation->addWidget(previous); navigation->addWidget(month,1); navigation->addWidget(year); navigation->addWidget(next); box->addLayout(navigation);
        calendar=new ReportCalendar; calendar->setObjectName("reportCalendar"); calendar->setNavigationBarVisible(false);
        calendar->setLocale(QLocale(QLocale::English)); calendar->setFirstDayOfWeek(Qt::Monday);
        calendar->setVerticalHeaderFormat(QCalendarWidget::NoVerticalHeader);
        QTextCharFormat weekdayFormat; weekdayFormat.setForeground(navy); weekdayFormat.setBackground(QColor("#eef6ff"));
        QTextCharFormat weekendFormat=weekdayFormat; weekendFormat.setForeground(QColor("#c83c4d"));
        for(Qt::DayOfWeek day:{Qt::Monday,Qt::Tuesday,Qt::Wednesday,Qt::Thursday,Qt::Friday})
            calendar->setWeekdayTextFormat(day,weekdayFormat);
        calendar->setWeekdayTextFormat(Qt::Saturday,weekendFormat);
        calendar->setWeekdayTextFormat(Qt::Sunday,weekendFormat);
        calendar->setDateRange(minimumDate(),maximumDate()); calendar->setFixedSize(350,280); box->addWidget(calendar);
        auto *footer=new QHBoxLayout;
        auto *today=new QPushButton("Today"); today->setObjectName("reportCalendarToday"); today->setMinimumHeight(38); today->setCursor(Qt::PointingHandCursor); today->setProperty("primary",true);
        auto *todayLabel=new QLabel(QDate::currentDate().toString("dd MMM yyyy")); todayLabel->setProperty("role","smallMuted");
        footer->addWidget(todayLabel); footer->addStretch(); footer->addWidget(today); box->addLayout(footer);
        QObject::connect(month,&QComboBox::currentIndexChanged,popup,[this](int value){calendar->setCurrentPage(year->value(),value+1);});
        QObject::connect(year,&QSpinBox::valueChanged,popup,[this](int value){calendar->setCurrentPage(value,month->currentIndex()+1);});
        QObject::connect(calendar,&QCalendarWidget::currentPageChanged,popup,[this](int y,int m){QSignalBlocker a(month),b(year);month->setCurrentIndex(m-1);year->setValue(y);});
        QObject::connect(previous,&QToolButton::clicked,calendar,&QCalendarWidget::showPreviousMonth);
        QObject::connect(next,&QToolButton::clicked,calendar,&QCalendarWidget::showNextMonth);
        QObject::connect(calendar,&QCalendarWidget::clicked,this,[this](const QDate &value){setDate(value);popup->hide();setFocus();});
        QObject::connect(calendar,&QCalendarWidget::activated,this,[this](const QDate &value){setDate(value);popup->hide();});
        QObject::connect(today,&QPushButton::clicked,this,[this]{setDate(QDate::currentDate());popup->hide();});
    }
    void openCalendar() {
        calendar->setSelectedDate(date()); calendar->setCurrentPage(date().year(),date().month());
        {QSignalBlocker a(month),b(year);month->setCurrentIndex(date().month()-1);year->setValue(date().year());}
        popup->adjustSize();
        const QRect available=screen()->availableGeometry();
        QPoint position=mapToGlobal(QPoint(width()-popup->width(),height()+6));
        position.setX(qBound(available.left(),position.x(),qMax(available.left(),available.right()-popup->width())));
        if(position.y()+popup->height()>available.bottom()) position.setY(mapToGlobal(QPoint(0,-popup->height()-6)).y());
        popup->move(position); popup->show(); calendar->setFocus();
    }
protected:
    void mousePressEvent(QMouseEvent *event) override { if(event->button()==Qt::LeftButton) {openCalendar();event->accept();} else QDateEdit::mousePressEvent(event); }
    void keyPressEvent(QKeyEvent *event) override { if(event->key()==Qt::Key_F4 || (event->key()==Qt::Key_Down && event->modifiers().testFlag(Qt::AltModifier))) {openCalendar();event->accept();} else QDateEdit::keyPressEvent(event); }
private:
    QFrame *popup; QCalendarWidget *calendar; QComboBox *month; QSpinBox *year;
};

class EquipmentPage final : public QWidget {
    EquipmentTable *table=nullptr;
    QLineEdit *query=nullptr;
    QComboBox *typeFilter=nullptr,*stationFilter=nullptr,*statusFilter=nullptr;
    QPushButton *replacementButton=nullptr;
    QLabel *resultLabel=nullptr,*feedback=nullptr;
    EquipmentDetailsPanel *detailsPanel=nullptr;
    QString automaticSearch;
    int listPosition=0;
    QDateEdit *reportDate=nullptr;
    QList<QWidget *> metrics;
    QVBoxLayout *body=nullptr;
public:
    explicit EquipmentPage(QWidget *parent):QWidget(parent) {
        setObjectName("equipmentPage");
        QString loadError;
        const bool loaded=inventory.load({},&loadError);
        auto *outer=new QVBoxLayout(this); outer->setContentsMargins(0,0,0,0); outer->setSpacing(0);
        auto *top=card("topbar"); auto *bar=new QHBoxLayout(top); bar->setContentsMargins(28,12,24,12); bar->setSpacing(16);
        auto *globalSearch=search("Search equipment…");
        globalSearch->setObjectName("globalEquipmentSearch"); globalSearch->setClearButtonEnabled(true);
        bar->addWidget(globalSearch,1); bar->addSpacing(18);
        bar->addWidget(new Glyph("calendar",navy,24));
        auto *dateEditor=new ReportDateEdit;
        reportDate=dateEditor;
        reportDate->setObjectName("reportDatePicker"); reportDate->setFixedHeight(38);
        reportDate->setToolTip("Choose the report date. This date appears in the PDF inventory report.");
        bar->addWidget(reportDate);
        auto *dateArrow=new QToolButton; dateArrow->setObjectName("reportDateArrow"); dateArrow->setIcon(icon("down",muted)); dateArrow->setFixedSize(32,38); dateArrow->setCursor(Qt::PointingHandCursor); dateArrow->setToolTip("Choose day, month and year"); dateArrow->setAccessibleName("Open report calendar");
        bar->addWidget(dateArrow);
        QObject::connect(dateArrow,&QToolButton::clicked,dateEditor,&ReportDateEdit::openCalendar);

        top->hide();
        outer->addWidget(top);
        auto *scroll=new QScrollArea; scroll->setObjectName("equipmentScroll"); scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame); outer->addWidget(scroll,1);
        auto *content=new QWidget; content->setObjectName("equipmentContent");
        body=new QVBoxLayout(content); body->setContentsMargins(24,14,24,22); body->setSpacing(12);
        auto *pageHeader=new QGridLayout; pageHeader->setContentsMargins(0,0,0,0); pageHeader->setHorizontalSpacing(14); pageHeader->setVerticalSpacing(2);
        pageHeader->addWidget(text("Equipment","pageTitle"),0,0);

        auto *actions=new QHBoxLayout; actions->setSpacing(8);
        auto *exportButton=button("Export PDF","export"); exportButton->setObjectName("exportEquipmentButton");
        exportButton->setToolTip("Export the inventory, selected devices or stock shortages.");
        auto *statisticsButton=button("Statistics","chart"); statisticsButton->setObjectName("equipmentStatisticsButton");
        statisticsButton->setToolTip("View equipment distribution by status, type and responsible staff.");
        replacementButton=button("Find Replacement","replace"); replacementButton->setObjectName("findEquipmentReplacementButton");
        replacementButton->setToolTip("Select a device at a station that is Offline, in Maintenance or Unavailable.");
        replacementButton->setEnabled(false);
        auto *addButton=button("Add Equipment","plus",true); addButton->setObjectName("addEquipmentButton");
        // SUIVRE (1,1) : tout equipement a un responsable, il n'existe donc pas de reserve "non suivie".
        actions->addWidget(exportButton); actions->addWidget(statisticsButton); actions->addWidget(replacementButton); actions->addWidget(addButton);
        pageHeader->addLayout(actions,0,1,2,1,Qt::AlignRight|Qt::AlignVCenter); pageHeader->setColumnStretch(0,1);
        body->addLayout(pageHeader);
        auto *cards=new QHBoxLayout; cards->setSpacing(10);
        metrics={metricCard("Total devices","0","in inventory","All registered","equipment",blue,"blue"),
                 metricCard("Online","0","/ 0 total","Connected","wifi",QColor("#00b863"),"green"),
                 metricCard("Offline","0","/ 0 total","Needs attention","offline",QColor("#ff3859"),"red"),
                 metricCard("Maintenance","0","/ 0 total","Under repair","gear",QColor("#7948ff"),"purple")};
        for(auto *m:metrics) cards->addWidget(m,1);
        body->addLayout(cards);
        query=search("Search serial number, type, model or location...");
        query->setToolTip("Searches by serial number, type, model, station and physical location. The separate filters refine by type, station and status.");
        query->setObjectName("equipmentSearch"); query->setClearButtonEnabled(true); body->addWidget(query);
        // La recherche de l'en-tete (globalEquipmentSearch) remplit ce champ : un seul champ visible.
        query->hide();
        auto *filters=new QHBoxLayout; filters->setSpacing(10);
        typeFilter=selector("All types"); typeFilter->setObjectName("typeFilter"); typeFilter->addItems(inventoryTypes());
        stationFilter=selector("All stations"); stationFilter->setObjectName("stationFilter");
        QStringList uniqueStations;
        for(const auto &record:equipmentRecords) {
            const QString station=record.stationName.simplified();
            if(!station.isEmpty()&&!uniqueStations.contains(station)) uniqueStations.append(station);
        }
        if(std::any_of(equipmentRecords.cbegin(),equipmentRecords.cend(),[](const EquipmentRecord &r){return r.availability==QStringLiteral("En réserve");}))
            stationFilter->addItem("In reserve",QStringLiteral("__RESERVE__"));
        for(const auto &station:uniqueStations) stationFilter->addItem(station,station);
        statusFilter=selector("All statuses"); statusFilter->setObjectName("statusFilter"); statusFilter->addItems({"Online","Offline","Maintenance","Stored","Retired","Check stock"});
        auto *clear=button("Clear filters",""); clear->setObjectName("clearEquipmentFilters"); clear->setProperty("link",true);
        filters->addWidget(typeFilter,1); filters->addWidget(stationFilter,1); filters->addWidget(statusFilter,1); filters->addWidget(clear);
        auto *failures=button("Failure history","calendar");
        failures->setObjectName("equipmentFailureHistory");
        failures->setVisible(Connection::createInstance().isConnected() && !qApp->property("oraclePreview").toBool());
        filters->addWidget(failures);
        QObject::connect(failures,&QPushButton::clicked,this,[this]{Monitoring::history(this);});
        body->addLayout(filters);
        auto *health=Connection::createInstance().isConnected()?new SensorHealth:nullptr;
        if(health) body->addWidget(health);
        resultLabel=text("","smallMuted"); resultLabel->setObjectName("equipmentResultCount");
        auto *infoRow=new QHBoxLayout;infoRow->addWidget(resultLabel,1);
        auto *replacements=button("Replacement history","calendar");
        replacements->setObjectName("equipmentReplacementHistory");
        QObject::connect(replacements,&QPushButton::clicked,this,[this]{replacementHistory(this);});
        infoRow->addWidget(replacements);body->addLayout(infoRow);
        table=new EquipmentTable(health); body->addWidget(table);
        const bool oracleEquipment = Connection::createInstance().isConnected();
        feedback=text(loaded
            ? (oracleEquipment ? QString()
                               : "Demo data: changes remain available until the application closes.")
            : "Equipment data could not be loaded: "+loadError,"smallMuted"); feedback->setObjectName("equipmentFeedback");
        feedback->setWordWrap(true); body->addWidget(feedback);
        detailsPanel=new EquipmentDetailsPanel; detailsPanel->hide(); body->addWidget(detailsPanel); body->addStretch(); scroll->setWidget(content);
        table->changed=[this](const QString &message){feedback->setText(message); refreshStationFilter(); refreshMetrics(); applyFilters();};
        table->selectionChanged=[this,scroll]{
            if(detailsPanel->isHidden() && !table->selectedId().isEmpty())
                listPosition=scroll->verticalScrollBar()->value();
            updateSelection();
        };

        auto *debounce=new QTimer(this); debounce->setSingleShot(true); debounce->setInterval(150);
        QObject::connect(debounce,&QTimer::timeout,this,[this]{applyFilters();});
        connect(detailsPanel->back,&QPushButton::clicked,this,[this,scroll,debounce]{
            const bool fromLink=!automaticSearch.isEmpty() && query->text()==automaticSearch;
            automaticSearch.clear();
            table->clearSelection();
            table->setCurrentCell(-1,-1);
            if(fromLink){query->clear();debounce->stop();applyFilters();}
            detailsPanel->hide();
            scroll->verticalScrollBar()->setValue(fromLink?0:listPosition);
        });
        QObject::connect(Monitoring::updates(),&Monitoring::Updates::inventoryRequested,this,
                         [this,debounce,scroll](const QString &status,const QString &id){
            if(!isVisible() || !AppSession::canOpen("Equipment"))return;
            if(!refreshLiveInventory(true))return;
            const QSignalBlocker typesBlocked(typeFilter),stationsBlocked(stationFilter),statusBlocked(statusFilter);
            typeFilter->setCurrentIndex(0);stationFilter->setCurrentIndex(0);
            statusFilter->setCurrentIndex(qMax(0,statusFilter->findText(status)));
            QString serial;
            if(!id.isEmpty())for(const auto &r:equipmentRecords)if(r.id==id){serial=r.serialNumber;break;}
            query->setText(serial);automaticSearch=serial;debounce->stop();applyFilters();
            if(!id.isEmpty()){
                for(int row=0;row<table->rowCount();++row)if(table->item(row,1)->data(Qt::UserRole).toString()==id){
                    table->selectRow(row);
                    QTimer::singleShot(0,this,[this,scroll]{scroll->verticalScrollBar()->setValue(detailsPanel->y()-8);});
                    return;
                }
                feedback->setText("This device is no longer in the inventory.");
            }
            scroll->verticalScrollBar()->setValue(0);
        });
        QObject::connect(query,&QLineEdit::textChanged,this,[this,globalSearch,debounce](const QString &value){
            automaticSearch.clear();
            QSignalBlocker block(globalSearch); globalSearch->setText(value); debounce->start();
        });
        QObject::connect(globalSearch,&QLineEdit::textChanged,query,&QLineEdit::setText);
        QObject::connect(reportDate,&QDateEdit::dateChanged,this,[this](const QDate &date){
            feedback->setText("Report date set to "+date.toString("dd MMM yyyy")+".");
        });
        for(auto *filter:{typeFilter,stationFilter,statusFilter})
            QObject::connect(filter,&QComboBox::currentIndexChanged,this,[this]{applyFilters();});
        QObject::connect(clear,&QPushButton::clicked,this,[this]{query->clear();typeFilter->setCurrentIndex(0);stationFilter->setCurrentIndex(0);statusFilter->setCurrentIndex(0);applyFilters();});
        QObject::connect(addButton,&QPushButton::clicked,this,[this]{
            EquipmentRecord record;
            showAddEquipmentDialog(this,&record,false,[this](const EquipmentRecord &added){
                auto candidate=equipmentRecords; candidate.append(added);
                return table->commit(candidate,added.serialNumber+" added and saved.",added.id);
            });
        });
        QObject::connect(replacementButton,&QPushButton::clicked,this,[this]{
            const QString id=table->selectedId();
            if(id.isEmpty()) {
                QMessageBox::information(this,"Find replacement","Select an equipment item in the table first.");
                return;
            }
            if (!refreshLiveInventory()) return;
            for(const auto &record:equipmentRecords) if(record.id==id) {
                if(!eligibleForReplacement(record)) {
                    QMessageBox::information(this,"Find replacement","Select a device at a station that is Offline, in Maintenance or Unavailable.");
                    return;
                }
                showReplacementDialog(this,record,[this,record](const ReplacementCandidate &candidate){
                    if(!refreshLiveInventory())return false;
                    const auto valid=replacementCandidatesFor(record);
                    const bool sourceValid=std::any_of(equipmentRecords.cbegin(),equipmentRecords.cend(),[&](const auto &r){
                        return r.id==record.id && eligibleForReplacement(r) && r.serialNumber==record.serialNumber && r.status==record.status && r.availability==record.availability &&
                               r.model==record.model && r.storedType()==record.storedType() && r.unit==record.unit &&
                               r.stationId==record.stationId && r.personnelId==record.personnelId;
                    });
                    if(!sourceValid || std::none_of(valid.cbegin(),valid.cend(),[&](const auto &c){
                        return c.record.id==candidate.record.id && c.fromReserve==candidate.fromReserve &&
                               c.record.serialNumber==candidate.record.serialNumber;
                    })){
                        QMessageBox::warning(this,"Inventory changed","Reopen Find Replacement to check current stock.");
                        return false;
                    }
                    auto changedRecords=equipmentRecords;
                    int oldIndex=-1;
                    for(int i=0;i<changedRecords.size();++i) if(changedRecords[i].id==record.id) { oldIndex=i; break; }
                    if(oldIndex<0) return false;
                    const QString timestamp=QDateTime::currentDateTime().toString(Qt::ISODate);
                    changedRecords[oldIndex].status="Maintenance";
                    changedRecords[oldIndex].availability="Indisponible";
                    // The replacement now covers this deployment. Retain the original device and its staff owner.
                    changedRecords[oldIndex].stationId.clear();
                    changedRecords[oldIndex].stationName.clear();
                    changedRecords[oldIndex].location.clear();
                    changedRecords[oldIndex].updated=timestamp;
                    int replacementIndex=-1;
                    for(int i=0;i<changedRecords.size();++i) if(changedRecords[i].id==candidate.record.id) {replacementIndex=i;break;}
                    if(replacementIndex<0)return false;
                    if(candidate.fromReserve) {
                        changedRecords[replacementIndex].station=record.station;
                        changedRecords[replacementIndex].personnelId=record.personnelId;
                        changedRecords[replacementIndex].stationId=record.stationId;
                        changedRecords[replacementIndex].stationName=record.stationName;
                        changedRecords[replacementIndex].location=record.location;
                        changedRecords[replacementIndex].status="Online";
                        changedRecords[replacementIndex].availability="Affecté";
                        changedRecords[replacementIndex].updated=timestamp;
                    } else if(changedRecords[replacementIndex].stationId.compare(record.stationId,Qt::CaseInsensitive)!=0 ||
                              changedRecords[replacementIndex].status!=QStringLiteral("Online")) {
                        QMessageBox::warning(this,"Inventory changed","The on-site replacement is no longer Online at this station. Refresh and search again.");
                        return false;
                    }
                    const QString message=candidate.fromReserve
                        ? QString("%1 assigned from reserve to %2; %3 moved to Maintenance.").arg(candidate.record.serialNumber,record.stationName,record.serialNumber)
                        : QString("%1 selected at %2; %3 moved to Maintenance.").arg(candidate.record.serialNumber,record.stationName,record.serialNumber);
                    return commitReplacement(record,candidate.record,candidate.fromReserve,timestamp,[&]{
                        return table->commit(changedRecords,message,candidate.record.id);
                    },this);
                });
                return;
            }
        });
        QObject::connect(statisticsButton,&QPushButton::clicked,this,[this]{
            if (refreshLiveInventory()) showEquipmentStatistics(this,equipmentRecords);
        });
        QObject::connect(exportButton,&QPushButton::clicked,this,[this]{
            if (!refreshLiveInventory()) return;
            const PdfExportScope selectedScope=choosePdfExportScope(this);
            if(selectedScope==PdfExportScope::Cancelled) return;
            if(selectedScope==PdfExportScope::OutOfStock) {
                const QString path=QFileDialog::getSaveFileName(this,"Export reserve stock shortage", "SkySense_Reserve_Stock_Shortage.pdf", "PDF document (*.pdf)");
                if(path.isEmpty()) return;
                QString filePath=path; if(!filePath.endsWith(".pdf",Qt::CaseInsensitive)) filePath+=".pdf";
                if(QFileInfo::exists(filePath) && QMessageBox::question(this,"Replace existing PDF", "A PDF already exists. Replace it?",QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes) return;
                QString error;
                if(!exportStockPdf(filePath,equipmentRecords,inventoryTypes(),reportDate->date(),&error)) { QMessageBox::critical(this,"Export failed",error); return; }
                QMessageBox::information(this,"Stock report exported", "PDF saved: "+filePath); return;
            }
            const bool exportSelection=selectedScope==PdfExportScope::Selected;
            const QVector<EquipmentRecord> records=exportSelection?chooseEquipmentForPdf(this,equipmentRecords):equipmentRecords;
            if(exportSelection && records.isEmpty()) return;
            const QString scope=exportSelection?QString("%1 selected equipment record%2").arg(records.size()).arg(records.size()==1?"":"s"):
                QString("complete inventory (%1 records)").arg(records.size());
            QString path=QFileDialog::getSaveFileName(this,exportSelection?"Export selected equipment":"Export complete equipment inventory",
                (exportSelection?"SkySense_Selected_Equipment_":"SkySense_Equipment_")+reportDate->date().toString("yyyy-MM-dd")+".pdf","PDF document (*.pdf)");
            if(path.isEmpty()) return;
            if(!path.endsWith(".pdf",Qt::CaseInsensitive)) path+=".pdf";
            if(QFileInfo::exists(path) && QMessageBox::question(this,"Replace existing PDF", "A PDF already exists at this location. Replace it?",QMessageBox::Yes|QMessageBox::Cancel,QMessageBox::Cancel)!=QMessageBox::Yes) return;
            QString error;
            if(!exportEquipmentPdf(path,records,reportDate->date(),&error,exportSelection)) { QMessageBox::critical(this,"Export failed",error); return; }
            feedback->setText(QString("PDF exported: %1 — report date %2.").arg(scope).arg(reportDate->date().toString("dd MMM yyyy")));
            QMessageBox result(this); result.setWindowTitle("Inventory exported"); result.setTextFormat(Qt::PlainText);
            result.setText(QString("Equipment report exported: %1.").arg(scope)); result.setInformativeText(path);
            auto *open=result.addButton("Open PDF",QMessageBox::ActionRole); result.addButton(QMessageBox::Close); result.exec();
            if(result.clickedButton()==open && !QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
                QMessageBox::information(this,"PDF saved","No PDF viewer could be opened. The file is saved at:\n"+path);
        });
        if(!loaded) {
            addButton->setEnabled(false); exportButton->setEnabled(false);
            feedback->setText("Inventory unavailable — "+loadError);
#ifndef SKYSENSE_UI_TESTS
            QTimer::singleShot(0,this,[this,loadError]{QMessageBox::critical(this,"Inventory could not be loaded",loadError);});
#endif
        }
        refreshMetrics(); applyFilters(); adapt();
        auto *liveRefresh = new QTimer(this);
        liveRefresh->setInterval(3000);
        auto refreshVisible=[this] {
            if (isVisible() && !qApp->activeModalWidget() &&
                !qApp->property("oraclePreview").toBool()) refreshLiveInventory(true);
        };
        QObject::connect(liveRefresh, &QTimer::timeout, this, refreshVisible);
        QObject::connect(Monitoring::updates(), &Monitoring::Updates::synchronized, this, [liveRefresh,refreshVisible] {
            liveRefresh->start();
            refreshVisible();
        });
        liveRefresh->start();
    }
    void revealAlert(const QString &tag) {
        if(tag.isEmpty()){Monitoring::history(this);return;}
        refreshLiveInventory(true);
        typeFilter->setCurrentIndex(0);stationFilter->setCurrentIndex(0);statusFilter->setCurrentIndex(0);
        query->setText(tag);automaticSearch=tag;applyFilters();
        for(int row=0;row<table->rowCount();++row){
            if(table->item(row,1)->text()!=tag)continue;
            table->selectRow(row);
            QTimer::singleShot(0,this,[this]{
                auto *area=findChild<QScrollArea*>("equipmentScroll");
                if(area) area->verticalScrollBar()->setValue(detailsPanel->y()-8);
            });
            return;
        }
        Monitoring::history(this,tag);
    }
protected:
    void resizeEvent(QResizeEvent *e) override { QWidget::resizeEvent(e); adapt(); }
private:
    bool refreshLiveInventory(bool quiet = false) {
        if (qApp->property("oraclePreview").toBool()) return true;
        const QVector<EquipmentRecord> previous = equipmentRecords;
        QString error;
        if (!inventory.load({}, &error)) {
            refreshStationFilter(); refreshMetrics(); applyFilters();
            feedback->setText("Inventory unavailable — " + error);
            if (!quiet) QMessageBox::critical(this, "Equipment data unavailable", error);
            return false;
        }
        bool changed = previous.size() != equipmentRecords.size();
        for (int i = 0; !changed && i < previous.size(); ++i) {
            const auto &a = previous.at(i); const auto &b = equipmentRecords.at(i);
            changed = a.id != b.id || a.storedType() != b.storedType() || a.station != b.station ||
                a.unit != b.unit || a.updated != b.updated || a.status != b.status ||
                a.model != b.model || a.serialNumber != b.serialNumber ||
                a.photoBase64 != b.photoBase64 || a.location != b.location ||
                a.personnelId != b.personnelId || a.availability != b.availability ||
                a.stationId != b.stationId || a.stationName != b.stationName;
        }
        if (!changed && quiet) {
            if(feedback->text().startsWith("Inventory unavailable"))feedback->clear();
            return true;
        }
        refreshStationFilter(); refreshMetrics(); applyFilters();
        feedback->clear();
        return true;
    }
    void applyFilters() {
        table->query=query->text();
        table->typeFilter=typeFilter->currentIndex()>0?typeFilter->currentText():QString();
        table->stationFilter=stationFilter->currentIndex()>0?stationFilter->currentData().toString():QString();
        table->statusFilter=statusFilter->currentIndex()>0?statusFilter->currentText():QString();
        table->refresh();
        resultLabel->setText(table->rowCount()?QString("Showing %1 of %2 equipment items • Click a column heading to sort").arg(table->rowCount()).arg(equipmentRecords.size()):
            equipmentRecords.isEmpty()?"Your inventory is empty. Add equipment to get started.":"No equipment matches these filters. Clear filters or change your search.");
    }
    void refreshStationFilter() {
        const QSignalBlocker blockTypes(typeFilter);
        const auto currentType=typeFilter->currentText();
        typeFilter->clear();typeFilter->addItem("All types");typeFilter->addItems(inventoryTypes());
        typeFilter->setCurrentIndex(qMax(0,typeFilter->findText(currentType)));
        const QString current=stationFilter->currentData().toString();
        QStringList stationNames;
        for(const auto &record:equipmentRecords) {
            const QString name=record.stationName.simplified();
            if(!name.isEmpty() && !stationNames.contains(name,Qt::CaseInsensitive)) stationNames.append(name);
        }
        const bool hasReserve=std::any_of(equipmentRecords.cbegin(),equipmentRecords.cend(),[](const EquipmentRecord &r){return r.availability==QStringLiteral("En réserve");});
        std::sort(stationNames.begin(),stationNames.end(),[](const QString &a,const QString &b){
            return QString::compare(a,b,Qt::CaseInsensitive)<0;
        });
        const QSignalBlocker blocker(stationFilter);
        stationFilter->clear(); stationFilter->addItem("All stations",QString());
        if(hasReserve) stationFilter->addItem("In reserve",QStringLiteral("__RESERVE__"));
        for(const QString &name:stationNames) stationFilter->addItem(name,name);
        const int selected=stationFilter->findData(current);
        stationFilter->setCurrentIndex(selected>=0?selected:0);
    }
    void updateSelection() {
        const QString id=table->selectedId();
        replacementButton->setEnabled(false);
        replacementButton->setToolTip("Select a device at a station that is Offline, in Maintenance or Unavailable.");
        for(const auto &r:equipmentRecords) if(r.id==id) {
            replacementButton->setEnabled(eligibleForReplacement(r));
            if(replacementButton->isEnabled())
                replacementButton->setToolTip("Find a replacement on site, in reserve or on the market.");
            detailsPanel->setEquipment(&r);
            return;
        }
        detailsPanel->setEquipment(nullptr);
    }
    void refreshMetrics() {
        int counts[4]{int(equipmentRecords.size()),0,0,0};
        for(const auto &r:equipmentRecords) {if(!r.tracked())continue;if(r.status=="Online")++counts[1];else if(r.status=="Offline")++counts[2];else if(r.status=="Maintenance")++counts[3];}
        const int activeCount=counts[1]+counts[2]+counts[3];
        for(int i=0;i<4;++i) {
            metrics[i]->findChild<QLabel *>("metricValue")->setText(QString::number(counts[i]));
            metrics[i]->findChild<QLabel *>("metricTotal")->setText(i?QString("of %1").arg(activeCount):"in inventory");
            if(i==0) {
                QSet<QString> kinds,followers; for(const auto &r:equipmentRecords){kinds.insert(r.type); if(!r.station.trimmed().isEmpty()) followers.insert(r.station.trimmed());}
                if(auto *trend=metrics[0]->findChild<QLabel *>("metricTrend")) trend->setText(QString("%1 %2 · %3 staff").arg(kinds.size()).arg(kinds.size()==1?"type":"types").arg(followers.size()));
                if(auto *share=metrics[0]->findChild<QLabel *>("metricShare")) share->hide();
                if(auto *meterWidget=metrics[0]->findChild<QWidget *>("metricMeter")) meterWidget->hide();
                continue;
            }
            auto *meterWidget=metrics[i]->findChild<QWidget *>("metricMeter");
            auto *meter=dynamic_cast<MiniBars *>(meterWidget);
            if(!meter) continue;
            const qreal target=i==0?(counts[0]>0?1.0:0.0):(activeCount>0?qreal(counts[i])/activeCount:0.0);
            if(auto *share=metrics[i]->findChild<QLabel *>("metricShare")) share->setText(i==0?QStringLiteral("%1%").arg(counts[0]>0?100:0):QStringLiteral("%1%").arg(qRound(target*100)));
            auto *animation=new QVariantAnimation(meter); animation->setDuration(380); animation->setStartValue(meter->progress()); animation->setEndValue(target); animation->setEasingCurve(QEasingCurve::OutCubic);
            QObject::connect(animation,&QVariantAnimation::valueChanged,meter,[meter](const QVariant &value){meter->setProgress(value.toReal());});
            QObject::connect(animation,&QVariantAnimation::finished,animation,&QObject::deleteLater); animation->start();
            meter->setToolTip(i==0?QString("%1 item(s) in the inventory").arg(counts[i]):QString("%1 of %2 equipment items · %3%").arg(counts[i]).arg(activeCount).arg(activeCount?qRound(100.0*counts[i]/activeCount):0));
        }
    }
    void adapt() {
        if(!body) return;
        const bool narrow=width()<1000;
        body->setContentsMargins(narrow?14:24,14,narrow?14:24,22);
        for(auto *m:metrics) {
            auto *row=qobject_cast<QHBoxLayout *>(m->layout()); row->setContentsMargins(8,14,8,14); row->setSpacing(6);
            for(auto *w:m->findChildren<QWidget *>(QString(),Qt::FindDirectChildrenOnly)) {
                if(auto *glyph=dynamic_cast<Glyph *>(w)) glyph->setVisible(!narrow);
                if(auto *bars=dynamic_cast<MiniBars *>(w)) bars->setVisible(!narrow && m!=metrics.first()); // carte "Registered" : pas de jauge
            }
        }
    }
};

}
void openEquipmentAlert(QWidget *root,const QString &tag) {
    if(auto *page=dynamic_cast<EquipmentPage*>(root->findChild<QWidget*>("equipmentPage")))
        page->revealAlert(tag);
}
void setupEquipmentUi(QWidget *root)
{
    root->setObjectName("equipmentRoot"); auto *layout=new QHBoxLayout(root); layout->setContentsMargins(0,0,0,0); layout->setSpacing(0); layout->addWidget(new EquipmentPage(root),1);
    QFile stylesheet(":/styles/equipment.qss"); if(stylesheet.open(QIODevice::ReadOnly)) root->setStyleSheet(QString::fromUtf8(stylesheet.readAll()));
}




