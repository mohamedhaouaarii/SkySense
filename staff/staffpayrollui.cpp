#include "staffpayrollui.h"
#include "staffmail.h"
#include "staffbonus.h"
#include "staffid.h"
#include "apptheme.h"
#include <QtWidgets>
#include <QtPrintSupport>
#include <QPdfWriter>
#include <QSaveFile>
#include <algorithm>
#include <memory>
#include <cmath>

using namespace StaffPayroll;
namespace StaffPayrollUi {
namespace {
QString monthName(QDate d){return QLocale(QLocale::English).toString(d,"MMMM yyyy");}
void theme(QDialog *d) {
    const bool dark=AppTheme::dark();
    d->setStyleSheet(QString(
        "QDialog#staffHrDialog{background:%1;color:%2;}"
        "QDialog#staffHrDialog QLabel,QDialog#staffHrDialog QCheckBox{color:%2;}"
        "QGroupBox{background:%3;color:%2;border:1px solid %4;border-radius:12px;margin-top:18px;padding:18px 12px 10px;}"
        "QGroupBox::title{subcontrol-origin:margin;left:16px;padding:0 5px;}"
        "QLineEdit,QTextEdit,QComboBox,QDateEdit,QSpinBox,QDoubleSpinBox,QTableWidget{background:%3;color:%2;border:1px solid %4;border-radius:5px;padding:6px;selection-background-color:#0878ed;selection-color:white;}"
        "QHeaderView::section{background:%1;color:%2;padding:8px;border:0;}"
        "QPushButton{background:%3;color:%2;border:1px solid %4;border-radius:7px;padding:9px 16px;}"
        "QPushButton:hover{border-color:#0878ed;} QPushButton:disabled{color:#8090a8;}"
        "QPushButton[primary=true]{background:#0878ed;color:white;border:0;}"
        "QLabel[heading=true]{font-size:25px;font-weight:700;}"
    ).arg(dark?"#101e31":"#f4f8ff",dark?"#e3efff":"#122d52",dark?"#192c43":"#ffffff",dark?"#354c68":"#d6e3f6"));
}
QDialog *base(QWidget *parent,const QString &title,int w=1180,int h=790) {
    auto *d=new QDialog(parent);d->setObjectName("staffHrDialog");d->setWindowTitle(title);
    d->setFont(QFont("Segoe UI",10));d->setLocale(QLocale(QLocale::English,QLocale::UnitedKingdom));d->resize(w,h);theme(d);
    QObject::connect(AppTheme::instance(),&AppTheme::changed,d,[d]{theme(d);d->update();});
    return d;
}
QPushButton *button(const QString &text,QWidget *p,bool primary=false){auto *b=new QPushButton(text,p);b->setProperty("primary",primary);return b;}
QLabel *heading(const QString &text,QWidget *p){auto *l=new QLabel(text,p);l->setProperty("heading",true);return l;}
QDialogButtonBox *closeButtons(QDialog *d,QVBoxLayout *layout){auto *box=new QDialogButtonBox(QDialogButtonBox::Close,d);QObject::connect(box,&QDialogButtonBox::rejected,d,&QDialog::reject);layout->addWidget(box);return box;}
QTableWidget *table(QWidget *p,const QStringList &columns){auto *t=new QTableWidget(p);t->setColumnCount(columns.size());t->setHorizontalHeaderLabels(columns);t->verticalHeader()->hide();t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);t->horizontalHeader()->setStretchLastSection(true);t->setSelectionBehavior(QAbstractItemView::SelectRows);t->setSelectionMode(QAbstractItemView::SingleSelection);t->setEditTriggers(QAbstractItemView::NoEditTriggers);return t;}
void row(QTableWidget *t,int r,const QStringList &values){for(int c=0;c<values.size();++c){auto *i=new QTableWidgetItem(values[c]);i->setToolTip(values[c]);t->setItem(r,c,i);}}
QDateEdit *monthField(QDate date,QWidget *p){auto *m=new QDateEdit(QDate(date.year(),date.month(),1),p);m->setDisplayFormat("MMMM yyyy");m->setCalendarPopup(true);return m;}
bool read(Snapshot &s,QWidget *p){QString e;if(load(s,e))return true;QMessageBox::warning(p,"Staff payroll",e);return false;}
void run(QDialog *d){d->exec();delete d;}

class Chart final:public QWidget {
public:
    int kind;Snapshot snapshot;QDate month;
    Chart(int k,QWidget *p):QWidget(p),kind(k){setMinimumSize(k==0?400:260,225);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);}
    void paintEvent(QPaintEvent *)override {
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);const bool dark=AppTheme::dark();const QColor text=dark?QColor("#dfebff"):QColor("#123154");
        p.setPen(QPen(dark?QColor("#354c68"):QColor("#d6e3f6")));p.setBrush(dark?QColor("#192c43"):Qt::white);p.drawRoundedRect(rect().adjusted(1,1,-2,-2),12,12);
        p.setPen(text);p.setFont(QFont("Segoe UI",10,QFont::DemiBold));p.drawText(QRect(15,10,width()-30,24),Qt::AlignLeft,kind==0?"Leave taken vs accrued":kind==1?"Bonus reduction ranking":"Top 5 - leave taken");
        if(kind==1){
            struct Entry { QString name; int days; int rate; bool salarySet; qint64 deduction; };
            QVector<Entry> entries;
            const QDate first(month.year(),month.month(),1);
            const QDate through=qMin(first.addMonths(1).addDays(-1),QDate::currentDate());
            int totalRate=0; qint64 totalDeduction=0; int missing=0;
            for(const auto &person:snapshot.people){
                if(through<first || (person.joined.isValid() && person.joined>through))continue;
                const int days=StaffBonus::absenceDates(person,snapshot.periods,first,through).size();
                const int rate=StaffBonus::reduction(days);
                const bool salarySet=person.salarySet && person.salary>=0;
                const qint64 deduction=salarySet?StaffBonus::amount(person.salary,100)-StaffBonus::amount(person.salary,100-rate):0;
                entries.append({person.name,days,rate,salarySet,deduction});
                totalRate+=rate;totalDeduction+=deduction;if(!salarySet)++missing;
            }
            std::sort(entries.begin(),entries.end(),[](const Entry &a,const Entry &b){
                if(a.rate!=b.rate)return a.rate<b.rate;
                if(a.days!=b.days)return a.days<b.days;
                return a.name.localeAwareCompare(b.name)<0;
            });
            p.setFont(QFont("Segoe UI",8));
            p.drawText(15,45,"Lowest to highest | "+monthName(first));
            if(entries.isEmpty()){p.drawText(15,65,"No eligible employees for this month.");return;}
            p.drawText(15,63,QString("%1 employees | Average: %2%").arg(entries.size()).arg(double(totalRate)/entries.size(),0,'f',1));
            p.drawText(15,81,"Known deductions: "+money(totalDeduction,snapshot.rules));
            p.drawText(15,99,QString("%1 missing salaries | Calendar days").arg(missing));
            for(int i=0;i<entries.size();++i){
                const auto &e=entries[i];const int y=112+i*47;
                const QColor color=e.rate<=20?QColor("#16805a"):e.rate<=50?QColor("#d09a22"):QColor("#dc5353");
                const QString label=QString("%1. %2").arg(i+1).arg(e.name);
                p.setPen(text);p.drawText(QRect(15,y,width()-80,17),Qt::AlignVCenter,p.fontMetrics().elidedText(label,Qt::ElideRight,width()-85));
                p.drawText(QRect(width()-65,y,50,17),Qt::AlignRight|Qt::AlignVCenter,QString::number(e.rate)+"%");
                p.fillRect(QRect(15,y+19,width()-30,9),dark?QColor("#354c68"):QColor("#e4effc"));
                p.fillRect(QRect(15,y+19,(width()-30)*e.rate/100,9),color);
                p.drawText(15,y+42,QString("%1 d | %2").arg(e.days).arg(e.salarySet?money(e.deduction,snapshot.rules):QString("Salary not set")));
            }
            return;
        }
        QVector<double> taken(12),accrued(12);QVector<QPair<QString,int>> ranking;int totalLeave=0,totalAbsence=0;
        for(const auto &person:snapshot.people){int total=0;for(int i=0;i<12;++i){auto pay=calculate(person,snapshot.periods,QDate(month.year(),i+1,1),snapshot.rules);taken[i]+=pay.leaveDays;accrued[i]+=pay.accrued;total+=pay.leaveDays;totalAbsence+=pay.absenceDays;}totalLeave+=total;if(total)ranking.append({person.name,total});}
        p.setFont(QFont("Segoe UI",8));
        if(kind==0){
            double max=1;for(auto n:taken)max=qMax(max,n);for(auto n:accrued)max=qMax(max,n);max=std::ceil(max/5)*5;
            const QRectF plot(36,75,width()-70,110);p.setPen(dark?QColor("#37506d"):QColor("#dce9f9"));
            for(int i=0;i<=4;++i){double y=plot.bottom()-plot.height()*i/4;p.drawLine(QPointF(plot.left(),y),QPointF(plot.right(),y));p.setPen(text);p.drawText(QRectF(3,y-8,29,16),Qt::AlignRight,QString::number(max*i/4,'f',0));p.setPen(dark?QColor("#37506d"):QColor("#dce9f9"));}
            p.setPen(text);p.drawText(15,53,"Days: blue taken / pale accrued");p.drawText(15,214,"Line: utilization (%) on right axis");
            QPainterPath path;bool segment=false;double rateMax=100;for(int i=0;i<12;++i)if(accrued[i]>0)rateMax=qMax(rateMax,100*taken[i]/accrued[i]);rateMax=std::ceil(rateMax/50)*50;
            for(int i=0;i<12;++i){double x=plot.left()+plot.width()*(i+.5)/12;double bw=plot.width()/29;
                p.fillRect(QRectF(x-bw,plot.bottom()-taken[i]/max*plot.height(),bw-1,taken[i]/max*plot.height()),QColor("#0878ff"));
                p.fillRect(QRectF(x,plot.bottom()-accrued[i]/max*plot.height(),bw-1,accrued[i]/max*plot.height()),QColor("#a9d7ff"));
                p.setPen(text);p.drawText(QRectF(x-15,plot.bottom()+4,30,18),Qt::AlignCenter,QLocale(QLocale::English).monthName(i+1,QLocale::ShortFormat));
                if(accrued[i]>0){QPointF point(x,plot.bottom()-(100*taken[i]/accrued[i])/rateMax*plot.height());if(segment)path.lineTo(point);else path.moveTo(point);segment=true;}else segment=false;
            }
            p.setPen(QPen(dark?QColor("#c3beff"):QColor("#3b328c"),2));p.drawPath(path);p.setPen(text);p.drawText(QRectF(width()-33,68,32,20),Qt::AlignCenter,QString::number(rateMax,'f',0));p.drawText(width()-26,185,"0");
        } else {
            std::stable_sort(ranking.begin(),ranking.end(),[](auto a,auto b){return a.second>b.second;});
            if(ranking.isEmpty()){p.drawText(rect().adjusted(15,40,-15,-10),Qt::AlignCenter,"No leave taken in this year.");return;}
            for(int i=0;i<qMin(5,ranking.size());++i){double y=53+i*31;int labelWidth=qMin(120,width()/2);p.setPen(text);p.drawText(QRectF(12,y,labelWidth,22),Qt::AlignVCenter,p.fontMetrics().elidedText(ranking[i].first,Qt::ElideRight,labelWidth-4));double w=(width()-labelWidth-57)*double(ranking[i].second)/ranking[0].second;p.fillRect(QRectF(labelWidth+16,y+4,w,15),QColor("#1685ff"));p.drawText(QRectF(width()-37,y,33,22),Qt::AlignCenter,QString::number(ranking[i].second)+" d");}
        }
    }
};

void compensation(QWidget *parent,const Person &person,std::function<void()> refresh) {
    auto *d=base(parent,"Salary and leave allowance",440,250);auto *l=new QVBoxLayout(d);l->addWidget(new QLabel(person.name+" - "+StaffId::display(person.id),d));auto *f=new QFormLayout;
    auto *salary=new QDoubleSpinBox(d);salary->setDecimals(3);salary->setMaximum(999999999.999);salary->setValue(person.salary/1000.0);salary->setSuffix(" TND");salary->setObjectName("baseSalary");
    auto *allowance=new QDoubleSpinBox(d);allowance->setDecimals(2);allowance->setMaximum(366);allowance->setValue(person.annualAllowance);f->addRow("Monthly base salary",salary);f->addRow("Annual leave allowance (days)",allowance);l->addLayout(f);
    auto *info=new QLabel("The base salary stays unchanged when deductions are calculated.",d);info->setWordWrap(true);l->addWidget(info);
    auto *save=button("Save",d,true);l->addWidget(save);QObject::connect(save,&QPushButton::clicked,d,[=]{QString error;if(!saveCompensation(person.id,std::llround(salary->value()*1000),allowance->value(),error)){info->setText(error);return;}refresh();d->accept();});closeButtons(d,l);run(d);
}
void history(QWidget *parent,const Person &person,std::function<void()> refresh) {
    auto *d=base(parent,"Leave and absence history",900,480);auto *l=new QVBoxLayout(d);l->addWidget(heading(person.name,d));auto *info=new QLabel("Periods saved in Availability appear here. Only unpaid days cause a deduction. Existing periods initially count as unpaid leave; review their classification.",d);info->setWordWrap(true);l->addWidget(info);
    auto *grid=table(d,{"Start","End","Type","Pay treatment","Confirmation"});l->addWidget(grid,1);auto periods=std::make_shared<QVector<Period>>();
    auto reload=[=]{Snapshot s;if(!read(s,d))return;periods->clear();for(auto p:s.periods)if(p.id==person.id)periods->append(p);grid->setRowCount(periods->size());for(int i=0;i<periods->size();++i){auto p=periods->at(i);row(grid,i,{p.start.toString("dd MMM yyyy"),p.end.toString("dd MMM yyyy"),p.kind,p.paid?"Paid":"Unpaid",p.emailState});}if(grid->rowCount())grid->selectRow(0);};
    auto *controls=new QHBoxLayout;auto *kind=new QComboBox(d);kind->addItems({"Leave","Absence"});auto *paid=new QCheckBox("Paid (no deduction)",d);auto *save=button("Update selected period",d,true);controls->addWidget(kind);controls->addWidget(paid);controls->addStretch();controls->addWidget(save);l->addLayout(controls);
    QObject::connect(grid,&QTableWidget::itemSelectionChanged,d,[=]{int r=grid->currentRow();if(r>=0 && r<periods->size()){kind->setCurrentText(periods->at(r).kind);paid->setChecked(periods->at(r).paid);}});
    QObject::connect(save,&QPushButton::clicked,d,[=]{int r=grid->currentRow();if(r<0)return;QString error;if(!classify(periods->at(r),kind->currentText(),paid->isChecked(),error)){info->setText(error);return;}reload();refresh();info->setText("Classification saved. Payroll has been recalculated.");});reload();closeButtons(d,l);run(d);
}
}
QIcon mailIcon(){QPixmap pix(32,32);pix.fill(Qt::transparent);QPainter p(&pix);p.setRenderHint(QPainter::Antialiasing);p.setPen(QPen(AppTheme::dark()?QColor("#c7dcff"):QColor("#123154"),2));p.drawRoundedRect(QRectF(3,7,26,19),3,3);p.drawLine(4,8,16,18);p.drawLine(16,18,28,8);return QIcon(pix);}

QDialog *statisticsDialog(QWidget *parent,const Snapshot &initial,const QString &id,QDate month) {
    auto *d=base(parent,"Leave and payroll statistics");auto s=std::make_shared<Snapshot>(initial);auto *l=new QVBoxLayout(d);l->setContentsMargins(22,18,22,16);l->addWidget(heading("Leave & Payroll",d));
    auto *tools=new QHBoxLayout;auto *date=monthField(month,d);date->setObjectName("payrollMonth");tools->addWidget(new QLabel("Payroll month",d));tools->addWidget(date);tools->addStretch();auto *reload=button("Refresh",d);tools->addWidget(reload);l->addLayout(tools);
    auto *summaryLabel=new QLabel(d);summaryLabel->setWordWrap(true);l->addWidget(summaryLabel);auto *charts=new QHBoxLayout;QVector<Chart*> graphs;for(int i=0;i<3;++i){auto *c=new Chart(i,d);graphs.append(c);if(i==1){auto *scroll=new QScrollArea(d);scroll->setWidgetResizable(true);scroll->setFixedHeight(225);scroll->setMinimumWidth(315);scroll->setWidget(c);charts->addWidget(scroll,2);}else charts->addWidget(c,i==0?2:1);}l->addLayout(charts);
    auto *grid=table(d,{"Staff ID","Staff member","Leave days","Absence days","Unpaid days","Base salary","Deduction %","Deduction","After deduction"});grid->setObjectName("payrollTable");l->addWidget(grid,1);
    auto *actions=new QHBoxLayout;auto *pay=button("Set salary / allowance",d);auto *periods=button("Leave / absence history",d);auto *pdf=button("Payslip preview",d,true);actions->addWidget(pay);actions->addWidget(periods);actions->addStretch();actions->addWidget(pdf);l->addLayout(actions);
    auto *rules=new QHBoxLayout;auto *method=new QComboBox(d);method->addItem("Proportional to calendar days in month","Calendar");method->addItem("Fixed percentage per unpaid day","Fixed");method->setCurrentIndex(method->findData(s->rules.method));auto *rate=new QDoubleSpinBox(d);rate->setDecimals(3);rate->setRange(0,100);rate->setSuffix(" % / day");rate->setValue(s->rules.dailyPercent);rate->setEnabled(s->rules.method=="Fixed");auto *save=button("Save calculation rule",d);rules->addWidget(new QLabel("Deduction rule",d));rules->addWidget(method,1);rules->addWidget(rate);rules->addWidget(save);l->addLayout(rules);
    auto *notice=new QLabel("Only elapsed calendar days are counted, including weekends. Future leave is excluded. Paid periods have no deduction. Accrued leave uses the annual allowance / 12, prorated for elapsed employment days. Other payroll taxes are not included.",d);notice->setWordWrap(true);l->addWidget(notice);
    auto fill=[=]{QString selected=id;if(grid->currentRow()>=0 && grid->item(grid->currentRow(),0))selected=grid->item(grid->currentRow(),0)->data(Qt::UserRole).toString();grid->setRowCount(s->people.size());int leaves=0,absences=0,missing=0,allowanceMissing=0; qint64 deduction=0;int chosen=0;
        for(int i=0;i<s->people.size();++i){auto p=calculate(s->people[i],s->periods,date->date(),s->rules);leaves+=p.leaveDays;absences+=p.absenceDays;deduction+=p.deduction;if(!p.person.salarySet)++missing;if(!p.person.allowanceSet)++allowanceMissing;if(p.person.id==selected)chosen=i;
            row(grid,i,{StaffId::display(p.person.id),p.person.name,QString::number(p.leaveDays),QString::number(p.absenceDays),QString::number(p.unpaidDays),p.person.salarySet?money(p.person.salary,s->rules):"Not set",QString::number(p.percent,'f',2)+" %",p.person.salarySet?money(p.deduction,s->rules):"Not set",p.person.salarySet?money(p.net,s->rules):"Not set"});grid->item(i,0)->setData(Qt::UserRole,p.person.id);}
        if(grid->rowCount())grid->selectRow(chosen);
        summaryLabel->setText(QString("%1 | Leave: %2 days | Absences: %3 days | Deductions: %4\nMissing salaries: %5 | Missing annual allowances: %6 | Charts: %7, through %8").arg(monthName(date->date())).arg(leaves).arg(absences).arg(money(deduction,s->rules)).arg(missing).arg(allowanceMissing).arg(date->date().year()).arg(QDate::currentDate().toString("dd MMM yyyy")));
        for(auto *g:graphs){g->snapshot=*s;g->month=date->date();if(g->kind==1)g->setFixedHeight(qMax(225,120+47*int(s->people.size())));g->update();}
        pay->setEnabled(!s->people.isEmpty());periods->setEnabled(!s->people.isEmpty());pdf->setEnabled(!s->people.isEmpty());
    };
    auto refresh=[=]{Snapshot fresh;if(read(fresh,d)){*s=fresh;fill();}};
    QObject::connect(date,&QDateEdit::dateChanged,d,fill);QObject::connect(reload,&QPushButton::clicked,d,refresh);
    QObject::connect(pay,&QPushButton::clicked,d,[=]{int r=grid->currentRow();if(r>=0)compensation(d,s->people[r],refresh);});
    QObject::connect(periods,&QPushButton::clicked,d,[=]{int r=grid->currentRow();if(r>=0)history(d,s->people[r],refresh);});
    QObject::connect(pdf,&QPushButton::clicked,d,[=]{int r=grid->currentRow();if(r>=0)run(payslipDialog(d,*s,s->people[r].id,date->date()));});
    QObject::connect(method,&QComboBox::currentIndexChanged,d,[=]{rate->setEnabled(method->currentData()=="Fixed");});
    QObject::connect(save,&QPushButton::clicked,d,[=]{Rules r=s->rules;r.method=method->currentData().toString();r.dailyPercent=rate->value();QString e;if(!saveRules(r,e)){QMessageBox::warning(d,"Calculation rule",e);return;}refresh();});
    fill();closeButtons(d,l);return d;
}

void paintPayslip(QPainter &p,const Pay &pay,const Rules &rules) {
    // Fixed logical page; the printer and on-screen preview use the same renderer.
    p.save();p.setRenderHint(QPainter::Antialiasing);p.fillRect(QRectF(0,0,780,1030),Qt::white);
    auto text=[&](QRectF r,const QString &s,int size=14,bool bold=false,QColor c=QColor("#183456"),int align=Qt::AlignLeft|Qt::AlignVCenter){QFont f("Segoe UI");f.setPixelSize(size);f.setBold(bold);p.setFont(f);p.setPen(c);p.drawText(r,align|Qt::TextWordWrap,s);};
    auto panel=[&](QRectF r,const QString &title){p.setBrush(QColor("#f4f8fd"));p.setPen(QColor("#d6e2f0"));p.drawRoundedRect(r,9,9);p.fillRect(QRectF(r.x(),r.y(),r.width(),35),QColor("#315476"));text(QRectF(r.x()+14,r.y(),r.width()-25,35),title,15,true,Qt::white);};
    QPixmap logo(":/assets/logo/skysense_logo.png");if(!logo.isNull())p.drawPixmap(QRectF(30,33,200,85),logo,logo.rect());
    text({280,37,470,48},"Payslip",36,true);text({280,88,450,32},monthName(pay.month),22,true);
    text({30,140,720,35},"Reference: BP-"+pay.month.toString("yyyy-MM")+"-"+StaffId::display(pay.person.id),13,false);
    panel({30,192,350,250},"Staff information");panel({400,192,350,250},"Absence summary");
    QStringList labels{"Staff ID","Full name","Function","CIN","Joined","Status"};QStringList values{StaffId::display(pay.person.id),pay.person.name,pay.person.function,pay.person.cin.isEmpty()?"Not recorded":pay.person.cin,pay.person.joined.isValid()?pay.person.joined.toString("dd MMM yyyy"):"Not recorded",pay.person.status};
    for(int i=0;i<labels.size();++i){text({44,234.+i*33,105,30},labels[i],12,true);text({150,234.+i*33,215,30},values[i],12);}
    QStringList al{"Leave taken","Other absences","Unpaid days","Deduction rate","Deduction amount"};QStringList av{QString::number(pay.leaveDays)+" days",QString::number(pay.absenceDays)+" days",QString::number(pay.unpaidDays)+" days",QString::number(pay.percent,'f',2)+" %",pay.person.salarySet?money(pay.deduction,rules):"Salary not set"};
    for(int i=0;i<al.size();++i){text({414,235.+i*39,170,34},al[i],13,true);text({580,235.+i*39,155,34},av[i],14,i>=3,i>=3?QColor("#bd2424"):QColor("#183456"),Qt::AlignRight|Qt::AlignVCenter);}
    panel({30,474,720,190},"Pay components");text({47,520,390,35},"Monthly base salary",15);text({470,520,262,35},pay.person.salarySet?money(pay.person.salary,rules):"Not set",17,true,QColor("#183456"),Qt::AlignRight|Qt::AlignVCenter);
    text({47,563,400,35},QString("Unpaid leave / absence (%1 days)").arg(pay.unpaidDays),15);text({470,563,262,35},pay.person.salarySet?"- "+money(pay.deduction,rules):"Not set",17,true,QColor("#bd2424"),Qt::AlignRight|Qt::AlignVCenter);
    p.fillRect(QRectF(31,612,718,51),QColor("#dcf7e5"));text({47,619,390,35},"Salary after absence deduction",17,true,QColor("#08602b"));text({470,619,262,35},pay.person.salarySet?money(pay.net,rules):"Not set",21,true,QColor("#08602b"),Qt::AlignRight|Qt::AlignVCenter);
    panel({30,697,720,214},"Calculation details");
    QString details="Payroll period: "+pay.month.toString("dd MMM yyyy")+" to "+pay.month.addMonths(1).addDays(-1).toString("dd MMM yyyy")+"\nCounted through: "+(pay.through<pay.month?"No elapsed days":pay.through.toString("dd MMM yyyy"))+"\n";
    details+=rules.method=="Calendar"?QString("Rule: base salary x unpaid calendar days / %1 days in month.").arg(pay.month.daysInMonth()):QString("Rule: base salary x unpaid days x %1% per day.").arg(rules.dailyPercent,0,'f',3);
    details+="\nPaid leave does not reduce salary. Each date is counted once.\nDeductions are capped at the base salary. Other payroll taxes are not included.";
    text({47,743,685,154},details,14);
    text({30,940,720,35},"SkySense HR Department",17,true);text({30,975,720,25},"Generated "+QDate::currentDate().toString("dd MMM yyyy")+" | Review salary and leave classification before issuing.",11);
    p.restore();
}
bool writePayslip(const QString &path,const Pay &pay,const Rules &rules,QString &error) {
    if(!pay.person.salarySet){error="Set the monthly base salary before exporting this payslip.";return false;}
    QSaveFile file(path);if(!file.open(QIODevice::WriteOnly)){error=file.errorString();return false;}
    {QPdfWriter pdf(&file);pdf.setPageSize(QPageSize(QPageSize::A4));pdf.setPageMargins(QMarginsF(10,10,10,10));pdf.setResolution(144);pdf.setTitle("SkySense payslip - "+pay.person.name+" - "+monthName(pay.month));QPainter p(&pdf);if(!p.isActive()){error="Could not create the PDF document.";return false;}p.scale(pdf.width()/780.0,pdf.height()/1030.0);paintPayslip(p,pay,rules);}
    if(!file.commit()){error=file.errorString();return false;}return true;
}
QDialog *payslipDialog(QWidget *parent,const Snapshot &s,const QString &id,QDate month) {
    auto *d=base(parent,"Payslip preview",980,880);auto *l=new QVBoxLayout(d);l->addWidget(heading("Payslip preview",d));auto *bar=new QHBoxLayout;auto *people=new QComboBox(d);people->setObjectName("payslipPerson");for(auto p:s.people)people->addItem(p.name+" - "+StaffId::display(p.id),p.id);people->setCurrentIndex(qMax(0,people->findData(id)));auto *date=monthField(month,d);bar->addWidget(people,1);bar->addWidget(date);auto *print=button("Print",d);auto *download=button("Download PDF",d,true);bar->addWidget(print);bar->addWidget(download);l->addLayout(bar);
    auto *warning=new QLabel(d);warning->setWordWrap(true);l->addWidget(warning);auto printer=std::make_shared<QPrinter>(QPrinter::HighResolution);printer->setPageSize(QPageSize(QPageSize::A4));printer->setPageMargins(QMarginsF(10,10,10,10));
    auto *preview=new QPrintPreviewWidget(printer.get(),d);preview->setObjectName("payslipPreview");l->addWidget(preview,1);
    auto current=[=]{if(people->currentIndex()<0)return Pay{};return calculate(s.people[people->currentIndex()],s.periods,date->date(),s.rules);};
    QObject::connect(preview,&QPrintPreviewWidget::paintRequested,d,[=](QPrinter *pr){if(people->currentIndex()<0)return;QPainter p(pr);QRectF page=pr->pageLayout().paintRectPixels(pr->resolution());p.scale(page.width()/780.,page.height()/1030.);paintPayslip(p,current(),s.rules);});
    auto refresh=[=]{auto pay=current();print->setEnabled(pay.person.salarySet);download->setEnabled(pay.person.salarySet);warning->setText(pay.person.salarySet?"Paid periods have no deduction. Future days are excluded. Amounts use the saved calculation rule.":"Set this employee's salary in Statistics before printing or downloading.");preview->updatePreview();preview->fitInView();};
    QObject::connect(people,&QComboBox::currentIndexChanged,d,refresh);QObject::connect(date,&QDateEdit::dateChanged,d,refresh);
    QObject::connect(download,&QPushButton::clicked,d,[=]{auto pay=current();QString name=StaffId::display(pay.person.id);name.replace(QRegularExpression("[^A-Za-z0-9_-]"),"_");QString path=QFileDialog::getSaveFileName(d,"Save payslip","SkySense-Payslip-"+name+"-"+pay.month.toString("yyyy-MM")+".pdf","PDF (*.pdf)");if(path.isEmpty())return;if(!path.endsWith(".pdf",Qt::CaseInsensitive))path+=".pdf";QString e;if(writePayslip(path,pay,s.rules,e))warning->setText("PDF saved: "+path);else QMessageBox::warning(d,"PDF export",e);});
    QObject::connect(print,&QPushButton::clicked,d,[=]{QPrintDialog dialog(printer.get(),d);if(dialog.exec()==QDialog::Accepted)preview->print();});
    closeButtons(d,l);QTimer::singleShot(0,d,refresh);return d;
}

QDialog *emailDialog(QWidget *parent,const Snapshot &s,const QString &id) {
    auto *d=base(parent,"Leave confirmation emails",1180,830);auto *l=new QVBoxLayout(d);l->addWidget(heading("Leave confirmations & Emails",d));
    auto *help=new QLabel("Approve a period in Availability to queue a confirmation. Configure SMTP below to send automatically. Sent means accepted by the SMTP server; recipient delivery is not guaranteed.",d);help->setWordWrap(true);l->addWidget(help);
    auto *scroll=new QScrollArea(d);scroll->setWidgetResizable(true);scroll->setFrameShape(QFrame::NoFrame);auto *content=new QWidget;auto *columns=new QHBoxLayout(content);scroll->setWidget(content);l->addWidget(scroll,1);
    auto *left=new QVBoxLayout;auto *right=new QVBoxLayout;columns->addLayout(left,1);columns->addLayout(right,1);
    const auto initial=StaffMail::settings();auto *automatic=new QCheckBox("Send automatically after leave is saved",d);automatic->setChecked(initial.automatic);left->addWidget(automatic);
    auto *templateBox=new QGroupBox("Email template",d);auto *f=new QFormLayout(templateBox);auto *subject=new QLineEdit(initial.subject,d);auto *body=new QTextEdit(d);body->setAcceptRichText(false);body->setPlainText(initial.body);body->setMinimumHeight(160);f->addRow("Subject",subject);f->addRow("Message",body);auto *variables=new QLabel("Variables: {{name}}, {{staff_id}}, {{start_date}}, {{end_date}}",d);variables->setWordWrap(true);f->addRow(variables);left->addWidget(templateBox);
    auto *server=new QGroupBox("SMTP sender",d);auto *sf=new QFormLayout(server);auto *host=new QLineEdit(initial.host,d);host->setPlaceholderText("smtp.gmail.com / your SMTP server");auto *port=new QSpinBox(d);port->setRange(1,65535);port->setValue(initial.port);auto *security=new QComboBox(d);security->addItems({"STARTTLS (usually 587)","TLS (usually 465)"});security->setCurrentIndex(initial.implicitTls?1:0);auto *sender=new QLineEdit(initial.sender,d);auto *user=new QLineEdit(initial.username,d);auto *password=new QLineEdit(initial.password,d);password->setEchoMode(QLineEdit::Password);password->setPlaceholderText("App password - this session only");sf->addRow("Server",host);sf->addRow("Port",port);sf->addRow("Security",security);sf->addRow("From email",sender);sf->addRow("Username",user);sf->addRow("App password",password);left->addWidget(server);
    auto *save=button("Save email settings",d,true);left->addWidget(save);left->addStretch();
    auto *recipientBox=new QGroupBox("Confirmation preview",d);auto *rf=new QVBoxLayout(recipientBox);auto *periods=new QComboBox(d);periods->setObjectName("confirmationPeriod");QVector<Period> choices;QVector<Person> recipients;
    for(auto period:s.periods)if(period.kind=="Leave")for(auto p:s.people)if(p.id==period.id){choices.append(period);recipients.append(p);periods->addItem(p.name+" | "+period.start.toString("dd MMM yyyy")+" - "+period.end.toString("dd MMM yyyy")+" | "+period.emailState);}
    for(int i=0;i<choices.size();++i)if(choices[i].id==id){periods->setCurrentIndex(i);break;}
    rf->addWidget(periods);auto *preview=new QTextBrowser(d);preview->setOpenExternalLinks(false);preview->setMinimumSize(400,330);rf->addWidget(preview,1);right->addWidget(recipientBox,1);
    auto *status=new QLabel(d);status->setWordWrap(true);right->addWidget(status);auto *send=button("Send selected confirmation",d,true);right->addWidget(send);auto *testTo=new QLineEdit(d);testTo->setPlaceholderText("Test recipient email");auto *test=button("Send test email",d);right->addWidget(testTo);right->addWidget(test);
    auto config=[=]{StaffMail::Settings c;c.automatic=automatic->isChecked();c.host=host->text().trimmed();c.port=port->value();c.implicitTls=security->currentIndex()==1;c.sender=sender->text().trimmed();c.username=user->text().trimmed();c.password=password->text();c.subject=subject->text();c.body=body->toPlainText();return c;};
    auto renderPreview=[=]{int r=periods->currentIndex();if(r>=0)preview->setHtml(StaffMail::preview(config(),recipients[r],choices[r],AppTheme::dark()));else preview->setPlainText("No leave period recorded. Select a member in Staff, then use Availability to save their leave.");};
    auto update=[=]{int r=periods->currentIndex();renderPreview();send->setEnabled(r>=0 && (choices[r].emailState=="Pending" || choices[r].emailState=="Failed"));if(r<0)return;status->setText("To: "+recipients[r].email+"\nState: "+choices[r].emailState+" "+choices[r].emailError+((choices[r].emailState=="Unknown" || choices[r].emailState=="Sending")?"\nCheck with your mail provider before retrying to avoid duplicates.":""));};
    QObject::connect(AppTheme::instance(),&AppTheme::changed,d,renderPreview);
    QObject::connect(periods,&QComboBox::currentIndexChanged,d,update);QObject::connect(subject,&QLineEdit::textChanged,d,update);QObject::connect(body,&QTextEdit::textChanged,d,update);
    QObject::connect(save,&QPushButton::clicked,d,[=]{QString e;if(!StaffMail::saveSettings(config(),e)){status->setText(e);return;}status->setText("Settings saved. The app password is held for this signed-in session only.");});
    QObject::connect(send,&QPushButton::clicked,d,[=]{int r=periods->currentIndex();if(r<0)return;QString e;if(!StaffMail::saveSettings(config(),e)){status->setText(e);return;}send->setEnabled(false);status->setText("Submitting confirmation...");QPointer<QDialog> guard(d);StaffMail::sendConfirmation(recipients[r],choices[r],[=](bool ok,const QString &result){if(!guard)return;status->setText(result);send->setEnabled(false);if(ok)periods->setItemText(r,periods->itemText(r)+" | Sent");});});
    QObject::connect(test,&QPushButton::clicked,d,[=]{QString e;if(!StaffMail::saveSettings(config(),e)){status->setText(e);return;}if(!StaffMail::validAddress(testTo->text().trimmed())){status->setText("Enter a valid test recipient address.");return;}auto *job=new StaffMail::SmtpJob(qApp);test->setEnabled(false);status->setText("Sending test email...");QPointer<QDialog> guard(d);QObject::connect(job,&StaffMail::SmtpJob::finished,job,[=](bool ok,bool uncertain,const QString &error){if(guard){test->setEnabled(true);status->setText(ok?"Test email accepted by the SMTP server.":error+(uncertain?" Delivery is uncertain; check before retrying.":""));}job->deleteLater();});job->start(config(),testTo->text().trimmed(),"SkySense - SMTP test","This is a test of SkySense leave confirmation emails.");});
    update();closeButtons(d,l);return d;
}
void statistics(QWidget *p,const QString &id,QDate date){Snapshot s;if(read(s,p))run(statisticsDialog(p,s,id,date));}
void payslip(QWidget *p,const QString &id,QDate date){Snapshot s;if(read(s,p))run(payslipDialog(p,s,id,date));}
void emails(QWidget *p,const QString &id){Snapshot s;if(read(s,p))run(emailDialog(p,s,id));}
QString summary(const QString &id,QDate date){Snapshot s;QString error;if(!load(s,error))return "<p>"+error.toHtmlEscaped()+"</p>";for(auto person:s.people)if(person.id==id){auto p=calculate(person,s.periods,date,s.rules);return "<h3>"+monthName(p.month)+" - Leave & payroll</h3><p>Leave taken: <b>"+QString::number(p.leaveDays)+" days</b><br>Other absences: <b>"+QString::number(p.absenceDays)+" days</b><br>Unpaid days: <b>"+QString::number(p.unpaidDays)+"</b><br>Deduction: <b>"+QString::number(p.percent,'f',2)+" %</b></p><p>Base salary: "+(person.salarySet?money(person.salary,s.rules):"Not set")+"<br>Salary after deduction: <b>"+(person.salarySet?money(p.net,s.rules):"Set salary in Statistics")+"</b></p><p>Open Statistics to manage salary, annual allowance and paid/unpaid periods.</p>";}return "<p>Select a staff member.</p>";}
}
