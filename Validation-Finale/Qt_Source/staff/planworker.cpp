#include "planmail.h"
#include "appsession.h"
#include "staffaccounts.h"
#include "connection.h"
#include <QtCore>
#include <QtSql>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <wincred.h>
#endif

namespace PlanMail {
namespace {
struct Config {
    qint64 account=0;
    int revision=0;
    QString oracle, gmail;
};
#ifdef PLAN_WORKER_TEST
constexpr auto target=L"SkySense.WorkPlan.UnitTest.v1";
constexpr auto folder="/SkySense/PlanWorkerTest";
#else
constexpr auto target=L"SkySense.WorkPlan.Delivery.v1";
constexpr auto folder="/SkySense/PlanWorker";
#endif
QString path(const QString &file){
    const QString dir=QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)+folder;
    QDir().mkpath(dir);
    return dir+"/"+file;
}
bool storeConfig(const Config &c){
#ifdef Q_OS_WIN
    QByteArray blob;
    QDataStream stream(&blob,QIODevice::WriteOnly);
    stream.setVersion(QDataStream::Qt_6_0);
    stream<<c.account<<c.revision<<c.oracle<<c.gmail;
    if(blob.size()>CRED_MAX_CREDENTIAL_BLOB_SIZE)return false;
    CREDENTIALW cred{};
    cred.Type=CRED_TYPE_GENERIC;
    cred.TargetName=const_cast<wchar_t*>(target);
    cred.UserName=const_cast<wchar_t*>(L"SkySense work plans");
    cred.Persist=CRED_PERSIST_LOCAL_MACHINE;
    cred.CredentialBlobSize=DWORD(blob.size());
    cred.CredentialBlob=reinterpret_cast<BYTE*>(blob.data());
    const bool ok=CredWriteW(&cred,0);
    SecureZeroMemory(blob.data(),blob.size());
    return ok;
#else
    Q_UNUSED(c);return false;
#endif
}
bool readConfig(Config &c){
#ifdef Q_OS_WIN
    PCREDENTIALW cred=nullptr;
    if(!CredReadW(target,CRED_TYPE_GENERIC,0,&cred))return false;
    QByteArray blob(reinterpret_cast<const char*>(cred->CredentialBlob),cred->CredentialBlobSize);
    SecureZeroMemory(cred->CredentialBlob,cred->CredentialBlobSize);
    CredFree(cred);
    QDataStream stream(&blob,QIODevice::ReadOnly);
    stream.setVersion(QDataStream::Qt_6_0);
    stream>>c.account>>c.revision>>c.oracle>>c.gmail;
    SecureZeroMemory(blob.data(),blob.size());
    return stream.status()==QDataStream::Ok && c.account>0 && !c.oracle.isEmpty() && c.gmail.size()==16;
#else
    Q_UNUSED(c);return false;
#endif
}
bool eraseConfig(){
#ifdef Q_OS_WIN
    return CredDeleteW(target,CRED_TYPE_GENERIC,0) || GetLastError()==ERROR_NOT_FOUND;
#else
    return false;
#endif
}
void report(const QString &text){
    QSaveFile file(path("state"));
    if(file.open(QIODevice::WriteOnly)){file.write(text.toUtf8());file.commit();}
}
bool running(){
    QLockFile lock(path("delivery.lock"));
    lock.setStaleLockTime(0);
    return !lock.tryLock() && lock.error()==QLockFile::LockFailedError;
}
bool admin(){return AppSession::isAdministrator() && AppSession::stillValid();}
bool launch(){
    if(running())return true;
    QFile::remove(path("state"));
    return QProcess::startDetached(QCoreApplication::applicationFilePath(),{"--work-plan-delivery"},QCoreApplication::applicationDirPath());
}
}
static bool inboxConfig(Config &c){
    return admin() && readConfig(c) && c.account==AppSession::accountId()
        && c.revision==AppSession::revision();
}
bool hasInboxConfig(){
    Config c;
    return inboxConfig(c);
}
QFuture<Result> openSavedInbox(int offset){
    Config c;
    if(!inboxConfig(c))
        return QtFuture::makeReadyValueFuture(Result{"Check administrator settings.",{},0});
    return openInbox(c.gmail,offset);
}
QString enableBackground(const QString &gmail,const QString &oracle){
    if(!admin())return "Administrator access required.";
    if(gmail.size()!=16 || oracle.isEmpty())return "Enter both passwords.";
    bool ok=false;
    {
        auto db=QSqlDatabase::addDatabase("QODBC","WorkPlanSetup");
        db.setDatabaseName("SKYSENSE");
        ok=db.open("SKYSENSE",oracle);
        db.close();
    }
    QSqlDatabase::removeDatabase("WorkPlanSetup");
    if(!ok)return "Check the Oracle password for SKYSENSE. Settings unchanged.";
    if(!admin() || !storeConfig({AppSession::accountId(),AppSession::revision(),oracle,gmail}))
        return "Could not save settings in Windows Credential Manager.";
    return launch()?"Saved. Checking background delivery...":"Saved, but the worker could not start. Sign in again.";
}
void resumeBackground(){
    if(!admin())return;
    Config c;
    if(readConfig(c) && c.account==AppSession::accountId() && c.revision==AppSession::revision())launch();
}
QString forgetBackground(){
    if(!admin() || !eraseConfig())return "Could not remove delivery settings.";
    QFile::remove(path("state"));
    return "Saved credentials removed. A delivery in progress may finish.";
}
QString relayStatus(){
    if(!AppSession::isAdministrator())return {};
    QFile f(path("state"));
    const QString state=f.open(QIODevice::ReadOnly)?QString::fromUtf8(f.read(600)):QString();
    if(!running()){
        Config config;
        if(!readConfig(config))return "Not configured. Enter the Gmail app password and Oracle password to deliver queued plans.";
        return "Off. "+state;
    }
    if(f.fileTime(QFileDevice::FileModificationTime).secsTo(QDateTime::currentDateTime())>100)
        return "Waiting for a background update. Check the Oracle connection.";
    return state.isEmpty()?QString("Starting..."):state;
}
int backgroundMain(){
    QLockFile lock(path("delivery.lock"));
    lock.setStaleLockTime(0);
    if(!lock.tryLock())return 0;
    QTimer tick;
    tick.setInterval(4000);
    QString previous, last;
    int failures=0;
    auto poll=[&]{
        Config c;
        if(!readConfig(c)){QCoreApplication::quit();return;}
        auto &connection=Connection::createInstance();
        if(c.oracle!=previous){connection.database().close();previous=c.oracle;failures=0;}
        if(!connection.isConnected() && !connection.createConnection(c.oracle)){
            report("Oracle unavailable. Check the DSN and the saved password.");
            if(connection.lastConnectionError().contains("ORA-01017") || ++failures>=5)QCoreApplication::quit();
            else tick.setInterval(30000);
            return;
        }
        if(!StaffAccounts::current(c.account,c.revision,"Administrator")){
            QSqlQuery check;
            if(!check.exec("SELECT 1 FROM dual")){
                connection.database().close();report("Reconnecting to Oracle...");return;
            }
            report("Administrator authorization changed. Configure delivery again.");
            QCoreApplication::quit();return;
        }
        failures=0;tick.setInterval(4000);
        report("Active. "+last);
        auto result=dispatchOne(c.gmail);
        if(!result.isEmpty())last=result;
        if(result.contains("Authentication refused")){
            report("Gmail refused authentication. Update the saved password.");
            QCoreApplication::quit();return;
        }
        report("Active. "+last);
    };
    QObject::connect(&tick,&QTimer::timeout,&tick,poll);
    tick.start();
    QTimer::singleShot(0,&tick,poll);
    return QCoreApplication::exec();
}
#ifdef PLAN_WORKER_TEST
bool testVault(){
    Config a{44,1,"test-only","abcdefghijklmnop"},b;
    if(!storeConfig(a))return false;
    bool ok=readConfig(b) && b.account==a.account && b.revision==1 && b.gmail==a.gmail && b.oracle==a.oracle;
    ok=ok && !hasInboxConfig();
    a.account=AppSession::accountId();a.revision=AppSession::revision();
    ok=ok && storeConfig(a) && hasInboxConfig();
    return eraseConfig() && ok && !readConfig(b) && !hasInboxConfig();
}
#endif
}
