#include "staffoncall.h"
#include "planningpersonnel.h"
#include "appsession.h"
#include <QtWidgets>
#include <QSqlQuery>
#include <QSqlError>
#include <QPdfWriter>
#include <QSaveFile>
#include <QPageSize>
#include <QDesktopServices>
#include <QUrl>
#include <algorithm>
#include <functional>

namespace StaffOnCall {
namespace {
struct Forecaster { QString id, name; };
using Roster = QList<Forecaster>;
QDate monday(QDate day) { return day.addDays(1-day.dayOfWeek()); }
QString dateText(QDate day) { return QLocale(QLocale::French, QLocale::France).toString(day,"dddd dd/MM/yyyy"); }
bool generate(QDate start, Roster &result, QString &error) {
    result.clear(); error.clear();
    if (!AppSession::canOpen("Staff") || !AppSession::stillValid()) { error="Your Staff session is no longer valid. Sign out and sign in again."; return false; }
    QSqlQuery q;
    if (!q.exec("SELECT ID_PERSONNEL, PRENOM || ' ' || NOM FROM STAFF_PERSONNEL WHERE LOWER(TRIM(STATUT))='active' AND LOWER(TRIM(FONCTION))='weather forecaster' ORDER BY NOM, PRENOM, ID_PERSONNEL")) { error=q.lastError().text(); return false; }
    Roster people;
    while(q.next()) people.append({q.value(0).toString(),q.value(1).toString()});
    if(q.lastError().isValid()) { error=q.lastError().text(); return false; }
    q.finish();
    QList<QList<int>> available;
    for(int d=0;d<7;++d) {
        QList<int> choices;
        for(int i=0;i<people.size();++i) {
            PlanningPersonnel::Bilan b;
            if(!PlanningPersonnel::analyser(people[i].id,start.addDays(d),start.addDays(d),b,error)) return false;
            if(b.motifs.isEmpty() && b.affectations.isEmpty()) choices.append(i);
        }
        available.append(choices);
    }
    // Maximize covered days; a vacant day breaks consecutive duty.
    // Dynamic programming over (day, previous forecaster) avoids exponential search.
    QHash<QString,int> memo;
    std::function<int(int,int)> best=[&](int day,int previous) {
        if(day==7) return 0;
        const QString key=QString::number(day)+":"+QString::number(previous);
        if(memo.contains(key)) return memo.value(key);
        int score=best(day+1,-1);
        for(int i:available[day]) if(i!=previous) score=qMax(score,1+best(day+1,i));
        memo.insert(key,score); return score;
    };
    QList<int> counts; for(int i=0;i<people.size();++i) counts.append(0);
    int previous=-1;
    for(int day=0;day<7;++day) {
        auto choices=available[day];
        std::stable_sort(choices.begin(),choices.end(),[&](int a,int b){return counts[a]<counts[b];});
        int chosen=-1;
        for(int i:choices) if(i!=previous && 1+best(day+1,i)==best(day,previous)) { chosen=i; break; }
        if(chosen<0) result.append(Forecaster{QString(),QStringLiteral("NON COUVERT — à affecter")});
        else { result.append(people[chosen]); ++counts[chosen]; }
        previous=chosen;
    }
    return true;
}
bool writePdf(const QString &path,QDate start,const Roster &roster,QString &error) {
    QSaveFile file(path);
    if(!file.open(QIODevice::WriteOnly)) { error=file.errorString(); return false; }
    {
        QPdfWriter pdf(&file); pdf.setPageSize(QPageSize(QPageSize::A4)); pdf.setPageMargins(QMarginsF(12,12,12,12)); pdf.setResolution(144);
        pdf.setTitle("SkySense - Planning des astreintes météo"); pdf.setCreator("SkySense");
        QPainter p(&pdf); if(!p.isActive()) { error="Could not create PDF."; return false; }
        p.scale(pdf.width()/760.0,pdf.height()/1080.0);
        p.setRenderHint(QPainter::Antialiasing);
        auto text=[&](QRectF r,const QString &s,int size,QColor color,bool bold=false,int flags=Qt::AlignLeft|Qt::AlignVCenter) { QFont f("Arial"); f.setPixelSize(size); f.setBold(bold); p.setFont(f); p.setPen(color); p.drawText(r,flags,s); };
        const QColor navy("#142c4c"), muted("#50657e"), teal("#087f86");
        p.fillRect(QRectF(0,0,760,125),navy);
        text({22,12,716,30},"SKYSENSE  /  WEATHER OPERATIONS",18,Qt::white,true);
        text({22,48,716,42},"Planning des astreintes météo",32,Qt::white,true);
        text({22,91,716,24},"Du "+start.toString("dd/MM/yyyy")+" au "+start.addDays(6).toString("dd/MM/yyyy"),17,Qt::white);
        int covered=0; for(const auto &person:roster) if(!person.id.isEmpty()) ++covered;
        text({0,145,760,36},QString("%1/7 jours couverts — %2").arg(covered).arg(covered==7?QStringLiteral("Planning complet"):QStringLiteral("Planning incomplet")),23,covered==7?teal:QColor("#b42318"),true);
        text({0,188,760,28},"Surveillance : tempêtes, canicules et inondations.",17,muted);
        p.fillRect(QRectF(0,240,760,42),navy);
        text({12,240,208,42},"Jour / date",16,Qt::white,true);
        text({232,240,300,42},"Prévisionniste d'astreinte",16,Qt::white,true);
        text({555,240,193,42},"Mission",16,Qt::white,true);
        for(int i=0;i<roster.size();++i) {
            const int y=282+i*69;
            p.fillRect(QRectF(0,y,760,69),i%2?QColor("#ffffff"):QColor("#edf4fa"));
            text({12,qreal(y+4),210,60},dateText(start.addDays(i)),16,navy,true,Qt::AlignVCenter|Qt::TextWordWrap);
            text({232,qreal(y+4),310,60},roster[i].name,17,roster[i].id.isEmpty()?QColor("#b42318"):navy,true,Qt::AlignVCenter|Qt::TextWordWrap);
            text({555,qreal(y+4),193,60},roster[i].id.isEmpty()?QStringLiteral("À affecter"):QStringLiteral("Veille et suivi\ndes alertes"),15,muted,false,Qt::AlignVCenter|Qt::TextWordWrap);
        }
        text({0,790,760,35},"Règles de rotation",22,navy,true);
        text({0,830,760,78},"• Objectif : un prévisionniste disponible chaque jour.\n• Aucune astreinte consécutive dans cette semaine.\n• Les jours non couverts doivent être complétés avant diffusion.",16,muted,false,Qt::AlignLeft|Qt::AlignTop|Qt::TextWordWrap);
        text({0,930,760,55},"Planning généré à partir des données disponibles au moment de l'export.\nVérifier la rotation avec les semaines voisines avant diffusion.",15,muted,false,Qt::AlignLeft|Qt::AlignTop|Qt::TextWordWrap);
        text({0,1030,760,30},"SkySense HR  |  "+QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm"),14,muted);
        p.end();
    }
    if(!file.commit()) { error=file.errorString(); return false; } return true;
}
}
void show(QWidget *parent,QDate reference) {
    if(!AppSession::canOpen("Staff") || !AppSession::stillValid()) {
        QMessageBox::warning(parent,"Weather on-call","Your Staff session is no longer valid. Sign out and sign in again."); return;
    }
    // Read-only export, available to authorized Staff users as well as administrators.
    const QDate start=monday(reference.isValid()?reference:QDate::currentDate());
    Roster roster; QString error;
    if(!generate(start,roster,error)) { QMessageBox::warning(parent,"Weather on-call",error); return; }
    QString path=QFileDialog::getSaveFileName(parent,"Export weekly weather on-call schedule",
        "SkySense_astreintes_"+start.toString(Qt::ISODate)+".pdf","PDF (*.pdf)");
    if(path.isEmpty()) return;
    if(!path.endsWith(".pdf",Qt::CaseInsensitive)) path+=".pdf";
    if(!writePdf(path,start,roster,error)) { QMessageBox::warning(parent,"PDF export",error); return; }
    if(!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
        QMessageBox::information(parent,"PDF export","Weekly schedule saved:\n"+path);
}
}
