#include "staffjournal.h"
#include "planmail.h"
#include "appsession.h"
#include <QtNetwork>
#include <QtConcurrent>
#include <QSqlQuery>
#include <QSqlError>
#include <QRegularExpression>
#include <QUuid>
#include <QStringDecoder>

namespace PlanMail {
static bool readEmployees(QVector<Employee> &out,QString &error,bool worker) {
    out.clear();
    if(!worker && !AppSession::stillValid()){error="Please sign in again.";return false;}
    QSqlQuery q;
    QString sql="SELECT p.ID_PERSONNEL,p.PRENOM,p.NOM,p.EMAIL FROM PERSONNEL p WHERE UPPER(p.STATUT)='ACTIVE' AND COALESCE(p.ROLE,'-')<>'ADMIN' ";
    if(!worker && !AppSession::isAdministrator())
        sql+="AND p.ID_PERSONNEL=? AND NVL(p.ACCOUNT_REVISION,1)=? ";
    q.prepare(sql+"ORDER BY p.NOM,p.PRENOM");
    if(!worker && !AppSession::isAdministrator()){
        q.addBindValue(QString::number(AppSession::accountId()));
        q.addBindValue(AppSession::revision());
    }
    if(!q.exec()){error="Could not read employees from Oracle. "+q.lastError().text().section(QChar::Null,0,0);return false;}
    while(q.next()){
        if(q.value(3).toString().trimmed().compare(inboxAddress,Qt::CaseInsensitive)==0)continue;
        out.append({q.value(0).toString(),q.value(1).toString(),q.value(2).toString(),q.value(3).toString().trimmed()});
    }
    if(q.lastError().isValid()){out.clear();error="Oracle could not load the full employee list.";return false;}
    if(out.isEmpty()){error=AppSession::isAdministrator()?"Add an active non-administrator employee to send a report.":"No active employee is linked to this account.";return false;}
    return true;
}

bool employees(QVector<Employee> &out,QString &error){
    return readEmployees(out,error,false);
}
bool validEmployeeEmail(const QString &email) {
    static const QRegularExpression address(R"(^[a-zA-Z0-9._%+\-]+@[a-zA-Z0-9.-]+\.[A-Za-z]{2,}\z)");
    return email.size()<=254 && address.match(email).hasMatch()
        && email.compare(inboxAddress,Qt::CaseInsensitive)!=0;
}
static QByteArray words(const QString &s) {
    QByteArray out,part;
    auto flush=[&]{if(!out.isEmpty())out+="\r\n ";out+="=?UTF-8?B?"+part.toBase64()+"?=";part.clear();};
    for(char32_t cp:s.toUcs4()){
        auto bytes=QString::fromUcs4(&cp,1).toUtf8();
        if(part.size()+bytes.size()>42)flush();
        part+=bytes;
    }
    if(!part.isEmpty())flush();
    return out;
}
QByteArray encode(const Plan &p) {
    const auto &e=p.employee;
    const auto address=inboxAddress;
    if(!validEmployeeEmail(e.email) || p.content.size()>30000 || p.subject.size()>160 || !p.date.isValid() || p.subject.trimmed().isEmpty() ||
       p.subject.contains('\r') || p.subject.contains('\n') || p.content.trimmed().isEmpty())return {};
    const QString name=(e.first+" "+e.last).simplified();
    const auto body=("Daily work plan\n\nEmployee: "+name+"\nEmployee email: "+e.email.simplified()+"\nDate: "+p.date.toString(Qt::ISODate)+"\n\n"+p.content.trimmed()).toUtf8().toBase64();
    QByteArray raw="From: "+words(name)+" <"+address.toUtf8()+">\r\nReply-To: <"+e.email.toUtf8()+">\r\nTo: "+inboxAddress.toUtf8()+
        "\r\nSubject: "+words(p.subject.trimmed())+"\r\nDate: "+QDateTime::currentDateTimeUtc().toString(Qt::RFC2822Date).toLatin1()+
        "\r\nMessage-ID: <"+QUuid::createUuid().toString(QUuid::Id128).toLatin1()+"@"+address.section('@',1).toLatin1()+
        ">\r\nMIME-Version: 1.0\r\nContent-Type: text/plain; charset=UTF-8\r\nContent-Transfer-Encoding: base64\r\n\r\n";
    for(int i=0;i<body.size();i+=76)raw+=body.mid(i,76)+"\r\n";
    return raw;
}
namespace {
QByteArray unquote(QByteArray b){
    b.replace("=\r\n","");b.replace("=\n","");
    QByteArray out;
    for(int i=0;i<b.size();++i){
        if(b[i]=='=' && i+2<b.size()){
            bool ok=false;auto n=b.mid(i+1,2).toUInt(&ok,16);
            if(ok){out+=char(n);i+=2;continue;}
        }
        out+=b[i];
    }
    return out;
}
QString asText(const QByteArray &b,const QByteArray &charset){
    if(charset.isEmpty())return QString::fromUtf8(b);
    QStringDecoder decoder(charset.constData());
    if(decoder.isValid())return decoder.decode(b);
    return QString::fromUtf8(b);
}
QString header(const QByteArray &headers,const QString &key){
    const auto h=QString::fromUtf8(headers).replace(QRegularExpression("\\r?\\n[ \\t]+")," ");
    auto v=QRegularExpression("(?im)^"+key+":[ \\t]*([^\\r\\n]*)").match(h).captured(1).trimmed();
    v.replace(QRegularExpression("\\?=\\s+=\\?"),"?==?");
    auto matches=QRegularExpression(R"(=\?([^?]+)\?([bBqQ])\?([^?]*)\?=)").globalMatch(v);
    QString out;int pos=0;
    while(matches.hasNext()){
        auto m=matches.next();out+=v.mid(pos,m.capturedStart()-pos);
        auto bytes=m.captured(3).toLatin1();
        out+=asText(m.captured(2).toLower()=="b"?QByteArray::fromBase64(bytes):unquote(bytes.replace('_',' ')),m.captured(1).toLatin1());
        pos=m.capturedEnd();
    }
    return out+v.mid(pos);
}
QString plain(QByteArray raw,int depth=0){
    if(depth>6)return {};
    int split=raw.indexOf("\r\n\r\n");if(split<0)return {};
    auto head=raw.left(split),body=raw.mid(split+4);
    const auto type=header(head,"Content-Type");
    if(header(head,"Content-Disposition").startsWith("attachment",Qt::CaseInsensitive))return {};
    if(type.startsWith("multipart/",Qt::CaseInsensitive)){
        auto token=QRegularExpression("(?i)boundary\\s*=\\s*\"?([^\";\\s]+)").match(type).captured(1).toUtf8();
        if(token.isEmpty())return {};
        QByteArray sep="--"+token;
        int a=body.indexOf(sep);
        while(a>=0){
            int b=body.indexOf(sep,a+sep.size());if(b<0)break;
            auto text=plain(body.mid(a+sep.size(),b-a-sep.size()).trimmed(),depth+1);
            if(!text.isEmpty())return text;
            a=b;
        }
        return {};
    }
    if(!type.isEmpty() && !type.startsWith("text/plain",Qt::CaseInsensitive))return {};
    auto transfer=header(head,"Content-Transfer-Encoding").toLower();
    if(transfer=="base64")body=QByteArray::fromBase64(body);
    if(transfer=="quoted-printable")body=unquote(body);
    return asText(body,QRegularExpression("(?i)charset=\"?([^\";\\s]+)").match(type).captured(1).toLatin1()).trimmed();
}
struct Failure {QString why;};
class Channel {
    QSslSocket socket;
    QDeadlineTimer deadline{60000};
public:
    Channel(const QString &host,int port){
        socket.setPeerVerifyMode(QSslSocket::VerifyPeer);
        socket.connectToHostEncrypted(host,port);
        if(!socket.waitForEncrypted(15000))throw Failure{"Secure connection to "+host+" failed. "+socket.errorString()};
    }
    void write(const QByteArray &bytes){
        if(socket.write(bytes+"\r\n")!=bytes.size()+2)throw Failure{"Connection interrupted."};
        while(socket.bytesToWrite())if(!socket.waitForBytesWritten(10000))throw Failure{"Unable to write to the mail server."};
    }
    void wait(){
        if(deadline.hasExpired() || !socket.waitForReadyRead(int(qMin<qint64>(15000,deadline.remainingTime()))))
            throw Failure{"Mail server timed out or closed the connection."};
    }
    QByteArray line(){
        while(!socket.canReadLine()){if(socket.bytesAvailable()>65536)throw Failure{"Invalid mail server response."};wait();}
        return socket.readLine().trimmed();
    }
    void expect(int code){
        for(;;){
            auto s=line();
            if(s.left(3).toInt()!=code){
                if(s.startsWith("535") || s.startsWith("534"))throw Failure{"Authentication refused. Check the sender address and its app password."};
                throw Failure{"SMTP refused the request (code "+QString::fromLatin1(s.left(3))+")."};
            }
            if(s.size()<4 || s[3]!='-')return;
        }
    }
    QList<QByteArray> command(const QByteArray &cmd,int *count=nullptr){
        write("A1 "+cmd);
        QList<QByteArray> messages;
        for(;;){
            auto s=line();
            if(s.startsWith("A1 OK"))return messages;
            if(s.startsWith("A1 ") || s.startsWith("* BYE"))throw Failure{cmd.startsWith("LOGIN")?"Gmail sign-in failed. Check the administrator app password.":"Gmail could not retrieve the inbox."};
            if(count && s.endsWith(" EXISTS"))*count=s.split(' ').value(1).toInt();
            if(s.endsWith('}')){
                auto i=s.lastIndexOf('{');bool ok=false;int n=s.mid(i+1,s.size()-i-2).toInt(&ok);
                if(!ok || n<0 || n>262144)throw Failure{"Invalid message length."};
                QByteArray data;
                while(data.size()<n){if(!socket.bytesAvailable())wait();auto chunk=socket.read(n-data.size());if(chunk.isEmpty())throw Failure{"Incomplete Gmail response."};data+=chunk;}
                messages.append(data);
            }
        }
    }
};
}
Letter decode(const QByteArray &raw){
    auto h=raw.left(raw.indexOf("\r\n\r\n"));
    auto body=plain(raw);
    if(body.isEmpty())body="No plain-text preview available. Open Gmail to view this message.";
    auto sender=header(h,"From");
    auto reply=header(h,"Reply-To");
    if(sender.endsWith("<"+inboxAddress+">") && !reply.isEmpty())sender+="  |  Reply-To: "+reply;
    return {sender,header(h,"Subject"),header(h,"Date"),body};
}
static Result send(const Plan &p,const QString &password,bool testOnly){
    Result r;bool submitted=false;
    try{
        const auto address=inboxAddress;
        const auto msg=testOnly?QByteArray():encode(p);
        if((!testOnly && msg.isEmpty()) || password.isEmpty())throw Failure{"Check the sender address, date, subject, plan and app password."};
        Channel c("smtp.gmail.com",465);
        c.expect(220);c.write("EHLO skysense.local");c.expect(250);
        c.write("AUTH LOGIN");c.expect(334);c.write(address.toUtf8().toBase64());c.expect(334);
        c.write(password.toUtf8().toBase64());c.expect(235);
        if(testOnly){c.write("QUIT");return r;}
        c.write("MAIL FROM:<"+address.toUtf8()+">");c.expect(250);
        c.write("RCPT TO:<"+inboxAddress.toUtf8()+">");c.expect(250);
        c.write("DATA");c.expect(354);submitted=true;c.write(msg+".");c.expect(250);
    }catch(const Failure &f){r.error=submitted && !f.why.startsWith("SMTP refused")?"Delivery uncertain. Check the inbox before retrying.":f.why;}
    return r;
}
static Result inbox(const QString &password,int offset){
    Result r;
    try{
        if(password.isEmpty() || password.contains('\r') || password.contains('\n') || offset<0)throw Failure{"Enter the administrator Gmail app password."};
        Channel c("imap.gmail.com",993);
        if(!c.line().startsWith("* OK"))throw Failure{"Gmail IMAP is unavailable."};
        auto secret=password.toUtf8();secret.replace("\\","\\\\");secret.replace("\"","\\\"");
        c.command("LOGIN \""+inboxAddress.toUtf8()+"\" \""+secret+"\"");
        c.command("EXAMINE INBOX",&r.total);
        int last=r.total-offset;
        if(last>0){
            auto msgs=c.command("FETCH "+QByteArray::number(qMax(1,last-14))+":"+QByteArray::number(last)+" (BODY.PEEK[]<0.262144>)");
            for(auto &m:msgs){
                auto letter=decode(m);
                if(m.size()==262144)letter.body+="\n\nPreview limited to 256 KB.";
                r.letters.prepend(letter);
            }
        }
    }catch(const Failure &f){r.error=f.why;}
    return r;
}
QFuture<Result> openInbox(const QString &password,int offset){
    if(!AppSession::isAdministrator() || !AppSession::stillValid())
        return QtFuture::makeReadyValueFuture(Result{QStringLiteral("Administrator access required."),{},0});
    return QtConcurrent::run([password,offset]{return inbox(password,offset);});
}
namespace {
bool adminSession(){return AppSession::isAdministrator() && AppSession::stillValid();}
// Keep each report in the sender's existing Oracle journal. Lock only for a
// state transition and release before connecting to Gmail.
bool transition(QString owner,QString id,QString from,QString to,QString detail={}){
    QString issue;
    return StaffJournal::change(owner,issue,[&](QList<StaffJournal::Person>& people,QString &){
        if(people.size()!=1)return -1;
        auto &log=people.first().log;
        for(int i=0;i<log.size();++i){
            auto e=log.at(i).toObject();
            if(e["kind"]!="report"||e["id"]!=id||e["state"]!=from)continue;
            e["state"]=to;e["result"]=detail.left(240);
            e["details"]=to;
            if(to=="Sent")e.remove("content");
            log.replace(i,e);return 0;
        }
        return -1;
    });
}
}
QString dispatchOne(const QString &password){
    QList<StaffJournal::Person> people;QString error;
    if(!StaffJournal::read(people,error))return error;
    QString owner,oldest;QJsonObject next;
    for(const auto &person:people)for(const auto &value:person.log){
        const auto e=value.toObject();
        if(e["kind"]!="report"||e["state"]!="Queued")continue;
        if(oldest.isEmpty()||e["at"].toString()<oldest){
            oldest=e["at"].toString();owner=person.id;next=e;
        }
    }
    if(next.isEmpty())return {};
    const auto id=next["id"].toString();
    Plan plan{{},QDate::fromString(next["day"].toString(),Qt::ISODate),next["subject"].toString(),next["content"].toString()};
    QVector<Employee> roster;
    if(!readEmployees(roster,error,true))return error;
    for(const auto &e:roster)if(e.id==owner){plan.employee=e;break;}
    if(!transition(owner,id,"Queued","Sending"))return {};
    const auto result=encode(plan).isEmpty()?Result{"Check the active employee, email and plan.",{},0}:send(plan,password,false);
    const QString state=result.error.isEmpty()?"Sent":result.error.startsWith("Delivery uncertain")?"Uncertain":"Failed";
    if(!transition(owner,id,"Sending",state,result.error))return "Check Gmail before sending again.";
    return state+" "+id.left(8)+" "+result.error;
}
QString enqueue(const Plan &plan,QString &error){
    error.clear();
    QVector<Employee> allowed;
    if(!employees(allowed,error))return {};
    for(const auto &e:allowed){
        if(e.id!=plan.employee.id || e.email!=plan.employee.email)continue;
        Plan verified=plan;verified.employee=e;
        if(encode(verified).isEmpty()){error="Check the staff email, work date, subject and daily plan.";return {};}
        const auto id=QUuid::createUuid().toString(QUuid::WithoutBraces);
        const auto creator=QString::number(AppSession::accountId());
        if(!StaffJournal::change(e.id,error,[&](QList<StaffJournal::Person>& people,QString &issue){
            if(people.size()!=1||!people.first().active){issue="Employee no longer active.";return -1;}
            people.first().append("report","Daily report",{{"id",id},{"creator",creator},{"state","Queued"},{"details","Queued"},
                {"day",plan.date.toString(Qt::ISODate)},{"subject",plan.subject},{"content",plan.content}});
            return 0;
        }))return {};
        return id;
    }
    error="Employee details changed. Reopen the plan.";return {};
}
QString delivery(const QString &id){
    if(!AppSession::stillValid())return {};
    const auto creator=QString::number(AppSession::accountId());
    QList<StaffJournal::Person> people;QString issue;
    if(!StaffJournal::read(people,issue,false,AppSession::isAdministrator()?QString():creator))return {};
    for(const auto &person:people)for(const auto &value:person.log){
        const auto e=value.toObject();
        if(e["kind"]=="report"&&e["id"]==id&&e["creator"]==creator)
            return (e["state"].toString()+" "+e["result"].toString()).trimmed();
    }
    return {};
}
QFuture<Result> testRelay(const QString &password){
    if(!adminSession())return QtFuture::makeReadyValueFuture(Result{"Administrator access required.",{},0});
    return QtConcurrent::run([password]{return send({},password,true);});
}
QString retryFailed(){
    if(!adminSession())return "Administrator access required.";
    QList<StaffJournal::Person> people;QString error;
    if(!StaffJournal::read(people,error))return error;
    int count=0;
    for(const auto &person:people)for(const auto &value:person.log){
        const auto e=value.toObject();
        if(e["kind"]=="report"&&e["state"]=="Failed"&&transition(person.id,e["id"].toString(),"Failed","Queued"))++count;
    }
    return QString("%1 failed plans queued again.").arg(count);
}
}
