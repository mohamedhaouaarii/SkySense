#pragma once
#include "skyline.h"
#include "apptheme.h"
#include <QDialog>
#include <QScreen>
#include <QPushButton>
#include <QLabel>
#include <QVBoxLayout>
#include <QListWidget>
#include <QStyledItemDelegate>
#include <QTextBrowser>

namespace ReplacementView {
inline void setup(QDialog &dialog,int width,int height){
    dialog.setAttribute(Qt::WA_StyledBackground,true);
    const QSize space=dialog.screen()->availableGeometry().size()-QSize(38,64);
    dialog.resize(QSize(width,height).boundedTo(space));
    dialog.setMinimumSize(QSize(720,480).boundedTo(space));
    dialog.setStyleSheet(R"(
        QDialog{background:#f2f6fc;}
        QLabel{background:transparent;border:none;color:#142e50;font:13px 'Segoe UI';}
        QLabel[kind="heading"]{font:700 16px 'Segoe UI';}
        QLabel[kind="muted"]{font:12px 'Segoe UI';color:#506686;}
        QLabel[kind="accent"]{font:600 12px 'Segoe UI';color:#165acd;}
        QLabel[kind="good"]{font:600 12px 'Segoe UI';color:#047354;background:#def6eb;border-radius:7px;padding:5px 10px;}
        QLabel[kind="warning"]{font:600 12px 'Segoe UI';color:#994516;background:#fff2dc;border-radius:7px;padding:5px 10px;}
        QLabel[kind="count"]{font:700 27px 'Segoe UI';color:#163f89;}
        QLabel[kind="name"]{font:700 22px 'Segoe UI';}
        QFrame[panel="true"],QTextBrowser{background:white;color:#19334f;border-radius:13px;border:1px solid #d8e3f2;}
        QPushButton{font:600 13px 'Segoe UI';background:white;color:#234472;border:1px solid #cfdbed;border-radius:9px;padding:8px 14px;}
        QPushButton:hover,QPushButton:focus{background:#e4efff;border-color:#3372dd;}
        QPushButton[action="true"]{background:#1756da;color:white;border:1px solid #1756da;}
        QPushButton[action="true"]:hover,QPushButton[action="true"]:focus{background:#103fa9;}
        QPushButton:disabled{color:#76879f;border-color:#d5deec;background:#e7eef8;}
        QComboBox{background:white;border:1px solid #cfddef;color:#234472;border-radius:8px;padding:6px 24px 6px 10px;font:600 12px 'Segoe UI';}
        QComboBox::drop-down{width:23px;border:0;}
        QComboBox::down-arrow{image:url(:/assets/icons/chevron_down.svg);width:12px;height:12px;}
        QListWidget{background:transparent;border:0;outline:0;padding:0;}
        QTextBrowser{selection-background-color:#2360cf;selection-color:white;}
        QScrollBar:vertical{background:transparent;width:9px;margin:1px;}
        QScrollBar::handle:vertical{background:#adc3df;border-radius:4px;min-height:24px;}
        QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0;}
        QScrollBar::add-page:vertical,QScrollBar::sub-page:vertical{background:transparent;}
    )");
}
inline QLabel *caption(const QString &value,const char *kind="muted"){
    auto *l=new QLabel(value);l->setTextFormat(Qt::PlainText);l->setProperty("kind",kind);
    return l;
}
inline QFrame *panel(){
    auto *card=new QFrame;card->setProperty("panel",true);return card;
}
inline QPushButton *action(const QString &name,bool primary=false){
    auto *b=new QPushButton(name);b->setAutoDefault(false);
    b->setProperty("action",primary);b->setCursor(Qt::PointingHandCursor);b->setMinimumHeight(38);
    return b;
}
inline SkyHeader *heading(const QString &title,const QString &detail){
    auto *header=new SkyHeader(92);header->setFixedHeight(92);
    auto *line=new QHBoxLayout(header);line->setContentsMargins(20,10,18,10);
    auto *v=new QVBoxLayout;v->setSpacing(3);v->setAlignment(Qt::AlignVCenter);
    auto *h=caption(title);
    h->setStyleSheet("color:white;font:700 23px 'Segoe UI';");
    auto *desc=caption(detail);
    desc->setStyleSheet("color:#e2f3ff;font:500 13px 'Segoe UI';");
    desc->setToolTip(detail);desc->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    v->addWidget(h);v->addWidget(desc);line->addLayout(v,6);line->addStretch(4);return header;
}
enum RowRole {Name=Qt::UserRole+10,Amount,Description,Status,Extra,Available,Best};
class OfferRow final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem &,const QModelIndex &) const override {return {220,95};}
    void paint(QPainter *p,const QStyleOptionViewItem &option,const QModelIndex &index) const override {
        p->save();p->setRenderHint(QPainter::Antialiasing);
        const bool selected=option.state & QStyle::State_Selected;
        const bool hover=option.state & QStyle::State_MouseOver;
        const bool dark=AppTheme::dark();
        const QColor accent=dark?"#87baff":"#1857cc", muted=dark?"#aec3de":"#506786",ink=dark?"#e6f0ff":"#102c51";
        const QColor bg=selected?(dark?"#193860":"#eaf2ff"):hover?(dark?"#1d304a":"#f9fbff"):(dark?"#18283e":"#ffffff");
        const QColor status=index.data(Available).toBool()?(dark?"#67dfbb":"#057357"):(dark?"#ffc774":"#995021");
        const QRectF card=QRectF(option.rect).adjusted(1,1,-3,-6);
        p->setPen(QPen(selected?accent:QColor(dark?"#324b68":"#d8e3f2"),selected?1.6:1));
        p->setBrush(bg);p->drawRoundedRect(card,11,11);
        p->translate(card.topLeft());const qreal w=card.width();
        auto draw=[&](QRectF r,QString s,QColor col,int size,int weight,Qt::Alignment align=Qt::AlignLeft){
            QFont f("Segoe UI");f.setPixelSize(size);f.setWeight(QFont::Weight(weight));p->setFont(f);p->setPen(col);
            p->drawText(r,align|Qt::AlignVCenter,p->fontMetrics().elidedText(s,Qt::ElideRight,int(r.width())));
        };
        const bool best=index.data(Best).toBool();
        p->setBrush(best?QColor("#1960dc"):QColor(dark?"#2a405e":"#edf3fb"));p->setPen(Qt::NoPen);
        p->drawRoundedRect(QRectF(13,11,24,22),6,6);
        draw({13,11,24,22},QString::number(index.row()+1),best?QColor(Qt::white):muted,11,QFont::Bold,Qt::AlignCenter);
        draw({45,9,w-185,25},index.data(Name).toString(),ink,14,QFont::Bold);
        draw({w-142,9,128,25},index.data(Amount).toString(),selected?accent:ink,14,QFont::DemiBold,Qt::AlignRight);
        draw({14,34,w-28,24},index.data(Description).toString(),ink,13,QFont::Medium);
        p->setPen(Qt::NoPen);p->setBrush(status);p->drawEllipse(QPointF(18,70),3.3,3.3);
        draw({27,58,113,23},index.data(Status).toString(),status,12,QFont::DemiBold);
        draw({138,58,w-152,23},index.data(Extra).toString(),best?accent:muted,12,QFont::DemiBold,Qt::AlignRight);
        p->restore();
    }
};
inline QListWidget *choices(const QString &name){
    auto *list=new QListWidget;list->setObjectName(name);list->setItemDelegate(new OfferRow(list));
    list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    list->setMouseTracking(true);list->setCursor(Qt::PointingHandCursor);list->setMinimumWidth(300);
    return list;
}
inline QListWidgetItem *append(QListWidget *list,const QString &name,const QString &amount,const QString &description,
                               const QString &status,const QString &extra,bool available,bool best=false){
    auto *item=new QListWidgetItem(list);
    const auto text=name+" · "+amount+"\n"+description+"\n"+status+" · "+extra;
    item->setText(text);item->setToolTip(text);
    item->setData(Name,name);item->setData(Amount,amount);item->setData(Description,description);
    item->setData(Status,status);item->setData(Extra,extra);item->setData(Available,available);item->setData(Best,best);
    return item;
}
inline QString body(const QString &html){
    return QString("<div style='color:%1;font:13px \"Segoe UI\";'>").arg(AppTheme::dark()?"#e2eefe":"#193454")+html+"</div>";
}
inline QString section(const QString &name,const QString &value){
    return QString("<p style='margin-top:14px;margin-bottom:4px;font-size:11px;font-weight:600;color:%1'>").arg(AppTheme::dark()?"#8bbfff":"#1859be")
           +name.toHtmlEscaped().toUpper()+"</p>"+value.toHtmlEscaped().replace("\n","<br>");
}
inline QTextBrowser *reader(){
    auto *box=new QTextBrowser;box->document()->setDocumentMargin(18);
    box->setOpenLinks(false);box->setMinimumWidth(260);box->setMinimumHeight(105);return box;
}
}
