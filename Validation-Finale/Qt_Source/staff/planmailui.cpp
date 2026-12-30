#include "planmail.h"
#include "appsession.h"
#include "apptheme.h"
#include <QtWidgets>
#include <QtConcurrent>
#include <algorithm>

namespace PlanMail {
namespace {
void style(QDialog *d){
    bool dark=AppTheme::dark();
    d->setStyleSheet(QString(
        "QDialog{background:%1;} QLabel,QTabWidget,QTabBar{color:%2;}"
        "QTabWidget::pane{border:1px solid %4;border-radius:10px;background:%3;}"
        "QLineEdit,QDateEdit,QComboBox,QPlainTextEdit,QTableWidget,QComboBox QAbstractItemView{background:%3;color:%2;border:1px solid %4;border-radius:6px;padding:8px;selection-background-color:#5744b6;selection-color:white;}"
        "QLineEdit:read-only,QPlainTextEdit:read-only,QHeaderView::section{background:%1;color:%2;border:0;padding:8px;}"
        "QPushButton,QTabBar::tab{background:%3;color:%2;border:1px solid %4;padding:10px 16px;border-radius:7px;}"
        "QPushButton:hover{border-color:#8775d9;}QPushButton[primary=true],QTabBar::tab:selected{background:#5744b6;color:white;}"
        "QPushButton:disabled{background:%1;color:#8290a3;}")
        .arg(dark?"#101e31":"#f5f6fc",dark?"#e3efff":"#172a49",dark?"#192c43":"#ffffff",dark?"#354c68":"#dce2ef"));
}
QLabel *label(QWidget *p,const QString &s={}){
    auto *l=new QLabel(s,p);l->setTextFormat(Qt::PlainText);l->setWordWrap(true);return l;
}
QLineEdit *secret(QWidget *p){
    auto *e=new QLineEdit(p);e->setEchoMode(QLineEdit::Password);
    e->setPlaceholderText("App password for this email account");e->setMaxLength(256);return e;
}
}
void show(QWidget *parent,const QString &selected){
    if(!AppSession::stillValid())return;
    const auto id=AppSession::accountId();
    const int revision=AppSession::revision();
    auto valid=[=]{return AppSession::accountId()==id && AppSession::revision()==revision && AppSession::stillValid();};
    QDialog d(parent);d.setWindowTitle("Daily work plans - SkySense");d.resize(920,735);style(&d);
    QObject::connect(AppTheme::instance(),&AppTheme::changed,&d,[&]{style(&d);});
    auto *outer=new QVBoxLayout(&d);outer->setContentsMargins(22,18,22,18);outer->setSpacing(12);
    auto *title=label(&d,"Daily work plans");title->setStyleSheet("font-size:24px;font-weight:700");outer->addWidget(title);
    auto *tabs=new QTabWidget(&d);outer->addWidget(tabs,1);
    auto *scroll=new QScrollArea(tabs);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *compose=new QWidget;
    scroll->setWidget(compose);
    scroll->viewport()->setAutoFillBackground(false);
    compose->setAutoFillBackground(false);
    tabs->addTab(scroll,"Send a work plan");
    d.resize(d.size().boundedTo(d.screen()->availableGeometry().size()-QSize(32,80)));
    auto *form=new QFormLayout(compose);form->setContentsMargins(18,18,18,18);form->setSpacing(10);
    auto *people=new QComboBox(compose);people->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);people->setObjectName("planEmployee");
    auto *first=new QLineEdit(compose),*last=new QLineEdit(compose),*from=new QLineEdit(compose),*to=new QLineEdit(inboxAddress,compose);
    for(auto *field:{first,last,from,to})field->setReadOnly(true);
    auto *names=new QHBoxLayout;names->addWidget(first);names->addWidget(last);
    auto *day=new QDateEdit(QDate::currentDate(),compose);day->setCalendarPopup(true);day->setDisplayFormat("dd MMM yyyy");day->setLocale(QLocale(QLocale::English));
    auto *subject=new QLineEdit(compose);subject->setMaxLength(160);
    auto dateSubject=[=]{if(!subject->isModified())subject->setText("Daily work plan - "+day->date().toString(Qt::ISODate));};
    dateSubject();QObject::connect(day,&QDateEdit::dateChanged,&d,dateSubject);
    auto *content=new QPlainTextEdit(compose);content->setPlaceholderText("Enter the day's schedule, work assignments and times.");content->setMinimumHeight(95);
    auto *help=label(compose);
    from->setObjectName("employeeFrom");
    auto *submit=new QPushButton("Send work plan",compose);submit->setProperty("primary",true);submit->setObjectName("sendWorkPlan");
    form->addRow("Employee",people);form->addRow("First / last name",names);

    form->addRow("Employee email",from);form->addRow("To",to);form->addRow("Work date",day);
    form->addRow("Subject",subject);form->addRow("Daily plan",content);
    form->addRow(help);form->addRow(submit);
    auto *status=label(&d);
    status->setObjectName("mailStatus");
    status->setStyleSheet("font-weight:600;");
    outer->insertWidget(1,status);
    auto *close=new QDialogButtonBox(QDialogButtonBox::Close,&d);outer->addWidget(close);
    QObject::connect(close,&QDialogButtonBox::rejected,&d,&QDialog::reject);
    QVector<Employee> roster;QString error;
    employees(roster,error);
    int chosen=0;
    for(const auto &e:roster){
        people->addItem(e.first+" "+e.last+"  ·  "+e.email,e.id);
        if(e.id==selected)chosen=people->count()-1;
    }
    auto update=[&]{
        const int i=people->currentIndex();
        if(i<0){submit->setEnabled(false);help->setText(error);return;}
        const auto &e=roster[i];first->setText(e.first);last->setText(e.last);from->setText(e.email);
        const bool enabled=validEmployeeEmail(e.email);
        help->setText(enabled?"Delivered by SkySense Gmail. Replies go to "+e.email+".":"Update this employee's email in Staff.");
        submit->setEnabled(enabled);status->clear();
    };
    people->setCurrentIndex(chosen);update();
    QObject::connect(people,&QComboBox::currentIndexChanged,&d,update);

    QTimer tracking;
    auto *receipt=label(compose);form->insertRow(form->rowCount()-1,receipt);
    QString ticket;
    auto checkTicket=[&]{
        if(ticket.isEmpty())return;
        const auto state=delivery(ticket);
        const auto code=ticket.left(8);
        if(state=="Queued")receipt->setText("Queued "+code+". Waiting for background delivery. No email sent yet.");
        else if(state=="Sending")receipt->setText("Sending "+code+"... Check the inbox before resubmitting.");
        else if(state.isEmpty())receipt->setText("Cannot check "+code+". Check with the administrator before resubmitting.");
        else{
            tracking.stop();
            receipt->setText(state=="Sent"?"Sent "+code+". Gmail accepted your work plan.":code+" - "+state);
        }
    };
    QObject::connect(&tracking,&QTimer::timeout,&d,checkTicket);
    QObject::connect(submit,&QPushButton::clicked,&d,[&]{
        if(!valid()){d.reject();return;}
        const int i=people->currentIndex();if(i<0)return;
        Plan p{roster[i],day->date(),subject->text().trimmed(),content->toPlainText().trimmed()};
        if(p.subject.isEmpty()){status->setText("Enter a subject before sending.");subject->setFocus();return;}
        if(p.content.isEmpty() || p.content.size()>30000){
            status->setText(p.content.isEmpty()?"Daily plan is empty. Enter your work for the day.":"Shorten the plan to 30,000 characters.");
            content->setFocus();scroll->ensureWidgetVisible(content);return;
        }
        if(AppSession::isAdministrator() && !hasInboxConfig()){
            tabs->setCurrentIndex(1);
            status->setText("Set up email delivery first. Your draft is still in Send a work plan.");
            return;
        }
        if(AppSession::isAdministrator()) resumeBackground();
        QString issue;
        auto id=enqueue(p,issue);
        if(id.isEmpty()){status->setText(issue);return;}
        status->clear();ticket=id;content->clear();tracking.start(2500);checkTicket();
    });
    if(AppSession::isAdministrator()){
        auto *setup=new QPushButton("Set up email delivery",compose);
        form->insertRow(0,setup);
        setup->setVisible(!hasInboxConfig());
        QObject::connect(setup,&QPushButton::clicked,&d,[=]{tabs->setCurrentIndex(1);});
        auto *settings=new QWidget(tabs);settings->setObjectName("planRelay");
        tabs->addTab(settings,"Email delivery");
        auto *layout=new QVBoxLayout(settings);
        layout->setContentsMargins(20,20,20,20);layout->setSpacing(16);
        layout->addWidget(label(settings,"Central delivery  |  "+inboxAddress));
        layout->addWidget(label(settings,"Set up once on a private administrator Windows account. Windows Credential Manager stores the two passwords on this PC. Delivery continues after closing SkySense and restarts at the next SkySense administrator sign-in."));
        auto *password=secret(settings);password->setPlaceholderText("SkySense Gmail app password");
        layout->addWidget(password);
        auto *oracle=secret(settings);oracle->setPlaceholderText("Oracle password for SKYSENSE");
        layout->addWidget(oracle);
        layout->addWidget(label(settings,"Saving starts delivery of pending and new plans. Leave this Windows session signed in."));
        auto *controls=new QHBoxLayout;layout->addLayout(controls);
        auto *enable=new QPushButton("Save and enable",settings);enable->setProperty("primary",true);
        auto *disable=new QPushButton("Stop and forget",settings);
        auto *retry=new QPushButton("Retry failed plans",settings);
        for(auto *b:{enable,disable,retry})controls->addWidget(b);
        auto *info=label(settings,relayStatus());layout->addWidget(info);
        layout->addWidget(label(settings,"Failed plans can be retried. Check Gmail manually for uncertain or interrupted deliveries before resubmitting."));
        layout->addStretch();
        auto *refreshState=new QTimer(settings);
        QObject::connect(refreshState,&QTimer::timeout,settings,[=]{info->setText(relayStatus());setup->setVisible(!hasInboxConfig());});
        refreshState->start(1500);
        auto *test=new QFutureWatcher<Result>(settings);
        QObject::connect(enable,&QPushButton::clicked,&d,[=]{
            if(!valid() || test->isRunning())return;
            auto key=password->text().remove(QRegularExpression("\\s+"));
            if(key.size()!=16){status->setText("Enter the 16-character SkySense Gmail app password.");return;}
            if(oracle->text().isEmpty()){status->setText("Enter the Oracle password for SKYSENSE.");return;}
            settings->setEnabled(false);tabs->setEnabled(false);status->setText("Checking Gmail...");
            test->setFuture(testRelay(key));
        });
        QObject::connect(test,&QFutureWatcher<Result>::finished,&d,[=]{
            tabs->setEnabled(true);settings->setEnabled(true);
            const auto key=password->text().remove(QRegularExpression("\\s+"));password->clear();
            if(!valid())return;
            const auto dbKey=oracle->text();oracle->clear();
            auto result=test->result();
            if(!result.error.isEmpty()){status->setText(result.error);return;}
            status->setText(enableBackground(key,dbKey));info->setText(relayStatus());setup->setVisible(!hasInboxConfig());
        });
        QObject::connect(disable,&QPushButton::clicked,&d,[=]{password->clear();oracle->clear();status->setText(forgetBackground());info->setText(relayStatus());setup->setVisible(!hasInboxConfig());});
        QObject::connect(retry,&QPushButton::clicked,&d,[=]{status->setText(retryFailed());});
        auto *box=new QWidget(tabs);box->setObjectName("adminPlanInbox");tabs->addTab(box,"Administrator inbox");
        auto *v=new QVBoxLayout(box);v->setContentsMargins(16,16,16,16);
        v->addWidget(label(box,"Gmail inbox  ·  "+inboxAddress+"  ·  Read only"));
        auto *bar=new QHBoxLayout;auto *key=secret(box);key->setPlaceholderText("Administrator Gmail app password");
        auto *refresh=new QPushButton("Refresh inbox",box);refresh->setProperty("primary",true);
        bar->addWidget(key,1);bar->addWidget(refresh);v->addLayout(bar);
        auto *grid=new QTableWidget(0,3,box);grid->setHorizontalHeaderLabels({"From","Subject","Date"});
        grid->setEditTriggers(QAbstractItemView::NoEditTriggers);grid->setSelectionBehavior(QAbstractItemView::SelectRows);
        grid->setSelectionMode(QAbstractItemView::SingleSelection);grid->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        grid->verticalHeader()->hide();v->addWidget(grid,1);
        auto *body=new QPlainTextEdit(box);body->setReadOnly(true);v->addWidget(body,1);
        auto *pages=new QHBoxLayout;auto *newer=new QPushButton("Newer",box),*older=new QPushButton("Older",box);
        newer->setEnabled(false);older->setEnabled(false);auto *count=label(box);
        pages->addWidget(count,1);pages->addWidget(newer);pages->addWidget(older);v->addLayout(pages);
        auto *autoRead=new QTimer(box);
        autoRead->setInterval(60000);
        autoRead->setObjectName("autoInboxTimer");
        struct Page { int offset=0,total=0; bool busy=false; int generation=0; };
        const auto page=std::make_shared<Page>();
        auto buttons=[=]{
            refresh->setEnabled(!page->busy);
            newer->setEnabled(!page->busy && page->offset>0);
            older->setEnabled(!page->busy && page->offset+15<page->total);
        };
        auto load=[=,&d](int requested){
            if(tabs->currentWidget()!=box || page->busy)return;
            if(!valid() || !AppSession::isAdministrator()){d.reject();return;}
            const bool saved=key->text().isEmpty() && hasInboxConfig();
            key->setVisible(!saved);
            if(!saved){
                autoRead->stop();
                if(key->text().trimmed().isEmpty()){
                    status->setText("Set up Email delivery on this PC for automatic access, or enter a Gmail app password here.");
                    return;
                }
            }
            const int next=qMax(0,requested),generation=page->generation;
            page->busy=true;buttons();
            status->setText("Checking Gmail...");
            auto *read=new QFutureWatcher<Result>(box);
            QObject::connect(read,&QFutureWatcher<Result>::finished,&d,[=,&d]{
                read->deleteLater();
                if(generation!=page->generation || tabs->currentWidget()!=box)return;
                if(!valid() || !AppSession::isAdministrator()){d.reject();return;}
                page->busy=false;
                auto result=read->result();
                if(!result.error.isEmpty()){
                    buttons();status->setText(result.error);
                    if(result.error.contains("sign-in") || result.error.contains("settings")){
                        autoRead->stop();key->clear();key->show();
                        status->setText("Check the saved password in Email delivery or enter a Gmail app password here.");
                    }
                    return;
                }
                page->offset=next;page->total=result.total;buttons();
                if(saved && !next)autoRead->start();else autoRead->stop();
                status->setText("Updated "+QTime::currentTime().toString("HH:mm:ss")+
                    (autoRead->isActive()?"  |  Automatic refresh every minute.":""));
                count->setText(result.letters.isEmpty()?"No messages on this page.":QString("%1 - %2 of %3").arg(next+1).arg(next+result.letters.size()).arg(result.total));
                QStringList previous;
                int chosen=0;
                const int current=grid->currentRow();
                if(current>=0)for(int j=0;j<3;++j)previous<<grid->item(current,j)->text();
                QSignalBlocker guard(grid);
                grid->setRowCount(0);
                for(const auto &m:result.letters){
                    const int i=grid->rowCount();grid->insertRow(i);int col=0;
                    const QStringList fields{m.sender,m.subject,m.date};
                    if(fields==previous)chosen=i;
                    for(const auto &s:fields){auto *item=new QTableWidgetItem(s);item->setToolTip(Qt::convertFromPlainText(s));grid->setItem(i,col++,item);}
                    grid->item(i,0)->setData(Qt::UserRole,m.body);
                }
                if(grid->rowCount())grid->selectRow(chosen);
                const auto text=grid->rowCount()?result.letters.at(chosen).body:QString();
                if(body->toPlainText()!=text)body->setPlainText(text);
            });
            if(saved)read->setFuture(openSavedInbox(next));
            else read->setFuture(openInbox(key->text().remove(' '),next));
        };
        QObject::connect(grid,&QTableWidget::itemSelectionChanged,&d,[=,&d]{
            if(!valid() || !AppSession::isAdministrator()){d.reject();return;}
            auto *item=grid->item(grid->currentRow(),0);body->setPlainText(item?item->data(Qt::UserRole).toString():QString());
        });
        QObject::connect(autoRead,&QTimer::timeout,&d,[=]{load(0);});
        QObject::connect(refresh,&QPushButton::clicked,&d,[=]{load(0);});
        QObject::connect(newer,&QPushButton::clicked,&d,[=]{load(page->offset-15);});
        QObject::connect(older,&QPushButton::clicked,&d,[=]{load(page->offset+15);});
        QObject::connect(tabs,&QTabWidget::currentChanged,&d,[=](int){
            status->clear();password->clear();oracle->clear();
            if(tabs->currentWidget()==box){load(0);return;}
            ++page->generation;page->busy=false;page->offset=page->total=0;
            autoRead->stop();buttons();key->clear();body->clear();
            QSignalBlocker guard(grid);grid->setRowCount(0);count->clear();
        });
    }
    QTimer sessionCheck;QObject::connect(&sessionCheck,&QTimer::timeout,&d,[&]{if(!valid())d.reject();});sessionCheck.start(10000);
    d.exec();
}
}
