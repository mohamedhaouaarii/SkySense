#include "monitoring.h"
#include "stationlink.h"
#include "clicksound.h"
#include "appsession.h"
#include "connection.h"
#include <QtWidgets>
#include <QSqlQuery>
#include <QPdfWriter>
#include <QTextDocument>
#include <QSaveFile>

namespace Monitoring {
Updates *updates() {
    static Updates events;
    return &events;
}
static bool allowed() {return AppSession::canOpen("Equipment") && !qApp->property("oraclePreview").toBool();}
static QSqlDatabase db(){return Connection::createInstance().database();}
static QString span(qint64 seconds) {
    seconds=qMax<qint64>(0,seconds);
    return QString("%1h %2m %3s").arg(seconds/3600).arg(seconds/60%60,2,10,QChar('0')).arg(seconds%60,2,10,QChar('0'));
}
static QString monitorStyle(){
    return "QLabel{background:transparent;color:#183455;font:13px 'Segoe UI';}"
           "QPushButton{background:#135ac7;color:white;border:none;border-radius:7px;padding:8px 14px;font:600 13px 'Segoe UI';}"
           "QPushButton:hover{background:#0748a6;} QPushButton:disabled{background:#7689a2;}"
           "QComboBox{background:white;color:#193453;border:1px solid #cfddec;border-radius:7px;padding:7px;}"
           "QHeaderView::section{background:#e8eff9;color:#304968;padding:6px;border:none;font-weight:600;}"
           "QTableWidget{color:#193453;background:white;alternate-background-color:#f6f9fe;selection-background-color:#d8eaff;selection-color:#153255;border:1px solid #dde7f2;}";
}
bool tick(QString *error) {
    QSqlQuery q(db());
    // The procedure infers loss from sample age. On a USB event the last sample
    // may still be fresh. Only classify new incidents from this tick.
    if(StationLink::pendingLoss && StationLink::recentlyUnplugged()){
        if(q.exec(R"SQL(
DECLARE
    before_tick NUMBER;
BEGIN
    SELECT NVL(MAX(ID_INTERVALLE),0) INTO before_tick FROM SUIVI_EQUIPEMENT;
    SUIVI_TICK;
    UPDATE SUIVI_EQUIPEMENT SET MOTIF='Communication lost'
      WHERE ID_INTERVALLE>before_tick AND DATE_FIN IS NULL AND ETAT='Offline'
        AND MOTIF='Reading error' AND UPPER(TRIM(NOM_STATION))='STATION ARIANA'
        AND NUMERO_SERIE IN ('AR-DHT11','AR-MH-RD','AR-RPM');
END;
)SQL")) {StationLink::pendingLoss=false;return true;}
    } else if(q.exec("BEGIN SUIVI_TICK; END;")) return true;
    *error=q.lastError().text();
    return false;
}
Diagnostic::Diagnostic(QWidget *parent):QWidget(parent) {
    setObjectName("smartDiagnostic");
    setStyleSheet(monitorStyle()+"QWidget#smartDiagnostic{background:#eff6ff;border-radius:10px;}");
    auto *box=new QVBoxLayout(this);
    auto *head=new QHBoxLayout;
    reading=new QLabel;
    reading->setWordWrap(true);
    reading->setTextFormat(Qt::PlainText);
    head->addWidget(reading,1);
    auto *log=new QPushButton("History");
    head->addWidget(log);
    box->addLayout(head);
    advice=new QLabel;
    advice->setTextFormat(Qt::PlainText);
    advice->setWordWrap(true);
    box->addWidget(advice);
    connect(updates(),&Updates::synchronized,this,[this]{
        if(isVisible() && StationLink::recentlyUnplugged()) refresh();
    });
    timer=new QTimer(this);
    connect(timer,&QTimer::timeout,this,[this]{if(isVisible()) refresh();});
    connect(log,&QPushButton::clicked,this,[this]{history(this,tag);});
    hide();
}
void Diagnostic::select(const QString &serial,const QString &location,const QString &status){
    tag=serial;station=location;saved=status;
    setVisible(!tag.isEmpty() && allowed());
    timer->stop();
    if(!isHidden()){refresh();timer->start(2000);}
}
void Diagnostic::refresh(){
    if(!allowed()){hide();return;}
    auto showResult=[this](QString title,QString tip,QString color="#174fa3"){
        reading->setStyleSheet("font:600 15px 'Segoe UI';color:"+color);
        reading->setText(tag+"   ·   "+title);
        advice->setText(tip);
    };
    if(saved=="Maintenance"){showResult("Maintenance","Automatic status changes are suspended during maintenance.");return;}
    if(station.trimmed().compare("Station Ariana",Qt::CaseInsensitive)!=0 || !QStringList{"AR-DHT11","AR-MH-RD","AR-RPM"}.contains(tag)){
        showResult(saved,"Inventory status only. No sensor channel is assigned to this item.");return;
    }
    QSqlQuery q(db());
    if(!q.exec("SELECT ROUND((SYSDATE-CAST(DATE_RELEVE AS DATE))*86400), NVL(TEMPERATURE_C,-999), NVL(HUMIDITE_PCT,-1), PLUIE, NVL(VITESSE_RPM,-1), "
               "CASE WHEN DATE_RELEVE < LOCALTIMESTAMP-INTERVAL '6' SECOND THEN 1 ELSE 0 END "
               "FROM (SELECT * FROM RELEVE_METEO WHERE ID_STATION=(SELECT ID_STATION FROM STATION WHERE UPPER(TRIM(NOM_STATION))='STATION ARIANA') ORDER BY DATE_RELEVE DESC,ID_RELEVE DESC) WHERE ROWNUM=1")){
        showResult("Database unavailable","Check the database connection. Sensor state is unknown.","#a34509");return;
    }
    if(!q.next()){showResult("No measurements","Check the station connection.");return;}
    const QString age=QString("Last reading %1 s ago. ").arg(qMax(0,q.value(0).toInt()));
    if(StationLink::recentlyUnplugged() || q.value(5).toInt()){
        showResult("Communication lost",age+"Check the station connection and power supply.","#ad243b");return;
    }
    double t=q.value(1).toDouble(),h=q.value(2).toDouble(),rpm=q.value(4).toDouble();
    QString rain=q.value(3).toString(),value;
    if(tag=="AR-DHT11" && t!=-999 && h>=0) value=QString("%1 °C   /   %2 % RH").arg(t).arg(h);
    if(tag=="AR-MH-RD" && (rain=="OUI"||rain=="NON")) value=rain=="OUI"?"Rain detected":"No rain detected";
    if(tag=="AR-RPM" && rpm>=0) value=QString::number(rpm)+" RPM";
    if(value.isEmpty()) showResult("Reading error",age+"Station data is arriving. Check the sensor cable, power and signal pin with power disconnected.","#ad243b");
    else if(tag=="AR-RPM" && rpm==0) showResult("No movement   ·   0 RPM",age+"No pulses. Rotate the sensor to test it. Zero alone does not confirm a fault.","#915009");
    else showResult("Receiving   ·   "+value,age,"#076449");
}

struct Interval {
    QString tag,station,state,reason,end;
    QDateTime start,until;
    bool active=false;
};
static QDateTime stamp(const QVariant &v){return QDateTime::fromString(v.toString(),"yyyy-MM-dd HH:mm:ss");}
static const char *timeline=R"SQL(
SELECT NUMERO_SERIE,NVL(NOM_STATION,'Unassigned'),ETAT,MOTIF,FIN_MOTIF,
 TO_CHAR(DATE_DEBUT,'YYYY-MM-DD HH24:MI:SS'),TO_CHAR(NVL(DATE_FIN,DERNIER_CONTROLE),'YYYY-MM-DD HH24:MI:SS'),
 CASE WHEN DATE_FIN IS NULL AND DERNIER_CONTROLE>=SYSDATE-15/86400 THEN 1 ELSE 0 END
FROM SUIVI_EQUIPEMENT WHERE NVL(DATE_FIN,DERNIER_CONTROLE)>=TRUNC(SYSDATE)-29
ORDER BY ID_INTERVALLE DESC
)SQL";
static QString fmt(QDateTime d){return d.toString("yyyy-MM-dd HH:mm:ss");}
static bool pdf(QString path,QString summary,QTableWidget *grid){
    QSaveFile file(path);
    if(!file.open(QIODevice::WriteOnly))return false;
    {
        QPdfWriter writer(&file);
        writer.setPageOrientation(QPageLayout::Landscape);
        writer.setResolution(120);
        writer.setTitle("SkySense | Equipment failures");
        QString html="<style>body{font-family:'Segoe UI';color:#183455;font-size:9pt}th{background:#dceafd}td,th{padding:5px}</style><h2>SkySense / Failure history</h2><p>"+summary.toHtmlEscaped()+"</p><table width='100%' cellspacing='1'><thead><tr>";
        for(int c=0;c<grid->columnCount();++c)html+="<th width='"+QString::number(QList<int>{13,14,16,16,16,12,13}[c])+"%'>"+grid->horizontalHeaderItem(c)->text().toHtmlEscaped()+"</th>";
        html+="</tr></thead>";
        for(int r=0;r<grid->rowCount();++r){
            html+="<tr bgcolor='"+QString(r%2?"#f0f5fb":"#ffffff")+"'>";
            for(int c=0;c<grid->columnCount();++c) html+="<td>"+grid->item(r,c)->text().toHtmlEscaped().replace("—","-")+"</td>";
            html+="</tr>";
        }
        QTextDocument doc;
        doc.setHtml(html+"</table><p>Availability excludes maintenance and gaps in monitoring. Interrupted observations do not confirm recovery.</p>");
        doc.print(&writer);
    }
    return file.size()>0 && file.commit();
}

struct Report {
    qint64 observed=0,down=0;
    int active=0,resolved=0,interrupted=0;
    QList<QStringList> rows;
    QString availability() const {
        return observed ? QString::number(100.0*(observed-down)/observed,'f',1)+"%" : "N/A";
    }
};
static Report summarize(const QVector<Interval> &data,QDateTime since,QString tag,QString station){
    Report report;
    for(const auto &e:data){
        if((!tag.isEmpty() && tag!=e.tag)||(!station.isEmpty() && station!=e.station)||e.until<since)continue;
        const auto seconds=qMax<qint64>(0,qMax(since,e.start).secsTo(e.until));
        report.observed+=seconds;
        if(e.state!="Offline")continue;
        report.down+=seconds;
        const bool recovered=e.end=="Recovered";
        if(e.active)++report.active;
        else if(recovered)++report.resolved;
        else ++report.interrupted;
        report.rows.append(QStringList{e.tag,e.station,e.reason,fmt(e.start),recovered?fmt(e.until):"—",
                      span(e.start.secsTo(e.until)),e.active?"Active":recovered?"Resolved":"Interrupted"});
    }
    return report;
}
static bool readLog(QVector<Interval> &items,QDateTime &today){
    QSqlQuery q(db());
    if(!q.exec("SELECT TO_CHAR(TRUNC(SYSDATE),'YYYY-MM-DD HH24:MI:SS') FROM DUAL")|| !q.next())return false;
    today=stamp(q.value(0));
    if(!today.isValid() || !q.exec(QString::fromLatin1(timeline)))return false;
    items.clear();
    while(q.next()) items.append(Interval{q.value(0).toString(),q.value(1).toString(),q.value(2).toString(),q.value(3).toString(),
        q.value(4).toString(),stamp(q.value(5)),stamp(q.value(6)),q.value(7).toInt()==1});
    return !q.lastError().isValid();
}
void history(QWidget *parent,const QString &tag){
    if(!allowed())return;
    QDialog dialog(parent);
    dialog.setWindowTitle("SkySense | Failure history");
    dialog.setObjectName("failureHistory");
    dialog.setStyleSheet(monitorStyle()+"QDialog{background:#f6f9fe;}");
    dialog.resize(qMin(1110,parent->screen()->availableGeometry().width()-50),590);
    auto *box=new QVBoxLayout(&dialog);
    box->setContentsMargins(22,20,22,18);box->setSpacing(12);
    auto *title=new QLabel("Failure history");
    title->setStyleSheet("font:700 23px 'Segoe UI';color:#123462;");
    auto *head=new QHBoxLayout;head->addWidget(title);head->addStretch();
    auto *save=new QPushButton("Export PDF");head->addWidget(save);box->addLayout(head);
    auto *filters=new QHBoxLayout;
    auto *device=new QComboBox,*place=new QComboBox,*period=new QComboBox;
    device->addItem("All equipment","");place->addItem("All stations","");
    if(!tag.isEmpty())device->addItem(tag,tag);
    if(!tag.isEmpty())device->setCurrentIndex(1);
    period->addItems({"Today","Last 7 days","Last 30 days"});period->setCurrentIndex(1);
    for(auto *c:{device,place,period})filters->addWidget(c,1);
    box->addLayout(filters);
    auto *cards=new QHBoxLayout;
    QList<QLabel*> metrics;
    for(int i=0;i<4;++i){
        auto *v=new QLabel;
        v->setStyleSheet("background:#e4efff;color:#133c73;border-radius:9px;padding:12px;font:600 14px 'Segoe UI';");
        metrics<<v;cards->addWidget(v,1);
    }
    box->addLayout(cards);
    auto *grid=new QTableWidget(0,7);
    grid->setHorizontalHeaderLabels({"Equipment","Station","Cause","Start","Recovery","Duration","Status"});
    grid->setEditTriggers(QAbstractItemView::NoEditTriggers);grid->setSelectionBehavior(QAbstractItemView::SelectRows);
    grid->setShowGrid(false);grid->setAlternatingRowColors(true);grid->verticalHeader()->hide();
    grid->verticalHeader()->setDefaultSectionSize(36);
    grid->horizontalHeader()->setStretchLastSection(true);
    grid->horizontalHeader()->setMinimumSectionSize(76);
    box->addWidget(grid,1);
    auto *note=new QLabel;
    note->setWordWrap(true);box->addWidget(note);
    auto *foot=new QHBoxLayout;
    auto *coverage=new QLabel;coverage->setWordWrap(true);foot->addWidget(coverage,1);
    auto *close=new QPushButton("Close");foot->addWidget(close);box->addLayout(foot);
    QObject::connect(close,&QPushButton::clicked,&dialog,&QDialog::accept);
    QString summary;
    auto refresh=[&]{
        if(!allowed()){dialog.reject();return;}
        QVector<Interval> data;QDateTime today;
        bool ok=readLog(data,today);
        save->setEnabled(ok);
        if(!ok){
            grid->setRowCount(0);for(auto *m:metrics)m->setText("—");
            coverage->clear();note->setText("History unavailable. Check the database connection.");return;
        }
        for(const auto &i:data){
            if(device->findData(i.tag)<0)device->addItem(i.tag,i.tag);
            if(place->findData(i.station)<0)place->addItem(i.station,i.station);
        }
        const int days[]={1,7,30};
        auto report=summarize(data,today.addDays(1-days[period->currentIndex()]),device->currentData().toString(),place->currentData().toString());
        QStringList labels{"Incidents","Active","Observed downtime","Availability"};
        QStringList values{QString::number(report.rows.size()),QString::number(report.active),span(report.down),report.availability()};
        summary=period->currentText()+" | "+device->currentText()+" | "+place->currentText()+" | Monitored: "+span(report.observed);
        for(int i=0;i<4;++i){metrics[i]->setText(labels[i]+"\n"+values[i]);summary+=" | "+labels[i]+" "+values[i];}
        const int position=grid->verticalScrollBar()->value();
        grid->setRowCount(report.rows.size());
        for(int row=0;row<report.rows.size();++row){
            for(int col=0;col<7;++col){
                auto *item=grid->item(row,col);
                if(!item){item=new QTableWidgetItem;grid->setItem(row,col,item);}
                item->setText(report.rows[row][col]);
                if(col==6)item->setForeground(QColor(item->text()=="Active"?"#b21e3d":item->text()=="Resolved"?"#007451":"#87410a"));
            }
        }
        grid->resizeColumnsToContents();
        for(int c=0;c<6;++c)grid->setColumnWidth(c,grid->columnWidth(c)+12);
        grid->resizeRowsToContents();
        grid->verticalScrollBar()->setValue(position);
        note->setText((report.rows.isEmpty()?QString("No incidents in this period. "):QString())+
           "Availability uses monitored device time only. Totals are clipped to the selected period. Interrupted means observation stopped before recovery.");
        coverage->setText(QString("Monitored: %1    ·    Resolved: %2    ·    Interrupted: %3").arg(span(report.observed)).arg(report.resolved).arg(report.interrupted));
    };
    for(auto *c:{device,place,period})QObject::connect(c,&QComboBox::currentIndexChanged,&dialog,refresh);
    QTimer timer;
    QObject::connect(&timer,&QTimer::timeout,&dialog,refresh);
    QObject::connect(save,&QPushButton::clicked,&dialog,[&]{
        timer.stop();
        auto path=QFileDialog::getSaveFileName(&dialog,"Save history","SkySense-history.pdf","PDF (*.pdf)");
        if(!path.isEmpty() && allowed()){
            if(!path.endsWith(".pdf",Qt::CaseInsensitive))path+=".pdf";
            if(!pdf(path,summary,grid)) QMessageBox::warning(&dialog,"PDF","Unable to save the report.");
            else coverage->setText("Saved "+QFileInfo(path).fileName());
        }
        timer.start(3000);
    });
    refresh();timer.start(3000);dialog.exec();
}

struct Event {
    qint64 id;
    QString tag,station,reason,time;
    bool recovery;
    qint64 seconds;
    int count=1;
    QString heading() const {
        const QString subject=count>1?QString("%1 devices").arg(count):tag;
        return subject+(recovery?" recovered":" offline");
    }
    QString detail() const {
        return station+"  ·  "+(recovery?(count>1?"Connection restored":"Downtime "+span(seconds)):reason)+"  ·  "+time;
    }
};
static void groupEvent(QVector<Event> &out,Event e){
    if(e.reason=="Communication lost"){
        for(auto &existing:out)
            if(existing.reason==e.reason && existing.recovery==e.recovery &&
               existing.time==e.time && existing.station==e.station){
                existing.id=qMax(existing.id,e.id);existing.tag.clear();++existing.count;return;
            }
    }
    out.append(e);
}
static bool events(QVector<Event> &out){
    QSqlQuery q(db());
    if(!q.exec(R"SQL(
SELECT * FROM (
 SELECT ID_PANNE event_id, NUMERO_SERIE, NVL(NOM_STATION,'Unassigned') place, TYPE_PANNE,
 TO_CHAR(DATE_DEBUT,'YYYY-MM-DD HH24:MI:SS') moment,0 recovered,0 elapsed
 FROM HISTORIQUE_PANNE WHERE DATE_DEBUT>=TRUNC(SYSDATE)-29
 UNION ALL
 SELECT ID_FIN,NUMERO_SERIE,NVL(NOM_STATION,'Unassigned'),TYPE_PANNE,
 TO_CHAR(DATE_FIN,'YYYY-MM-DD HH24:MI:SS'),1,ROUND((DATE_FIN-DATE_DEBUT)*86400)
 FROM HISTORIQUE_PANNE WHERE FIN_MOTIF='Recovered' AND DATE_FIN>=TRUNC(SYSDATE)-29
 ORDER BY 1 DESC
) WHERE ROWNUM<=300
)SQL"))return false;
    while(q.next()) groupEvent(out,{q.value(0).toLongLong(),q.value(1).toString(),q.value(2).toString(),
        q.value(3).toString(),q.value(4).toString(),q.value(5).toInt()!=0,q.value(6).toLongLong()});
    return !q.lastError().isValid();
}
static QIcon bellIcon(){
    QPixmap pix(24,24);pix.fill(Qt::transparent);QPainter p(&pix);p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#1751b9"),1.9,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    QPainterPath path;path.moveTo(4,17);path.cubicTo(8,13,3,5,12,4);path.cubicTo(21,5,16,13,20,17);path.closeSubpath();
    p.drawPath(path);p.drawLine(12,2,12,4);p.drawArc(10,18,4,3,180*16,180*16);p.end();return QIcon(pix);
}
class AlertBell final:public QPushButton {
    QWidget *host;
    QFrame *toast;
    QPushButton *more;
    QLabel *message;
    QTimer hideTimer;
    ClickSound failureTone, recoveryTone;
    QVector<Event> recent;
    std::function<void(QString)> jump;
    qint64 account=0,seen=0,notified=0;
    QString key() const {return "equipmentAlerts/readThrough/"+QString::number(account);}
    void badge(){
        int n=0;
        for(const auto &e:recent)if(e.id>seen)++n;
        setText(n>99?"99+":n?QString::number(n):QString());
        setAccessibleName(QString("Equipment alerts, %1 unread").arg(n));
        setToolTip(accessibleName());
    }
    void mark(){
        if(recent.isEmpty())return;
        seen=recent.first().id;
        QSettings().setValue(key(),seen);
        badge();
    }
    void check(){
        if(!allowed()){
            hide();toast->hide();account=0;notified=0;recent.clear();return;
        }
        bool first=account!=AppSession::accountId();
        if(first){
            account=AppSession::accountId();seen=QSettings().value(key(),0).toLongLong();
            notified=0;recent.clear();toast->hide();badge();
        }
        show();
        QVector<Event> next;
        if(!events(next)){setToolTip("Alert history unavailable");return;}
        recent=next;badge();
        if(recent.isEmpty())return;
        const auto &event=recent.first();
        const bool alreadyAnnounced=StationLink::recentlyUnplugged() && !event.recovery
            && event.reason=="Communication lost" && event.station.trimmed().compare("Station Ariana",Qt::CaseInsensitive)==0;
        if(!first && !alreadyAnnounced && event.id>notified && event.id>seen)
            pop(event.heading()+"\n"+event.detail(),event.tag,event.recovery);
        notified=event.id;
    }
    void pop(const QString &text,const QString &tag,bool recovery){
            message->setText(text);
            message->setStyleSheet(QString("color:%1;font:600 13px 'Segoe UI';background:transparent;").arg(recovery?"#066348":"#a32037"));
            more->setProperty("tag",tag);
            more->setText(tag.isEmpty() ? "View history" : "View details");
            toast->setFixedWidth(qMin(490,host->width()-24));
            toast->adjustSize();toast->move(host->width()-toast->width()-14,72);
            toast->raise();toast->show();hideTimer.start(8500);
            auto &tone=recovery?recoveryTone:failureTone;
            if(tone.status()==ClickSound::Error) QApplication::beep();
            else tone.play();
    }
public:
    AlertBell(QWidget *parent,QWidget *workspace,std::function<void(QString)> navigate):
        QPushButton(parent),host(workspace),toast(new QFrame(workspace)),jump(std::move(navigate)){
        failureTone.setSource(QUrl("qrc:/assets/sounds/alert_offline.wav"));
        recoveryTone.setSource(QUrl("qrc:/assets/sounds/alert_online.wav"));
        for(auto *tone:{&failureTone,&recoveryTone}){
            tone->setLoopCount(1);
            tone->setVolume(0.48f);
        }
        setObjectName("equipmentAlertBell");setIcon(bellIcon());setIconSize(QSize(21,21));
        setFixedSize(58,36);setCursor(Qt::PointingHandCursor);
        setStyleSheet("QPushButton{background:#e8f1ff;color:#a51f36;font:700 13px 'Segoe UI';border:0;border-radius:12px;padding:2px;}QPushButton:hover{background:#d1e5ff;}");
        toast->setObjectName("equipmentToast");
        toast->setStyleSheet(monitorStyle()+"QFrame#equipmentToast{background:#ffffff;border:1px solid #bfd5ef;border-radius:12px;}");
        auto *v=new QVBoxLayout(toast);v->setContentsMargins(16,12,16,12);
        message=new QLabel;message->setTextFormat(Qt::PlainText);message->setWordWrap(true);v->addWidget(message);
        auto *actions=new QHBoxLayout;actions->addStretch();
        auto *dismiss=new QPushButton("Dismiss");actions->addWidget(dismiss);
        more=new QPushButton("View details");actions->addWidget(more);v->addLayout(actions);
        hide();toast->hide();hideTimer.setSingleShot(true);
        connect(updates(),&Updates::stationDisconnected,this,[this]{
            if(allowed()) pop("Station Ariana offline\nSensor connection lost",QString(),false);
        });
        connect(&hideTimer,&QTimer::timeout,toast,&QWidget::hide);
        connect(dismiss,&QPushButton::clicked,toast,&QWidget::hide);
        connect(more,&QPushButton::clicked,this,[this]{
            toast->hide();if(!allowed()||AppSession::accountId()!=account)return;
            jump(more->property("tag").toString());
        });
        connect(this,&QPushButton::clicked,this,[this]{
            if(!allowed()||AppSession::accountId()!=account)return;
            toast->hide();
            QMenu menu(this);
            menu.setStyleSheet("QMenu{background:white;color:#183455;border:1px solid #d6e4f5;}QMenu::item{padding:10px 15px;}QMenu::item:selected{background:#e3f0ff;}");
            auto *log=menu.addAction("Failure history");
            auto *read=menu.addAction("Mark all as read");
            read->setEnabled(!recent.isEmpty() && recent.first().id>seen);
            menu.addSeparator();
            if(recent.isEmpty())menu.addAction("No recent alerts")->setEnabled(false);
            for(const auto &e:recent.mid(0,10)){
                auto *action=menu.addAction((e.id>seen?QString("●  "):QString())+e.heading()+"   |   "+e.detail());
                action->setData(e.tag);
            }
            auto *choice=menu.exec(mapToGlobal(QPoint(0,height())));
            if(!allowed()||account!=AppSession::accountId()||!choice)return;
            if(choice==read)mark();
            else if(choice==log)history(this);
            else jump(choice->data().toString());
        });
        auto *poll=new QTimer(this);connect(poll,&QTimer::timeout,this,[this]{check();});poll->start(1800);
        connect(updates(),&Updates::synchronized,this,[this,poll]{poll->start();check();});
    }
};
QPushButton *bell(QWidget *parent,QWidget *workspace,std::function<void(QString)> navigate){
    return new AlertBell(parent,workspace,std::move(navigate));
}

}

