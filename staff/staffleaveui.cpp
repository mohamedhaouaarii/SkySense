#include "staffleaveui.h"
#include "staffleave.h"
#include "staffid.h"
#include "appsession.h"
#include "apptheme.h"
#include <QtWidgets>
#include <memory>

namespace StaffLeaveUi {
namespace {
void theme(QDialog *d) {
    const bool dark=AppTheme::dark();
    d->setStyleSheet(QString(
        "QDialog,QScrollArea,QScrollArea>QWidget>QWidget{background:%1;color:%2;} QLabel,QCheckBox,QGroupBox{color:%2;}"
        "QGroupBox{background:%3;border:1px solid %4;border-radius:12px;margin-top:20px;padding:15px;}"
        "QGroupBox::title{subcontrol-origin:margin;left:14px;padding:0 4px;}"
        "QLineEdit,QTextEdit,QPlainTextEdit,QTextBrowser,QComboBox,QDateEdit,QSpinBox,QTableWidget{background:%3;color:%2;border:1px solid %4;border-radius:6px;padding:7px;selection-background-color:#5744b6;selection-color:white;}"
        "QComboBox QAbstractItemView{background:%3;color:%2;selection-background-color:#5744b6;selection-color:white;}"
        "QPushButton{background:%3;color:%2;border:1px solid %4;border-radius:7px;padding:8px 14px;}"
        "QPushButton:hover{border-color:#8775d9;} QPushButton:disabled{color:#8290a3;}"
        "QPushButton[primary=true]{background:#5744b6;color:white;border:0;}"
        "QPushButton[primary=true]:disabled{background:%4;color:#8290a3;}"
        "QPushButton[danger=true]{color:#e75f74;}"
        "QHeaderView::section{background:%1;color:%2;border:0;padding:8px;}"
        "QLabel[heading=true]{font-size:24px;font-weight:700;}"
    ).arg(dark?"#101e31":"#f5f6fc",dark?"#e3efff":"#172a49",dark?"#192c43":"#ffffff",dark?"#354c68":"#dce2ef"));
}
void mailTheme(QDialog *d) {
    d->setStyleSheet(
        "QDialog{background:#f6f8fc;color:#202124;} QLabel{color:#202124;}"
        "QLabel[heading=true]{font-size:26px;font-weight:600;color:#174ea6;}"
        "QLineEdit,QPlainTextEdit,QTextBrowser,QComboBox,QDateEdit{background:white;color:#202124;border:1px solid #dadce0;border-radius:8px;padding:9px;selection-background-color:#c2e7ff;selection-color:#001d35;}"
        "QComboBox QAbstractItemView{background:white;color:#202124;selection-background-color:#d3e3fd;}"
        "QPushButton{background:#ffffff;color:#202124;border:1px solid #dadce0;border-radius:18px;padding:10px 17px;}"
        "QPushButton:hover{background:#e8f0fe;} QPushButton[primary=true]{background:#0b57d0;color:white;border:0;font-weight:600;}"
        "QPushButton#newLeaveRequest{background:#c2e7ff;color:#001d35;border:0;border-radius:16px;padding:18px;font-size:15px;}"
        "QPushButton:disabled{color:#9aa0a6;background:#f1f3f4;}"
        "QListWidget{background:#f6f8fc;border:0;color:#202124;outline:0;} QListWidget::item{padding:13px;border-radius:18px;} QListWidget::item:selected{background:#d3e3fd;color:#001d35;font-weight:bold;}"
        "QTableWidget{background:white;color:#202124;border:0;gridline-color:#edf0f3;selection-background-color:#d3e3fd;selection-color:#202124;}"
        "QHeaderView::section{background:white;color:#5f6368;border:0;border-bottom:1px solid #dadce0;padding:10px;}"
        "QSplitter::handle{background:#e8eaed;} QCheckBox{color:#202124;}"
    );
}
QDialog *base(QWidget *parent,const QString &title,int width,int height,const char *id) {
    auto *d=new QDialog(parent);d->setObjectName(id);d->setWindowTitle(title+" - SkySense");d->resize(width,height);d->setFont(QFont("Segoe UI",10));mailTheme(d);return d;
}
QPushButton *button(const QString &text,QWidget *p,const char *name,bool primary=false) {
    auto *b=new QPushButton(text,p);b->setObjectName(name);b->setProperty("primary",primary);b->setCursor(Qt::PointingHandCursor);return b;
}
QLabel *label(const QString &text,QWidget *p){auto *l=new QLabel(text,p);l->setTextFormat(Qt::PlainText);l->setWordWrap(true);return l;}
QDateEdit *dateField(QDate date,QWidget *p,const char *name){auto *e=new QDateEdit(date.isValid()?date:QDate::currentDate(),p);e->setObjectName(name);e->setLocale(QLocale(QLocale::English,QLocale::UnitedKingdom));e->setCalendarPopup(true);e->setDisplayFormat("dd MMM yyyy");return e;}
bool review(QWidget *parent,const StaffLeave::Request &r,bool approve,QString &error) {
    std::unique_ptr<QDialog> owned(base(parent,approve?"Approve leave":"Refuse leave",620,430,"leaveDecisionDialog"));auto *d=owned.get();auto *l=new QVBoxLayout(d);
    l->addWidget(label(r.name+" | "+r.start.toString("dd MMM yyyy")+" - "+r.end.toString("dd MMM yyyy"),d));
    l->addWidget(label("Request reason: "+r.reason,d));
    auto *note=new QPlainTextEdit(d);note->setObjectName("leaveDecisionNote");note->setPlaceholderText(approve?"Optional note to include in the approval email":"Explain why this leave request is refused (required)");l->addWidget(note);
    auto *paid=new QCheckBox("Paid leave (no salary deduction)",d);paid->setObjectName("leaveDecisionPaid");paid->setVisible(approve);l->addWidget(paid);
    auto *feedback=label({},d);l->addWidget(feedback);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Cancel,d);auto *confirm=buttons->addButton(approve?"Approve & notify":"Refuse & notify",QDialogButtonBox::AcceptRole);confirm->setObjectName("confirmLeaveDecision");confirm->setProperty("primary",true);l->addWidget(buttons);
    if(approve){QStringList items;QString e;if(!StaffLeave::conflicts(r,items,e) || !items.isEmpty()){feedback->setText(e.isEmpty()?"Resolve these conflicts before approval:\n"+items.join("\n"):e);confirm->setEnabled(false);}}
    QObject::connect(buttons,&QDialogButtonBox::rejected,d,&QDialog::reject);
    QObject::connect(buttons,&QDialogButtonBox::accepted,d,[=]{if(!approve && note->toPlainText().trimmed().isEmpty()){feedback->setText("Enter a refusal reason.");return;}if(note->toPlainText().size()>1000){feedback->setText("The note is limited to 1000 characters.");return;}d->accept();});
    if(d->exec()!=QDialog::Accepted)return false;
    return StaffLeave::decide(r,approve,note->toPlainText(),paid->isChecked(),error);
}
}
bool request(QWidget *parent,const QString &selectedStaff,QDate start,QDate end) {
    QList<StaffLeave::Member> members;QString error;
    if(!StaffLeave::members(members,error)){QMessageBox::warning(parent,"Leave request",error);return false;}
    if(members.isEmpty()){QMessageBox::information(parent,"Leave request","No active staff member is available.");return false;}
    std::unique_ptr<QDialog> owned(base(parent,"New Message",650,530,"leaveRequestDialog"));auto *d=owned.get();auto *l=new QVBoxLayout(d);
    l->addWidget(label("Your request will remain Pending until the administrator approves or refuses it. You will receive an email after the decision.",d));
    auto *f=new QFormLayout;auto *member=new QComboBox(d);member->setObjectName("leaveRequestMember");
    for(const auto &p:members)member->addItem(p.name+" - "+StaffId::display(p.id),p.id);
    member->setCurrentIndex(qMax(0,member->findData(selectedStaff)));member->setEnabled(AppSession::isAdministrator());
    auto *email=label({},d);email->setObjectName("leaveRequestEmail");
    auto *from=dateField(start,d,"leaveRequestStart");auto *to=dateField(end.isValid()?end:from->date(),d,"leaveRequestEnd");
    auto *reason=new QPlainTextEdit(d);reason->setObjectName("leaveRequestReason");reason->setPlaceholderText("Reason for your leave");
    f->addRow("Sender",member);f->addRow("From (email)",email);f->addRow("To",label("SkySense Administrator",d));f->addRow("Subject",label("Leave request",d));f->addRow("Start date",from);f->addRow("End date",to);f->addRow("Message",reason);l->addLayout(f,1);
    auto *days=label({},d);l->addWidget(days);auto *feedback=label({},d);feedback->setObjectName("leaveRequestFeedback");l->addWidget(feedback);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Cancel,d);auto *send=buttons->addButton("Send",QDialogButtonBox::AcceptRole);send->setObjectName("submitLeaveRequest");send->setProperty("primary",true);l->addWidget(buttons);
    auto update=[=]{email->setText(members[member->currentIndex()].email);days->setText(QString("%1 calendar day(s), including the start and end dates.").arg(qMax<qint64>(0,from->date().daysTo(to->date())+1)));};
    QObject::connect(member,&QComboBox::currentIndexChanged,d,update);QObject::connect(from,&QDateEdit::dateChanged,d,update);QObject::connect(to,&QDateEdit::dateChanged,d,update);update();
    QObject::connect(buttons,&QDialogButtonBox::rejected,d,&QDialog::reject);
    QObject::connect(buttons,&QDialogButtonBox::accepted,d,[=]{qint64 id=0;QString e;if(!StaffLeave::submit(member->currentData().toString(),from->date(),to->date(),reason->toPlainText(),id,e)){feedback->setText(e);return;}d->accept();});
    return d->exec()==QDialog::Accepted;
}
QDialog *dialog(QWidget *parent,const QString &selectedStaff) {
    auto *d=base(parent,AppSession::isAdministrator()?"SkySense Mail - Admin":"SkySense Mail - Staff",1180,760,"staffLeaveDialog");auto *l=new QVBoxLayout(d);l->setSpacing(12);
    auto *heading=label(AppSession::isAdministrator()?"SkySense Mail - Admin":"SkySense Mail - Staff",d);heading->setProperty("heading",true);l->addWidget(heading);
    
    auto *bar=new QHBoxLayout;auto *create=button("+  Compose",d,"newLeaveRequest",true);auto *refresh=button("Refresh",d,"refreshLeaveRequests");
    auto *search=new QLineEdit(d);search->setPlaceholderText("Search mail");search->setClearButtonEnabled(true);bar->addWidget(search,1);
    auto *filter=new QComboBox(d);filter->setObjectName("leaveStatusFilter");filter->addItems({"All requests","Pending","Approved","Rejected"});bar->addWidget(filter);bar->addWidget(refresh);l->addLayout(bar);
    auto *counts=label({},d);l->addWidget(counts);
    auto *split=new QSplitter(d);l->addWidget(split,1);
    auto *sidebar=new QWidget(d);sidebar->setMinimumWidth(170);sidebar->setMaximumWidth(205);auto *side=new QVBoxLayout(sidebar);side->setContentsMargins(4,4,4,4);side->addWidget(create);
    auto *folders=new QListWidget(sidebar);folders->setObjectName("leaveMailFolders");folders->addItems({"Inbox","Sent","All mail"});folders->setCurrentRow(0);side->addWidget(folders,1);split->addWidget(sidebar);
    create->setVisible(!AppSession::isAdministrator());
    auto *table=new QTableWidget(0,4,d);table->setObjectName("leaveRequestsTable");table->setHorizontalHeaderLabels({"Sender / recipient","Subject","Date","Status"});table->setSelectionBehavior(QAbstractItemView::SelectRows);table->setSelectionMode(QAbstractItemView::SingleSelection);table->setEditTriggers(QAbstractItemView::NoEditTriggers);table->verticalHeader()->hide();table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);table->horizontalHeader()->setSectionResizeMode(1,QHeaderView::Stretch);table->setShowGrid(false);table->verticalHeader()->setDefaultSectionSize(48);split->addWidget(table);
    auto *details=new QWidget;auto *dl=new QVBoxLayout(details);auto *description=label({},d);description->setObjectName("leaveRequestDetails");dl->addWidget(description);
    auto *preview=new QTextBrowser(d);preview->setObjectName("leaveDecisionPreview");preview->setOpenExternalLinks(false);dl->addWidget(preview,1);split->addWidget(details);split->setSizes({160,530,490});
    auto *feedback=label({},d);feedback->setObjectName("leaveWorkflowFeedback");l->addWidget(feedback);
    auto *actions=new QHBoxLayout;auto *approve=button("Approve Leave",d,"approveLeave",true);auto *reject=button("Reject Leave",d,"rejectLeave");reject->setProperty("danger",true);
    approve->setStyleSheet("QPushButton:enabled{background:#15803d;color:white;font-weight:bold;padding:14px;border-radius:8px;} ");
    reject->setStyleSheet("QPushButton:enabled{background:#c62828;color:white;font-weight:bold;padding:14px;border-radius:8px;}");
    auto *decisionActions=new QHBoxLayout;decisionActions->addWidget(approve,1);decisionActions->addWidget(reject,1);dl->addLayout(decisionActions);
    auto *retry=button("Send / retry email",d,"retryLeaveEmail");auto *resolve=button("Review delivery",d,"resolveLeaveEmail");
    for(auto *b:{approve,reject})b->setVisible(AppSession::isAdministrator());for(auto *b:{retry,resolve}){actions->addWidget(b);b->setVisible(AppSession::isAdministrator());}actions->addStretch();auto *close=button("Close",d,"closeLeaveRequests");actions->addWidget(close);l->addLayout(actions);QObject::connect(close,&QPushButton::clicked,d,&QDialog::reject);
    auto rows=std::make_shared<QList<StaffLeave::Request>>();auto selected=[=]()->StaffLeave::Request{int row=table->currentRow();if(row<0 || !table->item(row,0))return {};auto id=table->item(row,0)->data(Qt::UserRole).toLongLong();for(const auto &r:*rows)if(r.id==id)return r;return {};};
    auto update=[=]{auto r=selected();const bool admin=AppSession::isAdministrator();approve->setEnabled(admin && r.id && r.status=="Pending");reject->setEnabled(approve->isEnabled());approve->setVisible(approve->isEnabled());reject->setVisible(reject->isEnabled());retry->setEnabled(admin && r.id && (r.emailState=="Pending" || r.emailState=="Failed"));resolve->setEnabled(admin && r.id && (r.emailState=="Unknown" || r.emailState=="Sending"));
        if(!r.id){description->setText("Select a request to see its details.");preview->clear();return;}
        const bool requestMail=r.status=="Pending" || (admin ? folders->currentRow()==0 : folders->currentRow()==1);
        if(requestMail){
            description->setText("From: "+r.name+" <"+r.email+">\nTo: SkySense Administrator\nSubject: Leave request\nStatus: "+r.status);
            const QString accent="#1765a8";
            const QString statusColor=r.status=="Approved"?"#15803d":r.status=="Rejected"?"#c62828":"#a65b22";
            preview->setHtml("<h3>SkySense HR Department</h3><p>Leave request - approval required</p><hr><h2 style='color:"+accent+"'>Leave Request</h2><p>Hello,</p><p>Please review the following leave request.</p><table width='100%' cellspacing='0' cellpadding='8'><tr><th align='left'>Details</th><th align='left'>Information</th></tr><tr><td>Employee</td><td>"+r.name.toHtmlEscaped()+"</td></tr><tr><td>Start date</td><td>"+r.start.toString("dd MMM yyyy")+"</td></tr><tr><td>End date</td><td>"+r.end.toString("dd MMM yyyy")+"</td></tr><tr><td>Reason</td><td>"+r.reason.toHtmlEscaped().replace("\n","<br>")+"</td></tr><tr><td>Status</td><td style='color:"+statusColor+"'><b>"+r.status.toHtmlEscaped()+"</b></td></tr></table><hr><p>Kind regards,<br><b>SkySense HR Department</b></p>");
        }else{
            description->setText("From: SkySense Administrator\nTo: "+r.email+"\nSubject: "+StaffLeave::subject(r,StaffMail::settings())+"\nStatus: "+r.status+"\nSMTP: "+r.emailState);
            preview->setHtml(StaffLeave::preview(r,StaffMail::settings(),false));
        }};
    auto reload=[=]{const qint64 keep=selected().id;QString e;if(!StaffLeave::load(*rows,e)){feedback->setText(e);table->setRowCount(0);update();return;}
        QSignalBlocker block(table);table->setRowCount(0);int pending=0,approved=0,rejected=0,choose=-1;
        for(const auto &r:*rows){pending+=r.status=="Pending";approved+=r.status=="Approved";rejected+=r.status=="Rejected";if(filter->currentIndex()>0 && r.status!=filter->currentText())continue;
            const int folder=folders->currentRow();
            const bool admin=AppSession::isAdministrator();
            if((admin && folder==1 && r.status=="Pending") || (!admin && folder==0 && r.status=="Pending"))continue;
            const bool incomingRequest=r.status=="Pending" || (admin ? folder==0 : folder==1);
            const QString correspondent=incomingRequest?(admin?r.name:QString("SkySense Administrator")):(admin?r.name:QString("SkySense HR Department"));
            const QString title=incomingRequest?QString("Leave request"):StaffLeave::subject(r,StaffMail::settings());
            const QString term=search->text().trimmed();if(!term.isEmpty() && !(correspondent+" "+title+" "+r.reason+" "+r.status+" "+r.email).contains(term,Qt::CaseInsensitive))continue;
            int i=table->rowCount();table->insertRow(i);QStringList values{correspondent,title,r.start.toString("dd MMM yyyy"),r.status};
            for(int c=0;c<values.size();++c)table->setItem(i,c,new QTableWidgetItem(values[c]));
            table->item(i,0)->setData(Qt::UserRole,r.id);
            if(r.id==keep || (keep==0 && r.staffId==selectedStaff && choose<0))choose=i;
        }
        if(table->rowCount())table->selectRow(choose>=0?choose:0);
        counts->setText(QString("Pending: %1    Approved: %2    Refused: %3").arg(pending).arg(approved).arg(rejected));
        update();
    };
    auto send=[=](qint64 id){feedback->setText("Decision saved. Submitting email...");QPointer<QDialog> guard(d);StaffLeave::sendDecision(id,[=](bool,const QString &message){if(!guard)return;reload();feedback->setText(message);});reload();};
    auto decision=[=](bool approved){auto r=selected();if(!r.id)return;QString e;if(review(d,r,approved,e)){reload();send(r.id);}else if(!e.isEmpty()){feedback->setText(e);reload();}};
    QObject::connect(approve,&QPushButton::clicked,d,[=]{decision(true);});QObject::connect(reject,&QPushButton::clicked,d,[=]{decision(false);});QObject::connect(retry,&QPushButton::clicked,d,[=]{if(selected().id)send(selected().id);});
    QObject::connect(resolve,&QPushButton::clicked,d,[=]{auto r=selected();QMessageBox box(QMessageBox::Question,"Review email delivery","Check the mail server before retrying an uncertain email to avoid duplicates.",QMessageBox::Cancel,d);auto *delivered=box.addButton("Confirmed delivered",QMessageBox::AcceptRole);auto *notDelivered=box.addButton("Confirmed not delivered",QMessageBox::ActionRole);box.exec();if(box.clickedButton()!=delivered && box.clickedButton()!=notDelivered)return;QString e;if(!StaffLeave::resolveDelivery(r.id,box.clickedButton()==delivered,e))feedback->setText(e);else feedback->setText("Delivery state updated. Use Send / retry email if needed.");reload();});
    QObject::connect(create,&QPushButton::clicked,d,[=]{if(request(d,selectedStaff)){folders->setCurrentRow(1);reload();feedback->setText("Message sent to the administrator. Waiting for a decision.");}});
    QObject::connect(search,&QLineEdit::textChanged,d,reload);
    QObject::connect(refresh,&QPushButton::clicked,d,reload);QObject::connect(filter,&QComboBox::currentIndexChanged,d,reload);QObject::connect(table,&QTableWidget::itemSelectionChanged,d,update);QObject::connect(AppTheme::instance(),&AppTheme::changed,d,update);
    QObject::connect(folders,&QListWidget::currentRowChanged,d,reload);
    auto *poll=new QTimer(d);poll->setInterval(15000);QObject::connect(poll,&QTimer::timeout,d,reload);poll->start();
    reload();return d;
}
void show(QWidget *parent,const QString &selectedStaff){std::unique_ptr<QDialog> d(dialog(parent,selectedStaff));d->exec();}
}
