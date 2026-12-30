#include "staffschedule.h"
#include "apptheme.h"
#include "personnel.h"
#include "appsession.h"
#include <QSqlRecord>
#include <QSqlError>
#include <QtWidgets>
#include <QPdfWriter>
#include <QTextDocument>
#include <QSaveFile>
#include <QRegularExpression>
#include <memory>
#include <algorithm>
#include <QPrinter>
#include <QPrintPreviewWidget>
#include <QPrintDialog>

namespace StaffSchedule {
namespace {
const QColor navy("#172d4e"),muted("#52657d"),border("#d9e2ef");
QString identity(const Person &p) {
    return p.name;
}
QStringList cells(const Person &p,const Task *task,QDate day) {
    return {identity(p),p.function,task?task->timeText(day):QString("Not applicable"),
            task?task->type:QString("Not applicable"),task?task->title:QString("No recorded assignment"),
            p.status.trimmed().compare("Active",Qt::CaseInsensitive)==0 ? QString("Active") : QString("Inactive")};
}
QString dayTitle(const Snapshot &s) {return QLocale(QLocale::English).toString(s.day,"dddd, dd MMMM yyyy");}
QStringList headings() {return {"Staff member","Function","Time","Type","Work assignment","Status"};}
void style(QDialog *d) {
    const bool dark=AppTheme::dark();
    d->setStyleSheet(QString("QDialog{background:%1;color:%2;}QLabel{color:%2;}"
        "QTableWidget,QDateEdit,QComboBox{background:%3;color:%2;border:1px solid %4;padding:5px;selection-background-color:#5744b6;selection-color:white;}"
        "QHeaderView::section{background:%3;color:%2;padding:7px;border:1px solid %4;}"
        "QPushButton{background:%3;color:%2;padding:8px 14px;border:1px solid %4;border-radius:7px;}"
        "QPushButton#staffScheduleSave{background:#5744b6;color:white;}"
        "QPushButton:disabled{color:#8290a3;}").arg(dark?"#101e31":"#f5f6fc",dark?"#e3efff":"#172a49",dark?"#192c43":"#ffffff",dark?"#354c68":"#dce2ef"));
}
struct Row {QStringList text;qreal height;bool assigned;};
}
bool writePdf(const QString &path,const Snapshot &s,QString &error) {
    error.clear();
    if(!s.day.isValid()){error="Load a valid day before exporting.";return false;}
    QSaveFile file(path);if(!file.open(QIODevice::WriteOnly)){error=file.errorString();return false;}
    {
        QPdfWriter pdf(&file);pdf.setPageSize(QPageSize(QPageSize::A4));pdf.setPageOrientation(QPageLayout::Landscape);
        pdf.setPageMargins(QMarginsF(10,10,10,10));pdf.setResolution(144);
        pdf.setTitle(s.people.size()==1 ? "SkySense - Individual staff planning" : "SkySense - Daily staff work schedule");pdf.setCreator("SkySense");
        QPainter painter(&pdf);if(!painter.isActive()){error="Could not create the PDF.";return false;}
        constexpr qreal width=1100;
        const QVector<qreal> widths{210,155,145,115,345,130};
        const qreal scale=pdf.width()/width,height=pdf.height()/scale,bodyStart=174,bodyEnd=height-60;
        QFont font("Arial");font.setPixelSize(13);
        const QFontMetricsF metrics(font);
        QVector<QVector<Row>> pages(1);qreal used=bodyStart;int assignments=0;
        auto append=[&](const Person &person,const Task *task) {
            Row row{cells(person,task,s.day),60,bool(task)};
            for(int col=0;col<widths.size();++col)
                row.height=qMax(row.height,metrics.boundingRect(QRectF(0,0,widths[col]-18,10000),Qt::TextWordWrap,row.text[col]).height()+22);
            if(row.height>bodyEnd-bodyStart){error="An assignment is too long for a PDF page.";return false;}
            if(used+row.height>bodyEnd){pages.append(QVector<Row>{});used=bodyStart;}
            pages.last().append(row);used+=row.height;if(task && task->type!="Availability" && task->type!="Leave" && !task->id.startsWith("routine-"))++assignments;return true;
        };
        for(const auto &person:s.people) {
            if(person.tasks.isEmpty()){if(!append(person,nullptr))return false;}
            else for(const auto &task:person.tasks)if(!append(person,&task))return false;
        }
        auto draw=[&](const QRectF &rect,const QString &text,int size,const QColor &color,bool bold=false){
            QFont f("Arial");f.setPixelSize(size);f.setBold(bold);painter.setFont(f);painter.setPen(color);
            painter.drawText(rect,Qt::AlignLeft|Qt::AlignVCenter|Qt::TextWordWrap,text);
        };
        for(int page=0;page<pages.size();++page) {
            if(page && !pdf.newPage()){error="Could not add a PDF page.";return false;}
            painter.resetTransform();painter.scale(scale,scale);painter.setRenderHint(QPainter::Antialiasing);
            painter.fillRect(QRectF(0,0,width,82),navy);
            draw({20,9,1050,34},s.people.size()==1 ? "SkySense | Individual staff planning" : "SkySense | Daily staff work schedule",27,Qt::white,true);
            draw({20,47,1050,26},dayTitle(s)+" | Full day: 00:00 - 24:00",15,Qt::white);
            draw({0,88,width,24},QString("%1 staff member(s) | %2 recorded tasks | Generated %3")
                 .arg(s.people.size()).arg(assignments).arg(s.generated.toString("dd MMM yyyy HH:mm")),13,muted);
            draw({0,112,width,22},"Automatically planned tasks (09:00–17:00) are indicative, not confirmed.",13,muted);
            painter.fillRect(QRectF(0,140,width,34),navy);qreal x=0;
            for(int col=0;col<widths.size();++col){draw({x+9,140,widths[col]-18,34},headings()[col],13,Qt::white,true);x+=widths[col];}
            qreal y=bodyStart;
            if(pages[page].isEmpty())draw({12,y,width-24,50},"No staff records found.",16,muted);
            int index=0;
            for(const auto &row:pages[page]) {
                x=0;
                for(int col=0;col<widths.size();++col) {
                    QRectF rect(x,y,widths[col],row.height);
                    painter.fillRect(rect,index%2?Qt::white:QColor("#f1f5fa"));
                    painter.setPen(border);painter.drawRect(rect);
                    draw(rect.adjusted(9,8,-9,-8),row.text[col],13,navy);x+=widths[col];
                }
                y+=row.height;++index;
            }
            draw({0,height-50,width,24},"Times are local. Service end = scheduled start + planned duration. Maintenance end times are not recorded.",12,muted);
            draw({0,height-26,width,22},QString("Automatically planned tasks are not saved to the database. Cancelled tasks excluded. | Page %1 / %2").arg(page+1).arg(pages.size()),12,muted);
        }
        painter.end();
    }
    if(!file.commit()){error=file.errorString();return false;}return true;
}
// Individual weekly planning: one shared document for preview, print and PDF.
static QDialog *weeklyDialog(QWidget *parent,QDate reference,const QString &staffId) {
    auto *d=new QDialog(parent); d->setWindowTitle("SkySense | Weekly staff planning");
    d->resize(1420,800); d->setFont(QFont("Segoe UI",10)); style(d);
    auto *outer=new QVBoxLayout(d); outer->setContentsMargins(20,20,20,20); outer->setSpacing(12);
    auto *title=new QLabel("SkySense  /  Individual work planning",d); title->setStyleSheet("font-size:25px;font-weight:700;color:#176ac1;"); outer->addWidget(title);
    auto *bar=new QHBoxLayout;
    bar->addWidget(new QLabel("Employee",d));
    auto *employee=new QComboBox(d); employee->setObjectName("staffScheduleEmployee"); employee->setMinimumWidth(240);
    employee->addItem("Select an employee",QString());
    QString rosterError;
    if(AppSession::canOpen("Staff") && AppSession::stillValid()) {
        Personnel model; std::unique_ptr<QSqlQueryModel> roster(model.trier(Personnel::Tri::Nom));
        if(!roster) rosterError=model.derniereErreur();
        else {
            while(roster->canFetchMore()) roster->fetchMore();
            if(roster->lastError().isValid()) rosterError=roster->lastError().text();
            else for(int i=0;i<roster->rowCount();++i) {
                const auto r=roster->record(i);
                const QString id=r.value("ID_PERSONNEL").toString();
                if(id.isEmpty()) continue;
                const QString name=(r.value("NOM").toString()+" "+r.value("PRENOM").toString()).trimmed();
                employee->addItem(name+" — "+r.value("FONCTION").toString(),id);
            }
        }
    } else rosterError="Sign in as the administrator or Staff manager.";
    const int initial=employee->findData(staffId); employee->setCurrentIndex(initial>0?initial:0);
    bar->addWidget(employee,1); bar->addWidget(new QLabel("Select week",d));
    auto *date=new QDateEdit(reference.isValid()?reference:QDate::currentDate(),d); date->setCalendarPopup(true); date->setDisplayFormat("dd MMM yyyy"); bar->addWidget(date);
    auto *loadButton=new QPushButton("Show planning",d); bar->addWidget(loadButton); bar->addStretch(); outer->addLayout(bar);
    auto *split=new QSplitter(Qt::Horizontal,d); outer->addWidget(split,1);
    auto *left=new QWidget(split); auto *ll=new QVBoxLayout(left);
    auto *personLabel=new QLabel(left); personLabel->setWordWrap(true); personLabel->setStyleSheet("font-size:18px;font-weight:700;"); ll->addWidget(personLabel);
    auto *summary=new QLabel(left); summary->setWordWrap(true); ll->addWidget(summary);
    auto *table=new QTableWidget(0,5,left); table->setHorizontalHeaderLabels({"Day / Date","Hours","Type","Assignment","Status"});
    table->setEditTriggers(QAbstractItemView::NoEditTriggers); table->setWordWrap(true); table->verticalHeader()->hide(); table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents); table->horizontalHeader()->setSectionResizeMode(3,QHeaderView::Stretch); ll->addWidget(table,1);
    auto *note=new QLabel("Routine hours 09:00–17:00 are proposed, not confirmed. Recorded assignments take priority. Unknown end times are excluded from hour totals.",left); note->setWordWrap(true); ll->addWidget(note);
    auto *right=new QWidget(split); auto *rl=new QVBoxLayout(right); auto *previewTitle=new QLabel("PDF Preview",right); previewTitle->setStyleSheet("font-size:18px;font-weight:700;"); rl->addWidget(previewTitle);
    auto printer=std::make_shared<QPrinter>(QPrinter::HighResolution); printer->setPageSize(QPageSize(QPageSize::A4)); printer->setPageOrientation(QPageLayout::Portrait); printer->setPageMargins(QMarginsF(12,12,12,12),QPageLayout::Millimeter);
    auto doc=std::make_shared<QTextDocument>(); doc->setDefaultFont(QFont("Arial",10));
    auto *preview=new QPrintPreviewWidget(printer.get(),right); preview->setZoomMode(QPrintPreviewWidget::FitInView); rl->addWidget(preview,1);
    QObject::connect(preview,&QPrintPreviewWidget::paintRequested,d,[doc,printer](QPrinter *p){doc->print(p);});
    split->addWidget(left); split->addWidget(right); split->setSizes({650,730});
    auto *actions=new QHBoxLayout; auto *status=new QLabel(d); status->setWordWrap(true); outer->addWidget(status); actions->addStretch();
    auto *save=new QPushButton("Download PDF",d); save->setObjectName("staffScheduleSave"); auto *print=new QPushButton("Print",d); auto *close=new QPushButton("Close",d); actions->addWidget(save); actions->addWidget(print); actions->addWidget(close); outer->addLayout(actions);
    QObject::connect(close,&QPushButton::clicked,d,&QDialog::accept);
    auto refresh=[=](){
        save->setEnabled(false); print->setEnabled(false); table->setRowCount(0); doc->clear(); preview->updatePreview(); personLabel->clear(); summary->clear();
        const QString chosenId=employee->currentData().toString();
        if(!rosterError.isEmpty()){status->setText(rosterError);return;}
        if(chosenId.isEmpty()){status->setText("Select an employee to display their weekly planning.");return;}
        QDate monday=date->date().addDays(1-date->date().dayOfWeek()); QString name,role,error,rows; int days=0; qint64 minutes=0; bool unknown=false;
        for(int i=0;i<7;++i){
            QDate day=monday.addDays(i); Snapshot snapshot;
            if(!load(day,snapshot,error)){status->setText(error);table->setRowCount(0);return;}
            const Person *person=nullptr; for(const auto &p:snapshot.people)if(p.id==chosenId){person=&p;break;}
            if(!person){status->setText("Selected employee not found.");table->setRowCount(0);return;}
            name=person->name; role=person->function; bool working=false; QVector<QPair<QDateTime,QDateTime>> intervals;
            auto add=[&](QStringList values,bool /*proposed*/){
                int r=table->rowCount();table->insertRow(r); for(int c=0;c<values.size();++c){auto *item=new QTableWidgetItem(values[c]);item->setToolTip(values[c]);table->setItem(r,c,item);}
                rows+=QString("<tr bgcolor='%1'>").arg(r%2?"#ffffff":"#eef4fb");
                for(const auto &v:values)rows+="<td>"+v.toHtmlEscaped().replace("\n","<br/>")+"</td>";
                rows+="</tr>";
            };
            for(const auto &task:person->tasks){
                bool proposed=task.id.startsWith("routine-") && task.type!="Availability" && task.type!="Leave";
                bool work=task.type!="Availability" && task.type!="Leave"; working|=work;
                if(work && task.start.isValid() && task.end.isValid()){
                    QDateTime a=qMax(task.start,QDateTime(day,QTime(0,0))), b=qMin(task.end,QDateTime(day.addDays(1),QTime(0,0))); if(a<b)intervals.append(qMakePair(a,b));
                }else if(work)unknown=true;
                add({QLocale(QLocale::English).toString(day,"ddd dd MMM"),task.timeText(day),task.type,task.title,proposed?QString("Proposed"):task.status},proposed);
            }
            if(person->tasks.isEmpty())add({QLocale(QLocale::English).toString(day,"ddd dd MMM"),"—","—","No recorded assignment","Not assigned"},false);
            if(working)++days;
            std::sort(intervals.begin(),intervals.end(),[](const auto &a,const auto &b){return a.first<b.first;});
            QDateTime a,b; for(const auto &it:intervals){if(!a.isValid()){a=it.first;b=it.second;}else if(it.first<=b){b=qMax(b,it.second);}else{minutes+=a.secsTo(b)/60;a=it.first;b=it.second;}} if(a.isValid())minutes+=a.secsTo(b)/60;
        }
        QString period=monday.toString("dd MMM yyyy")+" – "+monday.addDays(6).toString("dd MMM yyyy");
        QString totals=QString("%1 work days | %2 h %3 min known planned time%4").arg(days).arg(minutes/60).arg(minutes%60).arg(unknown?" (partial total)":"");
        personLabel->setText(name+"  |  "+role);summary->setText(period+"\n"+totals); table->resizeRowsToContents();
        QString html="<table width='100%' cellpadding='12' bgcolor='#172d4e'><tr><td><span style='color:white;font-size:22pt;font-weight:bold;'>SkySense</span><br/><span style='color:#dbeafe;'>Smart Weather</span></td><td align='right' style='color:white;font-size:15pt;'>Individual work planning<br/>"+period.toHtmlEscaped()+"</td></tr></table>";
        html+="<h2 style='color:#172d4e;'>"+name.toHtmlEscaped()+"</h2><p>Function: "+role.toHtmlEscaped()+"</p><p style='color:#176ac1;font-weight:bold;'>"+totals.toHtmlEscaped()+"</p>";
        html+="<table width='100%' cellspacing='0' cellpadding='6' border='1' style='border-color:#d9e2ef;'><thead><tr bgcolor='#172d4e' style='color:white;'><th>Day / Date</th><th>Hours</th><th>Type</th><th>Assignment</th><th>Status</th></tr></thead>"+rows+"</table><p style='color:#52657d;'>Routine tasks are proposals, not confirmed assignments. Unknown end times are excluded. Overlapping intervals counted once. Times are local.</p><p style='color:#176ac1;'>SkySense – Smart Weather | Generated "+QDateTime::currentDateTime().toString("dd MMM yyyy HH:mm")+"</p>";
        doc->setHtml(html); preview->updatePreview(); status->setText("Planning loaded from Oracle. Select Download PDF or Print.");save->setEnabled(true); print->setEnabled(true);
    };
    QObject::connect(loadButton,&QPushButton::clicked,d,refresh);
    QObject::connect(employee,&QComboBox::currentIndexChanged,d,[=](int){refresh();});
    QObject::connect(date,&QDateEdit::dateChanged,d,[=]{refresh();});
    QObject::connect(save,&QPushButton::clicked,d,[=]{
        QString path=QFileDialog::getSaveFileName(d,"Save weekly planning",QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)+"/SkySense_Planning_"+QString(employee->currentText().section(" — ",0,0)).replace(QRegularExpression("[^a-zA-Z0-9_-]"),"_")+"_"+date->date().addDays(1-date->date().dayOfWeek()).toString(Qt::ISODate)+".pdf","PDF (*.pdf)");if(path.isEmpty())return;if(!path.endsWith(".pdf",Qt::CaseInsensitive))path+=".pdf";
        QSaveFile file(path); if(!file.open(QIODevice::WriteOnly)){QMessageBox::warning(d,"PDF",file.errorString());return;}
        {QPdfWriter pdf(&file);pdf.setPageSize(QPageSize(QPageSize::A4));pdf.setPageMargins(QMarginsF(12,12,12,12));pdf.setResolution(144);pdf.setTitle("SkySense - Individual work planning");doc->print(&pdf);}
        if(!file.commit()){QMessageBox::warning(d,"PDF",file.errorString());return;} status->setText("PDF saved: "+path);
    });
    QObject::connect(print,&QPushButton::clicked,d,[=]{QPrinter p(QPrinter::HighResolution);p.setPageSize(QPageSize(QPageSize::A4));p.setPageMargins(QMarginsF(12,12,12,12),QPageLayout::Millimeter);QPrintDialog dialog(&p,d);if(dialog.exec()==QDialog::Accepted)doc->print(&p);});
    refresh(); return d;
}
QDialog *dialog(QWidget *parent,QDate reference,const QString &staffId) {
    if(!staffId.isEmpty())return weeklyDialog(parent,reference,staffId);
    auto *d=new QDialog(parent);d->setObjectName("staffScheduleDialog");d->setWindowTitle(staffId.isEmpty()?"Daily staff work schedule - SkySense":"Individual staff planning - SkySense");d->resize(1200,760);
    d->setFont(QFont("Segoe UI",10));style(d);QObject::connect(AppTheme::instance(),&AppTheme::changed,d,[=]{style(d);});
    auto *layout=new QVBoxLayout(d);auto *heading=new QLabel(staffId.isEmpty()?"Daily staff work schedule":"Individual staff planning",d);heading->setStyleSheet("font-size:24px;font-weight:700;");layout->addWidget(heading);
    auto *info=new QLabel(staffId.isEmpty()?"A full day of service and maintenance assignments for every staff member.":"Work schedule for the selected staff member. Choose a date and download their individual PDF.",d);info->setWordWrap(true);layout->addWidget(info);
    auto *bar=new QHBoxLayout;bar->addWidget(new QLabel("Work date",d));auto *day=new QDateEdit(reference.isValid()?reference:QDate::currentDate(),d);
    day->setObjectName("staffScheduleDate");day->setLocale(QLocale(QLocale::English));day->setDisplayFormat("dd MMM yyyy");day->setCalendarPopup(true);bar->addWidget(day);
    auto *reload=new QPushButton("Load day",d);reload->setObjectName("staffScheduleLoad");bar->addWidget(reload);bar->addStretch();bar->addWidget(new QLabel("Full day: 00:00 - 24:00",d));layout->addLayout(bar);
    auto *grid=new QTableWidget(0,6,d);grid->setObjectName("staffScheduleTable");grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
    grid->setSelectionBehavior(QAbstractItemView::SelectRows);grid->setWordWrap(true);grid->verticalHeader()->hide();grid->setMinimumHeight(300);
    grid->setHorizontalHeaderLabels(headings());grid->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    const QList<int> widths{210,160,155,115,350,135};for(int i=0;i<widths.size();++i)grid->setColumnWidth(i,widths[i]);
    grid->horizontalHeader()->setSectionResizeMode(4,QHeaderView::Stretch);layout->addWidget(grid,1);
    auto *status=new QLabel(d);status->setObjectName("staffScheduleStatus");status->setWordWrap(true);layout->addWidget(status);
    auto *note=new QLabel("Automatically planned tasks (09:00–17:00, weekdays) are not saved or confirmed. Actual assignments take priority.",d);note->setWordWrap(true);layout->addWidget(note);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Close,d);auto *save=buttons->addButton("Download PDF",QDialogButtonBox::ActionRole);save->setObjectName("staffScheduleSave");layout->addWidget(buttons);
    QObject::connect(buttons,&QDialogButtonBox::rejected,d,&QDialog::reject);
    auto snapshot=std::make_shared<Snapshot>();
    auto loadDay=[=] {
        QString error;save->setEnabled(false);
        if(!load(day->date(),*snapshot,error)){grid->setRowCount(0);status->setText(error);return false;}
        if(!staffId.isEmpty()) {
            for(int i=snapshot->people.size()-1;i>=0;--i)
                if(snapshot->people[i].id!=staffId) snapshot->people.removeAt(i);
            if(snapshot->people.isEmpty()) {grid->setRowCount(0);status->setText("Selected staff member not found.");return false;}
        }
        grid->setRowCount(0);int assignments=0;
        auto append=[&](const Person &person,const Task *task){
            const int row=grid->rowCount();grid->insertRow(row);const auto values=cells(person,task,snapshot->day);
            for(int col=0;col<values.size();++col){auto *item=new QTableWidgetItem(values[col]);item->setToolTip(values[col]);if(col==0)item->setData(Qt::UserRole,person.id);grid->setItem(row,col,item);}
            if(task && task->type!="Availability" && task->type!="Leave" && !task->id.startsWith("routine-"))++assignments;
        };
        for(const auto &person:snapshot->people) {
            if(person.tasks.isEmpty())append(person,nullptr);else for(const auto &task:person.tasks)append(person,&task);
        }
        grid->resizeRowsToContents();for(int row=0;row<grid->rowCount();++row)grid->setRowHeight(row,qMax(58,grid->rowHeight(row)));
        status->setText(dayTitle(*snapshot)+QString(" | %1 staff members | %2 recorded tasks").arg(snapshot->people.size()).arg(assignments));save->setEnabled(true);return true;
    };
    QObject::connect(day,&QDateEdit::dateChanged,d,[=]{save->setEnabled(false);status->setText("Click Load day to refresh the schedule for this date.");});
    QObject::connect(reload,&QPushButton::clicked,d,[=]{loadDay();});
    QObject::connect(save,&QPushButton::clicked,d,[=]{
        if(!loadDay())return;
        QString path=QFileDialog::getSaveFileName(d,"Save daily staff work schedule",QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)+"/SkySense_Staff_Work_Planning_"+(staffId.isEmpty()?QString():QString(staffId).replace(QRegularExpression("[^a-zA-Z0-9_-]"),"_")+"_")+snapshot->day.toString(Qt::ISODate)+".pdf","PDF (*.pdf)");
        if(path.isEmpty())return;
        if(!path.endsWith(".pdf",Qt::CaseInsensitive))path+=".pdf";
        QString error;if(!writePdf(path,*snapshot,error)){QMessageBox::warning(d,"PDF export",error);return;}
        status->setText("PDF saved: "+path);QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    });
    loadDay();return d;
}
void show(QWidget *parent,QDate day,const QString &staffId){std::unique_ptr<QDialog> d(weeklyDialog(parent,day,staffId));d->showMaximized();d->exec();}
}
