#pragma once
#include "staffaccounts.h"
#include <QWidget>
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

class StaffAccountPanel final : public QWidget {
    Q_OBJECT
public:
    explicit StaffAccountPanel(QWidget *parent);
    void reset();
    void selectMember(const QString &id,const QString &name,const QString &staffEmail,bool active);
signals:
    void loginSaved();
private:
    void reload();
    void save();
    void removeLogin();
    void createLogin();
    StaffAccounts::Account account;
    QString staffId,memberName,contact;
    bool memberActive=false;
    QLabel *heading,*state,*message;
    QLineEdit *email,*password;
    QComboBox *role;
    QPushButton *submit,*removeButton;
};
