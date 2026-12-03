#include "staffmail.h"
#include "staffid.h"
#include "appsession.h"
#include <QSettings>
#include <QRegularExpression>
#include <QCoreApplication>
#include <QUuid>
#include <QDateTime>
#include <QFile>

namespace StaffMail {
static QString sessionPassword;
static qint64 passwordOwner=-1;
void clearSession() {
    sessionPassword.clear();passwordOwner=-1;
    if(auto *app=QCoreApplication::instance())
        for(auto *job:app->findChildren<SmtpJob*>())job->cancel();
}
Settings settings() {
    QSettings q; q.beginGroup("StaffLeaveMail");Settings s;
    s.automatic=q.value("automatic",true).toBool();s.implicitTls=q.value("implicitTls",false).toBool();
    s.host=q.value("host").toString();s.sender=q.value("sender").toString();s.username=q.value("username").toString();s.port=q.value("port",587).toInt();
    s.subject=q.value("subject",s.subject).toString();s.body=q.value("body",s.body).toString();
    s.rejectedSubject=q.value("rejectedSubject",s.rejectedSubject).toString();s.rejectedBody=q.value("rejectedBody",s.rejectedBody).toString();
    if(AppSession::active() && passwordOwner==AppSession::accountId())s.password=sessionPassword;
    else {sessionPassword.clear();passwordOwner=-1;}
    // Deployment credentials are provided outside the user interface.
    if(!qEnvironmentVariableIsEmpty("SKYSENSE_SMTP_EMAIL")) {
        s.host="smtp.gmail.com";s.port=587;s.implicitTls=false;
        s.sender=qEnvironmentVariable("SKYSENSE_SMTP_EMAIL").trimmed();s.username=s.sender;
        s.password=qEnvironmentVariable("SKYSENSE_SMTP_PASSWORD");s.password.remove(' ');
    }
    return s;
}
bool validAddress(const QString &s) {
    return QRegularExpression("^[A-Za-z0-9.!#$%&'*+/=?^_`{|}~-]+@[A-Za-z0-9.-]+\\.[A-Za-z]{2,}$").match(s).hasMatch();
}
bool saveSettings(const Settings &s,QString &error) {
    if(!AppSession::isAdministrator() || !AppSession::stillValid()){error="Only the administrator can change email settings.";return false;}
    if(s.subject.trimmed().isEmpty() || s.subject.contains('\n') || s.subject.contains('\r') || s.body.trimmed().isEmpty()) {error="Enter a single-line subject and a message.";return false;}
    if(s.rejectedSubject.trimmed().isEmpty() || s.rejectedSubject.contains('\n') || s.rejectedSubject.contains('\r') || s.rejectedBody.trimmed().isEmpty()) {error="Enter a single-line refusal subject and a refusal message.";return false;}
    if(!s.sender.isEmpty() && !validAddress(s.sender)){error="Enter a valid sender email address.";return false;}
    if(s.port<1 || s.port>65535){error="Invalid SMTP port.";return false;}
    QSettings q;q.beginGroup("StaffLeaveMail");
    q.setValue("automatic",s.automatic);q.setValue("implicitTls",s.implicitTls);q.setValue("host",s.host.trimmed());q.setValue("port",s.port);q.setValue("sender",s.sender.trimmed());q.setValue("username",s.username.trimmed());q.setValue("subject",s.subject);q.setValue("body",s.body);q.sync();
    q.setValue("rejectedSubject",s.rejectedSubject);q.setValue("rejectedBody",s.rejectedBody);q.sync();
    if(q.status()!=QSettings::NoError){error="Could not save the email settings.";return false;}
    sessionPassword=s.password;passwordOwner=AppSession::accountId();return true;
}
QString expand(QString text,const StaffPayroll::Person &p,const StaffPayroll::Period &period) {
    text.replace("{{name}}",p.name);text.replace("{{staff_id}}",StaffId::display(p.id));
    text.replace("{{start_date}}",period.start.toString("dd MMM yyyy"));text.replace("{{end_date}}",period.end.toString("dd MMM yyyy"));return text;
}
static QString html(const QString &subject,const QString &body,const QString &logo,bool dark=false) {
    const QString foreground=dark?"#e3efff":"#153253";
    const QString background=dark?"#192c43":"#ffffff";
    const QString accent=dark?"#58a6ff":"#0877ed";
    return "<html><body style='font-family:Segoe UI;color:"+foreground+";background:"+background+"'><div style='padding:24px'><img width='170' src='"+logo+"'><h1 style='color:"+accent+"'>Leave request update</h1><h3>"+subject.toHtmlEscaped()+"</h3><p style='line-height:160%'>"+body.toHtmlEscaped().replace("\n","<br>")+"</p></div></body></html>";
}
QString preview(const Settings &s,const StaffPayroll::Person &p,const StaffPayroll::Period &period,bool dark) {
    return html(expand(s.subject,p,period),expand(s.body,p,period),":/assets/logo/skysense_logo.png",dark);
}
QByteArray message(const QString &sender,const QString &recipient,const QString &subject,const QString &body) {
    if(!validAddress(sender)||!validAddress(recipient)||subject.contains('\r')||subject.contains('\n'))return {};
    auto encode=[](QByteArray bytes){bytes=bytes.toBase64();QByteArray out;for(int i=0;i<bytes.size();i+=76)out+=bytes.mid(i,76)+"\r\n";return out;};
    const auto token=QUuid::createUuid().toString(QUuid::Id128).toUtf8();const QByteArray related="SkySense_"+token,alternative="Text_"+token;
    QByteArray result="From: SkySense HR Department <"+sender.toUtf8()+">\r\nTo: <"+recipient.toUtf8()+">\r\nSubject: =?UTF-8?B?"+subject.toUtf8().toBase64()+"?=\r\nDate: "+QDateTime::currentDateTimeUtc().toString(Qt::RFC2822Date).toUtf8()+"\r\nMessage-ID: <"+token+"@skysense.local>\r\nMIME-Version: 1.0\r\nContent-Type: multipart/related; boundary=\""+related+"\"\r\n\r\n";
    result+="--"+related+"\r\nContent-Type: multipart/alternative; boundary=\""+alternative+"\"\r\n\r\n";
    result+="--"+alternative+"\r\nContent-Type: text/plain; charset=UTF-8\r\nContent-Transfer-Encoding: base64\r\n\r\n"+encode(body.toUtf8());
    result+="--"+alternative+"\r\nContent-Type: text/html; charset=UTF-8\r\nContent-Transfer-Encoding: base64\r\n\r\n"+encode(html(subject,body,"cid:logo@skysense").toUtf8())+"--"+alternative+"--\r\n";
    QFile logo(":/assets/logo/skysense_logo.png");if(logo.open(QIODevice::ReadOnly))result+="--"+related+"\r\nContent-Type: image/png\r\nContent-ID: <logo@skysense>\r\nContent-Disposition: inline; filename=\"skysense.png\"\r\nContent-Transfer-Encoding: base64\r\n\r\n"+encode(logo.readAll());
    return result+"--"+related+"--\r\n.\r\n";
}
SmtpJob::SmtpJob(QObject *parent):QObject(parent) {
    timer.setSingleShot(true);timer.setInterval(30000);
    connect(&timer,&QTimer::timeout,this,[this]{finish(false,"SMTP connection timed out.");});
    connect(&socket,&QSslSocket::encrypted,this,[this]{if(stage==3)send("EHLO skysense.local\r\n",4);});
    connect(&socket,&QSslSocket::sslErrors,this,[this](const QList<QSslError>&){finish(false,"TLS certificate verification failed. Check the SMTP server name and certificate.");});
    connect(&socket,&QSslSocket::errorOccurred,this,[this](QAbstractSocket::SocketError){finish(false,"SMTP connection failed: "+socket.errorString());});
    connect(&socket,&QSslSocket::disconnected,this,[this]{if(!done)finish(false,"SMTP server closed the connection.");});
    connect(&socket,&QSslSocket::readyRead,this,[this]{
        buffer+=socket.readAll();
        if(buffer.size()>65536){finish(false,"Unexpected SMTP response.");return;}
        while(!done && buffer.contains('\n')){
            const int end=buffer.indexOf('\n');QByteArray line=buffer.left(end).trimmed();buffer.remove(0,end+1);
            if(line.size()>=4 && line[3]==' '){bool ok=false;int code=line.left(3).toInt(&ok);if(ok)reply(code);else finish(false,"Invalid SMTP response.");}
        }
    });
}
void SmtpJob::start(const Settings &s,const QString &to,const QString &title,const QString &text) {
    config=s;recipient=to;subject=title;body=text;
    if(s.host.isEmpty() || !validAddress(s.sender) || !validAddress(to) || message(s.sender,to,title,text).isEmpty()) {finish(false,"Configure the SMTP host and valid sender/recipient addresses first.");return;}
    if(s.username.isEmpty() || s.password.isEmpty()){finish(false,"Configure the deployment SMTP credentials.");return;}
    socket.setPeerVerifyMode(QSslSocket::VerifyPeer);timer.start();
#ifdef SKYSENSE_SMTP_TEST
    if(localTest && s.host=="127.0.0.1"){socket.connectToHost(s.host,s.port);return;}
#endif
    if(!QSslSocket::supportsSsl()){finish(false,"TLS is unavailable. Install the Qt TLS backend and its runtime libraries.");return;}
    if(s.implicitTls)socket.connectToHostEncrypted(s.host,s.port);else socket.connectToHost(s.host,s.port);
}
void SmtpJob::send(const QByteArray &data,int next) { stage=next;timer.start();socket.write(data); }
void SmtpJob::cancel() { finish(false,"Email submission cancelled on sign-out.");socket.abort(); }
void SmtpJob::reply(int code) {
    if(done)return;
    bool encrypted=socket.isEncrypted();
#ifdef SKYSENSE_SMTP_TEST
    encrypted=encrypted || (localTest && config.host=="127.0.0.1");
#endif
    const int expected=stage==0?220:stage==2?220:(stage==5||stage==6)?334:stage==7?235:stage==10?354:250;
    if(code!=expected){finish(false,QString("SMTP server rejected step %1 (code %2).").arg(stage).arg(code));return;}
    switch(stage) {
    case 0: send("EHLO skysense.local\r\n",1);break;
    case 1: if(!encrypted){send("STARTTLS\r\n",2);break;} [[fallthrough]];
    case 4: if(!encrypted){finish(false,"Encrypted authentication is required.");return;}send("AUTH LOGIN\r\n",5);break;
    case 2:stage=3;socket.startClientEncryption();break;
    case 5:send(config.username.toUtf8().toBase64()+"\r\n",6);break;
    case 6:send(config.password.toUtf8().toBase64()+"\r\n",7);break;
    case 7:config.password.clear();send("MAIL FROM:<"+config.sender.toUtf8()+">\r\n",8);break;
    case 8:send("RCPT TO:<"+recipient.toUtf8()+">\r\n",9);break;
    case 9:send("DATA\r\n",10);break;
    case 10:bodySent=true;send(message(config.sender,recipient,subject,body),11);break;
    case 11:finish(true,{});break;
    default:finish(false,"Unexpected SMTP state.");break;
    }
}
void SmtpJob::finish(bool ok,const QString &error) {if(done)return;done=true;timer.stop();config.password.clear();if(ok)socket.write("QUIT\r\n");socket.disconnectFromHost();emit finished(ok,!ok && bodySent,error);}
void sendConfirmation(const StaffPayroll::Person &person,const StaffPayroll::Period &period,Completion completion) {
    const auto s=settings();QString error;
    if(!validAddress(person.email)){completion(false,"This staff member needs a valid email address.");return;}
    if(s.host.isEmpty() || s.password.isEmpty()){completion(false,"Confirmation is pending. Configure the deployment SMTP credentials.");return;}
    if(!StaffPayroll::claimEmail(period,error)){completion(false,error);return;}
    auto *job=new SmtpJob(QCoreApplication::instance());
    QObject::connect(job,&SmtpJob::finished,job,[=](bool ok,bool uncertain,const QString &message){
        QString databaseError;const QString state=ok?"Sent":uncertain?"Unknown":"Failed";
        const bool recorded=StaffPayroll::emailResult(period,state,message,databaseError);
        completion(ok && recorded,recorded?(ok?"Confirmation accepted by the SMTP server.":message):"Delivery state could not be saved: "+databaseError);job->deleteLater();
    });
    job->start(s,person.email,expand(s.subject,person,period),expand(s.body,person,period));
}
void afterLeaveSaved(const QString &id,QDate start,QDate end) {
    if(!settings().automatic)return;
    StaffPayroll::Snapshot s;QString error;if(!StaffPayroll::load(s,error))return;
    for(const auto &p:s.people)if(p.id==id)for(const auto &period:s.periods)
        if(period.id==id && period.start==start && period.end==end && period.kind=="Leave" && period.emailState=="Pending")
            sendConfirmation(p,period,[](bool,const QString &){});
}
}
