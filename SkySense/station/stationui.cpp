#include "apptheme.h"
#include "stationlabels.h"
#include "connection.h"
#include "localassignment.h"
#include "stationdata.h"
#include "stationlink.h"
#include "stationui.h"

#include <QApplication>
#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QDate>
#include <QDialog>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QKeyEvent>
#include <QLabel>
#include <QLinearGradient>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QInputDialog>
#include <QMouseEvent>
#include <QMap>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QPair>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QSpinBox>
#include <QDateTime>
#include <QStringList>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTime>
#include <QTimer>
#include <cmath>
#include <QtMath>
#include <QVBoxLayout>
#include <QVector>
#include <QUrl>
#include <algorithm>
#include <functional>
#include <utility>

namespace {
QLabel *label(const QString &text, const QString &role = QString()) {
    auto *widget = new QLabel(text);
    if (!role.isEmpty())
        widget->setProperty("role", role);
    return widget;
}

QFrame *card(const QString &role = QStringLiteral("card")) {
    auto *widget = new QFrame;
    widget->setProperty("role", role);
    return widget;
}

QIcon stationIcon(const QString &name, const QColor &color = QColor("#091b40")) {
    QPixmap pixels(48, 48);
    pixels.fill(Qt::transparent);
    QPainter painter(&pixels);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(2, 2);
    painter.setPen(AppTheme::pen(painter, QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin)));
    painter.setBrush(AppTheme::brush(painter, Qt::NoBrush));
    QPainterPath path;
    if (name == "search") {
        painter.drawEllipse(QRectF(3, 3, 13, 13));
        painter.drawLine(15, 15, 22, 22);
    } else if (name == "export") {
        painter.drawLine(12, 2, 12, 15); painter.drawLine(7, 10, 12, 15);
        painter.drawLine(12, 15, 17, 10); painter.drawLine(3, 16, 3, 21);
        painter.drawLine(3, 21, 21, 21); painter.drawLine(21, 21, 21, 16);
    } else if (name == "chart") {
        painter.drawLine(3, 21, 21, 21); painter.drawLine(4, 21, 4, 4);
        painter.drawRoundedRect(QRectF(7, 13, 3, 6), 1, 1);
        painter.drawRoundedRect(QRectF(12, 9, 3, 10), 1, 1);
        painter.drawRoundedRect(QRectF(17, 5, 3, 14), 1, 1);
    } else if (name == "map") {
        painter.drawEllipse(QRectF(5, 2, 14, 14));
        painter.drawEllipse(QRectF(9, 6, 6, 6));
        painter.drawLine(6, 13, 12, 23); painter.drawLine(12, 23, 18, 13);
    } else if (name == "edit") {
        path.moveTo(4, 17); path.lineTo(15, 6); path.lineTo(19, 10);
        path.lineTo(8, 21); path.lineTo(3, 22); path.closeSubpath();
        painter.drawPath(path); painter.drawLine(13, 8, 17, 12);
        painter.drawLine(4, 17, 8, 21); painter.drawLine(3, 22, 8, 21);
    } else if (name == "delete") {
        painter.drawLine(4, 7, 20, 7); painter.drawLine(9, 4, 15, 4);
        painter.drawLine(6, 8, 7, 21); painter.drawLine(18, 8, 17, 21);
        painter.drawLine(7, 21, 17, 21); painter.drawLine(10, 10, 10, 18);
        painter.drawLine(14, 10, 14, 18);
    } else if (name == "plus") {
        painter.drawLine(3, 12, 21, 12); painter.drawLine(12, 3, 12, 21);
    } else if (name == "equipment") {
        for (int y : {3, 14}) {
            painter.drawRoundedRect(QRectF(3, y, 18, 7), 1.5, 1.5);
            painter.drawPoint(7, y + 3);
            painter.drawLine(15, y + 3, 18, y + 3);
        }
    }
    painter.end();
    pixels.setDevicePixelRatio(2);
    return QIcon(pixels);
}

QPushButton *button(const QString &text, bool primary = false) {
    auto *widget = new QPushButton(text);
    widget->setProperty("primary", primary);
    widget->setMinimumHeight(44);
    widget->setCursor(Qt::PointingHandCursor);
    return widget;
}

QPushButton *stationActionButton(const QString &title, const QString &glyph, bool primary = false) {
    auto *widget = button(title, primary);
    widget->setIcon(stationIcon(glyph, primary ? Qt::white : QColor("#091b40")));
    widget->setIconSize(QSize(20, 20));
    return widget;
}

void showMessage(QWidget *parent, QMessageBox::Icon icon, const QString &title,
                 const QString &message, const QString &details = QString()) {
    QMessageBox dialog(icon, title, message, QMessageBox::NoButton, parent);
    if (!details.trimmed().isEmpty())
        dialog.setDetailedText(details.trimmed());
    auto *ok = dialog.addButton(QString::fromUtf8("✓  OK"), QMessageBox::AcceptRole);
    dialog.setDefaultButton(ok);
    dialog.exec();
}


// ---------------------------------------------------------------------------------------------
// Regles de saisie du formulaire Station (aucune modification de la base Oracle ni du CRUD).
// Valeurs stockees sans accents pour rester compatibles avec le jeu de caracteres Oracle.
// ---------------------------------------------------------------------------------------------

// Types de stations meteorologiques rencontres en Tunisie (liste fermee : l'utilisateur choisit).
const QStringList &tunisianStationTypes() {
    static const QStringList types = {
        "Coastal Station", "Mountain Station", "Forest Station", "Plains Station",
        "Valley Station", "Desert Station", "Oasis Station", "Steppe Station",
        "Salt Lake Station", "Island Station", "Agricultural Station", "Urban Station",
        "Airport Station"};
    return types;
}

// Gouvernorats de Tunisie -> villes / delegations principales.
const QVector<QPair<QString, QStringList>> &tunisianLocations() {
    static const QVector<QPair<QString, QStringList>> data = {
        {"Ariana", {"Ariana", "Raoued", "La Soukra", "Ettadhamen", "Mnihla", "Kalaat el-Andalous", "Sidi Thabet"}},
        {"Beja", {"Beja", "Testour", "Medjez el-Bab", "Nefza", "Teboursouk", "Goubellat", "Amdoun", "Thibar"}},
        {"Ben Arous", {"Ben Arous", "Rades", "Hammam Lif", "Megrine", "Ezzahra", "Fouchana", "Mornag", "Mohamedia"}},
        {"Bizerte", {"Bizerte", "Menzel Bourguiba", "Mateur", "Ras Jebel", "Sejnane", "Ghar el-Melh", "Menzel Jemil", "Utique", "Tinja"}},
        {"Gabes", {"Gabes", "Mareth", "El Hamma", "Matmata", "Metouia", "Nouvelle Matmata"}},
        {"Gafsa", {"Gafsa", "Metlaoui", "Redeyef", "Mdhilla", "El Guettar", "Moulares", "Sened"}},
        {"Jendouba", {"Jendouba", "Tabarka", "Ain Draham", "Bou Salem", "Fernana", "Ghardimaou", "Oued Meliz"}},
        {"Kairouan", {"Kairouan", "Haffouz", "Sbikha", "Oueslatia", "Chebika", "Nasrallah", "Bou Hajla"}},
        {"Kasserine", {"Kasserine", "Sbeitla", "Feriana", "Thala", "Sbiba", "Foussana", "Haidra"}},
        {"Kebili", {"Kebili", "Douz", "Souk Lahad", "Faouar", "El Golaa"}},
        {"Le Kef", {"Le Kef", "Dahmani", "Tajerouine", "Sakiet Sidi Youssef", "Nebeur", "Kalaat Senan", "Sers", "Jerissa"}},
        {"Mahdia", {"Mahdia", "Ksour Essef", "Chebba", "El Jem", "Souassi", "Melloulech", "Bou Merdes"}},
        {"Manouba", {"Manouba", "Douar Hicher", "Oued Ellil", "Mornaguia", "Tebourba", "Jedaida", "El Battan"}},
        {"Medenine", {"Medenine", "Houmt Souk", "Midoun", "Zarzis", "Ben Gardane", "Beni Khedache", "Ajim"}},
        {"Monastir", {"Monastir", "Moknine", "Ksar Hellal", "Jemmal", "Ksibet el-Mediouni", "Bekalta", "Teboulba", "Sayada"}},
        {"Nabeul", {"Nabeul", "Hammamet", "Kelibia", "Korba", "Menzel Temime", "Dar Chaabane", "Grombalia", "Soliman", "Beni Khalled", "El Haouaria"}},
        {"Sfax", {"Sfax", "Sakiet Ezzit", "Sakiet Eddaier", "Thyna", "Agareb", "Jebiniana", "El Amra", "Mahres", "Kerkennah"}},
        {"Sidi Bouzid", {"Sidi Bouzid", "Regueb", "Meknassy", "Menzel Bouzaiane", "Bir El Hafey", "Jilma"}},
        {"Siliana", {"Siliana", "Makthar", "Gaafour", "Bou Arada", "Rouhia", "Kesra", "Bargou", "El Krib"}},
        {"Sousse", {"Sousse", "Hammam Sousse", "Msaken", "Kalaa Kebira", "Akouda", "Enfidha", "Kondar", "Sidi Bou Ali", "Hergla"}},
        {"Tataouine", {"Tataouine", "Ghomrassen", "Remada", "Bir Lahmar", "Smar", "Dehiba"}},
        {"Tozeur", {"Tozeur", "Nefta", "Degache", "Tameghza", "Hazoua"}},
        {"Tunis", {"Tunis", "La Marsa", "Carthage", "Le Bardo", "La Goulette", "Sidi Bou Said", "El Menzah", "Le Kram"}},
        {"Zaghouan", {"Zaghouan", "Zriba", "Bir Mcherga", "El Fahs", "Nadhour", "Saouaf"}}};
    return data;
}

// Lettres (accents compris), espaces, apostrophe, point et tiret : jamais de chiffres.
const QRegularExpression &lettersOnlyPattern() {
    static const QRegularExpression pattern(QStringLiteral("^\\p{L}[\\p{L} '.\\-]*$"));
    return pattern;
}

bool isLettersOnly(const QString &text) {
    return lettersOnlyPattern().match(text.trimmed()).hasMatch();
}

// Traduit une erreur Oracle / ODBC brute en message clair pour l'utilisateur.
QString friendlyStationError(const QString &raw, const QString &action) {
    const QString e = raw.toUpper();
    auto has = [&e](const char *needle) { return e.contains(QLatin1String(needle)); };

    if (has("ORA-00001") || has("UNIQUE CONSTRAINT") || has("PK_STATION"))
        return QString::fromUtf8("Vous avez inséré le même identifiant : une station portant cet identifiant "
                                 "existe déjà dans la base.\n\nRouvrez le formulaire d'ajout : un nouvel "
                                 "identifiant sera généré automatiquement.");
    if (has("ORA-02292") || has("CHILD RECORD FOUND") || has("FK_GERER_STATION") || has("(GERER)"))
        return QString::fromUtf8("Impossible de %1 cette station : elle est encore gérée par un ou plusieurs "
                                 "membres du personnel.\n\nSupprimez d'abord ces affectations, puis "
                                 "recommencez.").arg(action);
    if (has("ORA-02291") || has("PARENT KEY NOT FOUND"))
        return QString::fromUtf8("La station référencée n'existe pas (ou plus) dans la base. "
                                 "Actualisez la liste puis recommencez.");
    if (has("ORA-12899") || has("VALUE TOO LARGE"))
        return QString::fromUtf8("Une des valeurs saisies est trop longue pour la base de données. "
                                 "Raccourcissez le texte (nom, ville ou région) puis recommencez.");
    if ((has("ORA-01400") || has("ORA-01407")) && has("ID_STATION"))
        return QString::fromUtf8("L'identifiant automatique n'est pas encore configuré dans la base de données.\n\n"
                                 "Exécutez une fois le script database/ajout_id_auto_station.sql "
                                 "(connecté en tant que SKYSENSE), puis recommencez.");
    if (has("ORA-04098") || has("ORA-04052") || has("SEQ_STATION") || has("TRG_STATION_ID"))
        return QString::fromUtf8("L'identifiant automatique de la base est mal configuré. Réexécutez le "
                                 "script database/ajout_id_auto_station.sql (connecté en tant que SKYSENSE).");
    if (has("ORA-01400") || has("ORA-01407") || has("CANNOT INSERT NULL") || has("CANNOT UPDATE"))
        return QString::fromUtf8("Un champ obligatoire est vide. Vérifiez l'identifiant et le nom de la station.");
    if (has("ORA-02290") || has("CHECK CONSTRAINT"))
        return QString::fromUtf8("Une valeur saisie ne respecte pas les règles de la base de données. "
                                 "Vérifiez les champs du formulaire.");
    if (has("ORA-01722") || has("ORA-01858") || has("INVALID NUMBER"))
        return QString::fromUtf8("Une valeur saisie n'a pas le bon format. Vérifiez les champs du formulaire.");
    if (has("ORA-00054") || has("ORA-00060") || has("RESOURCE BUSY") || has("DEADLOCK"))
        return QString::fromUtf8("Cette station est en cours d'utilisation par un autre utilisateur. "
                                 "Patientez quelques instants puis recommencez.");
    if (has("ORA-01031") || has("INSUFFICIENT PRIVILEGES"))
        return QString::fromUtf8("Vous n'avez pas les droits nécessaires pour effectuer cette opération "
                                 "sur la table STATION.");
    if (has("ORA-00942") || has("TABLE OR VIEW DOES NOT EXIST"))
        return QString::fromUtf8("La table STATION est introuvable ou inaccessible. Vérifiez le schéma et les droits Oracle; "
                                 "l'application ne crée ni ne modifie les tables.");
    if (has("ORA-01017") || has("ORA-12154") || has("ORA-12541") || has("ORA-12514") || has("ORA-03113") ||
        has("ORA-03114") || has("ORA-03135") || has("NOT CONNECTED") || has("ODBC") || has("CONNECTION"))
        return QString::fromUtf8("Connexion à la base de données impossible ou interrompue. Vérifiez que le "
                                 "serveur de la base est démarré et que la source ODBC SKYSENSE est correcte, "
                                 "puis recommencez.");
    if (has("NOT FOUND IN THE DATABASE"))
        return QString::fromUtf8("Cette station n'existe plus dans la base (elle a peut-être été supprimée "
                                 "par un autre utilisateur). Actualisez la liste.");
    return QString::fromUtf8("Une erreur inattendue est survenue pendant l'opération. "
                             "Consultez les détails techniques ci-dessous.");
}

QLineEdit *searchBox(const QString &hint) {
    auto *widget = new QLineEdit;
    widget->setPlaceholderText(hint);
    widget->addAction(stationIcon("search", QColor("#5d77ad")), QLineEdit::LeadingPosition);
    widget->setMinimumHeight(44);
    return widget;
}

QComboBox *filter(const QString &defaultText, const QStringList &options = {}) {
    auto *widget = new QComboBox;
    widget->addItem(defaultText, QString());
    for (const QString &option : options)
        widget->addItem(option, option);
    widget->setMinimumHeight(44);
    return widget;
}

class Bar final : public QWidget {
    int value;
    QColor color;
public:
    Bar(int percentage, QColor fill = QColor("#00bd70")) : value(percentage), color(fill) {
        setMinimumWidth(48);
        setFixedHeight(9);
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(AppTheme::pen(painter, Qt::NoPen));
        painter.setBrush(AppTheme::brush(painter, QColor("#e0e7f0")));
        painter.drawRoundedRect(rect(), 5, 5);
        painter.setBrush(AppTheme::brush(painter, color));
        painter.drawRoundedRect(QRect(0, 0, width() * value / 100, height()), 5, 5);
    }
};

class StationBarChart final : public QWidget {
    QStringList labels;
    QVector<int> values;
    QVector<QColor> colors;
    int scaleMaximum;
    QString suffix;

public:
    StationBarChart(QStringList categoryLabels, QVector<int> categoryValues, int maximum,
                    QString valueSuffix, QVector<QColor> barColors)
        : labels(std::move(categoryLabels)), values(std::move(categoryValues)),
          colors(std::move(barColors)), scaleMaximum(qMax(1, maximum)),
          suffix(std::move(valueSuffix)) {
        setMinimumHeight(235);
        setMinimumWidth(210);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setAttribute(Qt::WA_TranslucentBackground);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setRenderHint(QPainter::TextAntialiasing);

        const qreal left = 36;
        const qreal right = width() - 12;
        const qreal top = 18;
        const qreal bottom = height() - 62;
        const qreal plotHeight = bottom - top;
        const qreal plotWidth = right - left;
        if (plotHeight <= 0 || plotWidth <= 0)
            return;

        QFont axisFont = painter.font();
        axisFont.setPointSize(8);
        painter.setFont(axisFont);
        const int tickSteps = qMin(4, scaleMaximum);
        for (int tick = 0; tick <= tickSteps; ++tick) {
            const int value = qRound(scaleMaximum * double(tick) / tickSteps);
            const qreal y = bottom - plotHeight * tick / tickSteps;
            painter.setPen(AppTheme::pen(painter, QPen(QColor("#e2eaf4"), 1)));
            painter.drawLine(QPointF(left, y), QPointF(right, y));
            painter.setPen(AppTheme::pen(painter, QColor("#63779b")));
            painter.drawText(QRectF(0, y - 8, left - 6, 16), Qt::AlignRight | Qt::AlignVCenter,
                             QString::number(value) + suffix);
        }

        if (labels.isEmpty()) {
            painter.setPen(AppTheme::pen(painter, QColor("#63779b")));
            painter.drawText(rect(), Qt::AlignCenter, "No matching equipment");
            return;
        }

        const qreal slotWidth = plotWidth / labels.size();
        const qreal barWidth = qMin(42.0, slotWidth * 0.58);
        QFont valueFont = painter.font();
        valueFont.setBold(true);
        painter.setFont(valueFont);
        for (int index = 0; index < labels.size(); ++index) {
            const int value = qBound(0, values.value(index), scaleMaximum);
            const qreal barHeight = plotHeight * value / scaleMaximum;
            const qreal centerX = left + slotWidth * (index + 0.5);
            const QRectF barRect(centerX - barWidth / 2, bottom - barHeight,
                                 barWidth, barHeight);
            const QColor color = colors.value(index, QColor("#087cff"));
            painter.setPen(AppTheme::pen(painter, Qt::NoPen));
            painter.setBrush(AppTheme::brush(painter, color));
            if (barHeight > 0)
                painter.drawRoundedRect(barRect, 4, 4);

            painter.setPen(AppTheme::pen(painter, QColor("#26365e")));
            const QString valueText = QString::number(values.value(index)) + suffix;
            painter.drawText(QRectF(centerX - slotWidth / 2, qMax(top, bottom - barHeight - 22),
                                    slotWidth, 18), Qt::AlignCenter, valueText);

            QFont labelFont = painter.font();
            labelFont.setBold(false);
            labelFont.setPointSize(8);
            painter.setFont(labelFont);
            painter.setPen(AppTheme::pen(painter, QColor("#52688e")));
            painter.drawText(QRectF(left + slotWidth * index, bottom + 7,
                                    slotWidth, height() - bottom - 8),
                             Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, labels[index]);
            painter.setFont(valueFont);
        }
    }
};

class RegionalStationAvailabilityChart final : public QWidget {
    QStringList labels;
    QStringList equipmentCounts;
    QVector<int> availableValues;
    QVector<int> unavailableValues;

public:
    RegionalStationAvailabilityChart(QStringList regionLabels, QVector<int> available,
                                     QVector<int> unavailable, QStringList counts)
        : labels(std::move(regionLabels)), equipmentCounts(std::move(counts)),
          availableValues(std::move(available)),
          unavailableValues(std::move(unavailable)) {
        setMinimumHeight(240);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        setAttribute(Qt::WA_TranslucentBackground);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setRenderHint(QPainter::TextAntialiasing);

        const qreal left = 38;
        const qreal right = width() - 12;
        const qreal top = 52;
        const qreal bottom = height() - 72;
        const qreal plotHeight = bottom - top;
        const qreal plotWidth = right - left;
        if (plotHeight <= 0 || plotWidth <= 0)
            return;

        const QColor availableColor("#00bd70");
        const QColor unavailableColor("#fa354b");
        QFont legendFont = painter.font();
        legendFont.setPointSize(8);
        painter.setFont(legendFont);
        painter.setPen(AppTheme::pen(painter, Qt::NoPen));
        painter.setBrush(AppTheme::brush(painter, availableColor));
        painter.drawRoundedRect(QRectF(left, 13, 11, 11), 2, 2);
        painter.setPen(AppTheme::pen(painter, QColor("#52688e")));
        painter.drawText(QRectF(left + 16, 9, 84, 19), Qt::AlignLeft | Qt::AlignVCenter,
                         QString::fromUtf8("Disponible"));
        painter.setPen(AppTheme::pen(painter, Qt::NoPen));
        painter.setBrush(AppTheme::brush(painter, unavailableColor));
        painter.drawRoundedRect(QRectF(left + 112, 13, 11, 11), 2, 2);
        painter.setPen(AppTheme::pen(painter, QColor("#52688e")));
        painter.drawText(QRectF(left + 128, 9, 125, 19), Qt::AlignLeft | Qt::AlignVCenter,
                         QString::fromUtf8("Non disponible"));

        QFont axisFont = painter.font();
        axisFont.setPointSize(8);
        painter.setFont(axisFont);
        for (int tick = 0; tick <= 4; ++tick) {
            const int value = tick * 25;
            const qreal y = bottom - plotHeight * value / 100.0;
            painter.setPen(AppTheme::pen(painter, QPen(QColor("#e2eaf4"), 1)));
            painter.drawLine(QPointF(left, y), QPointF(right, y));
            painter.setPen(AppTheme::pen(painter, QColor("#63779b")));
            painter.drawText(QRectF(0, y - 8, left - 6, 16), Qt::AlignRight | Qt::AlignVCenter,
                             QString::number(value) + "%");
        }

        if (labels.isEmpty()) {
            painter.setPen(AppTheme::pen(painter, QColor("#63779b")));
            painter.drawText(rect(), Qt::AlignCenter, "No equipment data for these regions");
            return;
        }

        const qreal slotWidth = plotWidth / labels.size();
        const qreal barWidth = qMin(23.0, slotWidth * 0.28);
        QFont valueFont = painter.font();
        valueFont.setBold(true);
        valueFont.setPointSize(8);
        painter.setFont(valueFont);
        for (int index = 0; index < labels.size(); ++index) {
            const int values[] = {availableValues.value(index), unavailableValues.value(index)};
            const QColor colors[] = {availableColor, unavailableColor};
            for (int series = 0; series < 2; ++series) {
                const int value = qBound(0, values[series], 100);
                const qreal barHeight = plotHeight * value / 100.0;
                const qreal centerX = left + slotWidth * (index + 0.5) +
                                      (series == 0 ? -barWidth / 2 - 2 : barWidth / 2 + 2);
                const QRectF barRect(centerX - barWidth / 2, bottom - barHeight,
                                     barWidth, barHeight);
                painter.setPen(AppTheme::pen(painter, Qt::NoPen));
                painter.setBrush(AppTheme::brush(painter, colors[series]));
                if (barHeight > 0)
                    painter.drawRoundedRect(barRect, 4, 4);
                painter.setPen(AppTheme::pen(painter, QColor("#26365e")));
                painter.drawText(QRectF(centerX - slotWidth / 2, qMax(top, bottom - barHeight - 19),
                                        slotWidth, 17), Qt::AlignCenter,
                                 QString::number(value) + "%");
            }

            QFont labelFont = painter.font();
            labelFont.setBold(false);
            labelFont.setPointSize(8);
            painter.setFont(labelFont);
            painter.setPen(AppTheme::pen(painter, QColor("#52688e")));
            const QRectF regionRect(left + slotWidth * index, bottom + 4, slotWidth, 34);
            painter.drawText(regionRect, Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap,
                             labels[index]);
            QFont countFont = painter.font();
            countFont.setPointSize(7);
            painter.setFont(countFont);
            painter.drawText(QRectF(left + slotWidth * index, bottom + 39,
                                    slotWidth, 18), Qt::AlignHCenter | Qt::AlignVCenter,
                             equipmentCounts.value(index));
            painter.setFont(valueFont);
        }
    }
};

class StationMetricGlyph final : public QWidget {
    QString name;
    QColor color;
    qreal pulseLevel = 1.0;
public:
    StationMetricGlyph(const QString &icon, const QColor &accent) : name(icon), color(accent) {
        setFixedSize(48, 48);
    }
    void setPulseLevel(qreal level) { pulseLevel = level; update(); }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        QColor background = color;
        background.setAlpha(name == "wifi" || name == "offline" ? qRound(22 + 65 * pulseLevel) : 22);
        painter.setPen(AppTheme::pen(painter, Qt::NoPen));
        painter.setBrush(AppTheme::brush(painter, background));
        painter.drawEllipse(rect());
        painter.save();
        painter.setOpacity(name == "wifi" || name == "offline" ? 0.55 + 0.45 * pulseLevel : 1.0);
        painter.translate(12, 12);
        painter.setPen(AppTheme::pen(painter, QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin)));
        painter.setBrush(AppTheme::brush(painter, Qt::NoBrush));
        if (name == "wifi" || name == "offline") {
            painter.drawArc(QRectF(0, 4, 24, 20), 35 * 16, 110 * 16);
            painter.drawArc(QRectF(5, 9, 14, 12), 35 * 16, 110 * 16);
            painter.drawEllipse(QPointF(12, 20), 1, 1);
            if (name == "offline") painter.drawLine(2, 2, 22, 22);
        } else if (name == "equipment") {
            for (int y : {4, 14}) {
                painter.drawRoundedRect(QRectF(3, y, 18, 6), 1, 1);
                painter.drawPoint(6, y + 3);
                painter.drawLine(16, y + 3, 18, y + 3);
            }
        } else {
            painter.drawEllipse(QRectF(3, 3, 18, 18));
            painter.drawArc(QRectF(7, 7, 10, 10), 0, 180 * 16);
            painter.drawLine(12, 12, 17, 7);
        }
        painter.restore();
    }
};

class StationMiniBars final : public QWidget {
    QColor color;
public:
    explicit StationMiniBars(const QColor &accent) : color(accent) { setFixedSize(30, 42); }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        color.setAlpha(65);
        painter.setPen(AppTheme::pen(painter, Qt::NoPen));
        painter.setBrush(AppTheme::brush(painter, color));
        for (int i = 0; i < 4; ++i)
            painter.drawRoundedRect(QRectF(i * width() / 4.0, 32 - i * 9,
                                           qMin(4.0, width() / 6.0), 10 + i * 9), 2, 2);
    }
};

QWidget *metricCard(const QString &title, const QString &value, const QString &tail,
                    const QString &trend, const QString &tone, const QString &glyph,
                    const QString &valueObjectName, bool compact = false) {
    auto *frame = card("metric");
    frame->setProperty("tone", tone);
    auto *horizontal = new QHBoxLayout(frame);
    // Mode compact (fenêtre Statistics) : marges réduites et pas de mini-barres,
    // pour que les 5 cartes tiennent sur une ligne sans couper le texte.
    if (compact)
        horizontal->setContentsMargins(12, 12, 10, 12);
    else
        horizontal->setContentsMargins(14, 16, 12, 14);
    horizontal->setSpacing(compact ? 10 : 12);
    const QColor accent = tone == "green" ? QColor("#00b863") :
                          tone == "red" ? QColor("#ff3859") :
                          tone == "purple" ? QColor("#7948ff") : QColor("#0785ff");
    horizontal->addWidget(new StationMetricGlyph(glyph, accent), 0, Qt::AlignTop);

    auto *vertical = new QVBoxLayout;
    vertical->setSpacing(4);
    auto *titleLabel = label(title, "metricTitle");
    vertical->addWidget(titleLabel);
    auto *numberLine = new QHBoxLayout;
    numberLine->setSpacing(6);
    auto *number = label(value, "number");
    number->setObjectName(valueObjectName);
    numberLine->addWidget(number, 0, Qt::AlignBottom);
    auto *tailLabel = label(tail, "muted");
    numberLine->addWidget(tailLabel, 1, Qt::AlignBottom);
    vertical->addLayout(numberLine);
    auto *trendLabel = label(trend, "trend");
    trendLabel->setProperty("tone", tone);
    vertical->addWidget(trendLabel);
    if (compact) {
        // Le texte passe à la ligne au lieu d'être coupé si la carte est étroite.
        titleLabel->setWordWrap(true);
        tailLabel->setWordWrap(true);
        trendLabel->setWordWrap(true);
    }
    horizontal->addLayout(vertical, 1);
    if (!compact)
        horizontal->addWidget(new StationMiniBars(accent), 0, Qt::AlignVCenter);
    frame->setMinimumHeight(118);
    return frame;
}

QWidget *regional() {
    auto *frame = card();
    frame->setFixedHeight(150);
    auto *vertical = new QVBoxLayout(frame);
    vertical->setContentsMargins(9, 7, 9, 7);
    vertical->setSpacing(5);
    auto *heading = new QHBoxLayout;
    heading->addWidget(label(QString::fromUtf8("◉  Network Availability by Region"), "blockTitle"), 1);
    auto *periodLabel = label("Last 7 Days", "regionCount");
    periodLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    heading->addWidget(periodLabel);
    vertical->addLayout(heading);

    auto *row = new QHBoxLayout;
    row->setSpacing(7);
    auto *summary=label("Availability is calculated from the station records.","regionCount");
    summary->setWordWrap(true);
    row->addWidget(summary,1);
    vertical->addLayout(row);
    return frame;
}

using Station = StationRecord;

class StationPage final : public QWidget {
public:
    StationPage() {
        loadInitialStations();
        auto *liveStatus=new QTimer(this);
        QObject::connect(liveStatus,&QTimer::timeout,this,[this] {
            if(!oracleMode || !isVisible() || QApplication::activeModalWidget()) return;
            QVector<Station> latest;
            QString error;
            if(!stationModel.afficher(&latest,&error)) return;
            bool changed=latest.size()!=stations.size();
            for(int i=0;!changed && i<latest.size();++i) {
                const auto &a=stations.at(i), &b=latest.at(i);
                changed=a.id!=b.id || a.availability!=b.availability || a.equipment!=b.equipment ||
                        a.status!=b.status || a.name!=b.name || a.type!=b.type || a.cityRegion!=b.cityRegion;
            }
            if(changed) {
                stations=latest;
                refreshFilterOptions();
                refreshTable();
            }
        });
        liveStatus->start(1000);
        auto *linkWatch=new QTimer(this);
        connect(linkWatch,&QTimer::timeout,this,[this] {
            if(oracleMode && isVisible() && displayedOnlineId!=StationLink::onlineId())
                refreshTable();
        });
        linkWatch->start(150);

        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(0, 0, 0, 0);
        outer->setSpacing(0);

        auto *topBar = card("topbar");
        auto *topLayout = new QHBoxLayout(topBar);
        topLayout->setContentsMargins(28, 12, 24, 12);
        globalSearch = searchBox("Search for a station, city, or region…");
        globalSearch->setObjectName("globalStationSearch");
        globalSearch->setMaximumWidth(780);
        topLayout->addWidget(globalSearch, 1);
        topLayout->addStretch();
        QString date = QLocale(QLocale::English, QLocale::UnitedStates).toString(QDate::currentDate(), "ddd, MMM d, yyyy");
        if (!date.isEmpty())
            date[0] = date[0].toUpper();
        auto *calendarIcon = label(QString::fromUtf8("▦"), "dateIcon");
        calendarIcon->setFixedWidth(28);
        topLayout->addWidget(calendarIcon);
        auto *dateBadge = card("dateBadge");
        dateBadge->setFixedWidth(235);
        auto *dateLayout = new QHBoxLayout(dateBadge);
        dateLayout->setContentsMargins(14, 0, 14, 0);
        dateLayout->addWidget(label(date, "topText"));
        topLayout->addWidget(dateBadge);
        topLayout->addSpacing(12);
        QPixmap avatarImage(46, 46);
        avatarImage.fill(Qt::transparent);
        {
            QPainter painter(&avatarImage);
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(AppTheme::pen(painter, Qt::NoPen));
            painter.setBrush(AppTheme::brush(painter, QColor("#edf2fb")));
            painter.drawEllipse(0, 0, 45, 45);
            painter.setBrush(AppTheme::brush(painter, Qt::NoBrush));
            painter.setPen(AppTheme::pen(painter, QPen(QColor("#6383ba"), 2)));
            painter.drawEllipse(18, 10, 10, 11);
            painter.drawArc(QRect(11, 24, 25, 20), 20 * 16, 140 * 16);
        }
        auto *avatar = new QLabel;
        avatar->setPixmap(avatarImage);
        avatar->setFixedSize(46, 46);
        topLayout->addWidget(avatar);
        topLayout->addWidget(label("Alex Martin\nOperations Manager", "user"));
        topBar->hide();
        outer->addWidget(topBar);

        scrollArea = new QScrollArea;
        scrollArea->setWidgetResizable(true);
        scrollArea->setFrameShape(QFrame::NoFrame);
        scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        outer->addWidget(scrollArea, 1);

        auto *content = new QWidget;
        auto *body = new QVBoxLayout(content);
        body->setContentsMargins(24, 14, 24, 22);
        body->setSpacing(12);

        auto *heading = new QHBoxLayout;
        auto *copy = new QVBoxLayout;
        copy->setSpacing(0);
        copy->addWidget(label("Stations", "pageTitle"));
        auto *subtitle = label("Track station availability, location, and network performance.", "subtitle");
        subtitle->setWordWrap(true);
        copy->addWidget(subtitle);
        heading->addLayout(copy, 1);

        auto *actions = new QHBoxLayout;
        databaseStatus = label(QString(), "stationDbStatus");
        databaseStatus->setObjectName("stationDbStatus");
        databaseStatus->setMinimumHeight(30);
        actions->addWidget(databaseStatus);
        actions->addStretch();
        addStationButton = stationActionButton("Add Station", "plus", true);
        editStationButton = stationActionButton("Edit", "edit");
        deleteStationButton = stationActionButton("Delete", "delete");
        auto *statisticsButton = stationActionButton("Statistics", "chart");
        auto *exportButton = stationActionButton("B3 Export PDF", "export");
        auto *decisionButton = stationActionButton("I1 Decision", "chart");
        auto *equipmentStateButton = stationActionButton(QString::fromUtf8("État d'équipement"), "equipment");
        auto *localAssignmentButton = stationActionButton(QString::fromUtf8("Affectations fichier"), "equipment");
        localAssignmentButton->setToolTip(QString::fromUtf8(
            "Gérer les affectations station-équipement dans un fichier local, sans écriture dans la base de données."));
        actions->addWidget(exportButton);
        actions->addWidget(decisionButton);
        actions->addWidget(equipmentStateButton);
        actions->addWidget(localAssignmentButton);
        actions->addWidget(statisticsButton);
        actions->addWidget(editStationButton);
        actions->addWidget(deleteStationButton);
        actions->addWidget(addStationButton);
        heading->addLayout(actions);
        body->addLayout(heading);
        updateDatabaseStatus();

        auto *metrics = new QHBoxLayout;
        metrics->setSpacing(10);
        metrics->addWidget(metricCard("Total Stations", "0", "in total", "In this list", "blue", "equipment", "totalValue"), 1);
        auto *onlineMetric=metricCard("Online Stations", "0", "active", "Current status", "green", "wifi", "onlineValue");
        auto *offlineMetric=metricCard("Offline Stations", "0", "to check", "Needs attention", "red", "offline", "offlineValue");
        metrics->addWidget(onlineMetric, 1);
        metrics->addWidget(offlineMetric, 1);
        for (QWidget *metric : {onlineMetric, offlineMetric})
            pulseGlyphs.append(static_cast<StationMetricGlyph *>(metric->layout()->itemAt(0)->widget()));
        metrics->addWidget(metricCard("Average Availability", "0%", "of the network", "Based on listed stations", "purple", "gauge", "availabilityValue"), 1);
        body->addLayout(metrics);

        auto *filters = new QHBoxLayout;
        filters->setSpacing(10);
        tableSearch = searchBox("Search by name, city, or region…");
        regionFilter = filter("All Regions");
        statusFilter = filter("All Statuses", oracleMode ? QStringList{"Online","Offline"} : QStringList{"Online","Maintenance","Offline"});
        typeFilter = filter("All Station Types");
        sortFilter = new QComboBox;
        sortFilter->addItem("Sort by: Name", "name");
        sortFilter->addItem("Sort by: Availability", "availability");
        sortFilter->addItem("Sort by: Region", "region");
        sortFilter->addItem("Sort by: Status", "status");
        for (QComboBox *combo : {regionFilter, statusFilter, typeFilter, sortFilter})
            combo->setMinimumHeight(44);
        tableSearch->setMinimumWidth(175);
        regionFilter->setMinimumWidth(95);
        statusFilter->setMinimumWidth(100);
        typeFilter->setMinimumWidth(125);
        sortFilter->setMinimumWidth(140);
        filters->addWidget(tableSearch, 3);
        filters->addWidget(regionFilter, 1);
        filters->addWidget(statusFilter, 1);
        filters->addWidget(typeFilter, 1);
        filters->addWidget(sortFilter, 1);
        body->addLayout(filters);

        table = new QTableWidget(0, 7);
        table->setObjectName("stationsTable");
        table->setHorizontalHeaderLabels({"ID", "Station", "City / Region", "Equipment", "Availability", "Status", "Last Update"});
        if(oracleMode) table->horizontalHeaderItem(5)->setText("Connexion");
        table->verticalHeader()->hide();
        table->setColumnHidden(0, true); // colonne ID masquee a l'affichage (l'ID reste dans la base)
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->horizontalHeader()->setFixedHeight(40);
        table->verticalHeader()->setDefaultSectionSize(48);
        table->setIconSize(QSize(30, 20));
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        table->setShowGrid(false);
        table->setAlternatingRowColors(false);
        table->setMinimumHeight(40 + 8 * 48 + 4);
        body->addWidget(table);

        auto *situationCard=card();
        situationCard->setObjectName("stationSituationCard");
        situationCard->setMinimumHeight(76);
        auto *situationLayout=new QHBoxLayout(situationCard);
        situationLayout->setContentsMargins(16,10,16,10);
        situationLayout->setSpacing(12);
        stationSituation=label("Station situation: select a row to inspect its available status, location, availability and last update.","subtitle");
        stationSituation->setObjectName("stationSituationSummary");
        stationSituation->setWordWrap(true);
        situationLayout->addWidget(stationSituation,1);
        auto *freshnessSettings=new QVBoxLayout;
        freshnessSettings->setSpacing(2);
        freshnessSettings->addWidget(label("Flag updates older than (days)","tiny"));
        staleDays=new QSpinBox;
        staleDays->setObjectName("stationStaleThresholdDays");
        staleDays->setRange(1,3650);
        staleDays->setValue(30);
        staleDays->setSuffix(" days");
        staleDays->setToolTip("Adjust this value to change the visual alert threshold.");
        freshnessSettings->addWidget(staleDays);
        situationLayout->addLayout(freshnessSettings);
        body->addWidget(situationCard);

        body->addWidget(regional());
        scrollArea->setWidget(content);

        refreshFilterOptions();
        QObject::connect(globalSearch, &QLineEdit::textChanged, this, [this] { refreshTable(); });
        QObject::connect(tableSearch, &QLineEdit::textChanged, this, [this] { refreshTable(); });
        QObject::connect(regionFilter, &QComboBox::currentTextChanged, this, [this] { refreshTable(); });
        QObject::connect(statusFilter, &QComboBox::currentTextChanged, this, [this] { refreshTable(); });
        QObject::connect(typeFilter, &QComboBox::currentTextChanged, this, [this] { refreshTable(); });
        QObject::connect(sortFilter, &QComboBox::currentTextChanged, this, [this] { refreshTable(); });
        QObject::connect(staleDays,qOverload<int>(&QSpinBox::valueChanged),this,[this](int){ refreshTable(); });
        QObject::connect(table,&QTableWidget::itemSelectionChanged,this,[this]{ updateSituation(); });
        QObject::connect(addStationButton, &QPushButton::clicked, this, [this] { addStation(); });
        QObject::connect(editStationButton, &QPushButton::clicked, this, [this] { editStation(); });
        QObject::connect(deleteStationButton, &QPushButton::clicked, this, [this] { deleteStation(); });
        QObject::connect(statisticsButton, &QPushButton::clicked, this, [this] { showStatistics(); });
        QObject::connect(exportButton, &QPushButton::clicked, this, [this] { exportPdf(); });
        QObject::connect(decisionButton, &QPushButton::clicked, this, [this] { showDecision(); });
        QObject::connect(equipmentStateButton, &QPushButton::clicked, this, [this] { showEquipmentState(); });
        QObject::connect(localAssignmentButton, &QPushButton::clicked, this, [this] { showLocalAssignments(); });
        refreshTable();
        QObject::connect(AppTheme::instance(), &AppTheme::changed, this, [this](bool) { refreshTable(); });
        auto *pulseTimer=new QTimer(this);
        pulseTimer->setInterval(75);
        QObject::connect(pulseTimer,&QTimer::timeout,this,[this,phase=0.0]() mutable {
            if(!isVisible()) return;
            phase+=0.17;
            const qreal level=(1.0+std::sin(phase))*0.5;
            for(const auto &glyph:pulseGlyphs)
                if(glyph) glyph->setPulseLevel(level);
            for(const auto &entry:pulseStatuses) {
                if(!entry.first) continue;
                const bool offline=entry.second=="Offline", maintenance=entry.second=="Maintenance";
                const QColor base(offline?"#fee2e2":maintenance?"#fef3c7":"#dcfce7");
                const QColor accent(offline?"#ef4444":maintenance?"#d97706":"#16a34a");
                const qreal mix=0.02+0.10*level;
                const QColor fill(qRound(base.red()*(1-mix)+accent.red()*mix),
                                  qRound(base.green()*(1-mix)+accent.green()*mix),
                                  qRound(base.blue()*(1-mix)+accent.blue()*mix));
                entry.first->setStyleSheet(QString("background:%1;color:%2;border-radius:14px;font-size:13px;border:2px solid %3;")
                                           .arg(fill.name(),accent.name(),base.name()));
            }
        });
        pulseTimer->start();
    }

    void showStations() {
        scrollArea->verticalScrollBar()->setValue(0);
    }

    void showStatistics() {
        struct RegionSummary {
            int equipmentCount = 0;
            int available = 0;
            int unavailable = 0;
            QSet<QString> counted; // un equipement n'est compte qu'une fois par region
        };

        int online = 0;
        int maintenance = 0;
        int offline = 0;
        int totalEquipment = 0;
        int totalAvailability = 0;
        QMap<QString, RegionSummary> regions;
        QMap<QString, QString> visibleStationRegions;
        for (int stationIndex : visibleStationIndices) {
            const Station &station = displayedStations[stationIndex];
            if (station.status == "Online")
                ++online;
            else if (station.status == "Maintenance")
                ++maintenance;
            else if (station.status == "Offline")
                ++offline;
            totalEquipment += station.equipment;
            totalAvailability += station.availability;

            const QString stationArea = stationRegion(station);
            const QString region = stationArea.isEmpty() ? QStringLiteral("Unspecified") : stationArea;
            visibleStationRegions.insert(station.id.toCaseFolded(), region);
            if (!regions.contains(region))
                regions.insert(region, RegionSummary{});
        }

        QVector<EquipmentStateRecord> equipmentItems;
        QString equipmentLoadError;
        const bool equipmentLoaded = loadEquipmentItems(&equipmentItems, &equipmentLoadError);
        if (equipmentLoaded) {
            // Le lien station-equipement passe par GERER -> PERSONNEL -> EQUIPEMENT : un meme
            // equipement peut donc apparaitre sous plusieurs stations. On le compte une seule fois
            // dans la carte "Equipment" et une seule fois par region.
            QSet<QString> distinctEquipment;
            for (const EquipmentStateRecord &equipment : equipmentItems) {
                const auto regionIt = visibleStationRegions.constFind(equipment.stationId.toCaseFolded());
                if (regionIt == visibleStationRegions.cend())
                    continue;
                const QString equipmentKey = equipment.equipmentId.toCaseFolded();
                distinctEquipment.insert(equipmentKey);
                RegionSummary &summary = regions[regionIt.value()];
                if (summary.counted.contains(equipmentKey))
                    continue;
                summary.counted.insert(equipmentKey);
                ++summary.equipmentCount;
                if (equipment.available)
                    ++summary.available;
                else
                    ++summary.unavailable;
            }
            totalEquipment = distinctEquipment.size();
        }

        const int total = visibleStationIndices.size();
        const int averageAvailability = total == 0
                                            ? 0
                                            : qRound(double(totalAvailability) / total);

        QDialog dialog(this);
        dialog.setWindowTitle("Nour's Station - Statistics");
        dialog.resize(1120, 640);
        dialog.setMinimumSize(820, 520);
        auto *layout = new QVBoxLayout(&dialog);
        layout->setContentsMargins(18, 16, 18, 14);
        layout->setSpacing(10);

        layout->addWidget(label("Station Statistics", "pageTitle"));
        layout->addWidget(label(
            QString("Based on the %1 station%2 currently shown after search and filters.")
                .arg(total).arg(total == 1 ? "" : "s"),
            "subtitle"));

        auto *metrics = new QHBoxLayout;
        metrics->setSpacing(8);
        metrics->addWidget(metricCard("Stations", QString::number(total), "shown",
                                      "Current results", "blue", "equipment", "statsTotal", true), 1);
        // Station disponible = Online ; non disponible = Maintenance ou Offline.
        const int stationsUnavailable = maintenance + offline;
        const int pctAvailable = total == 0 ? 0 : qRound(100.0 * online / total);
        const int pctUnavailable = total == 0 ? 0 : 100 - pctAvailable;
        metrics->addWidget(metricCard(QString::fromUtf8("Disponibles"), QString::number(online),
                                      QString("%1 %").arg(pctAvailable),
                                      QString::fromUtf8("Stations Online"), "green", "wifi", "statsOnline", true), 1);
        metrics->addWidget(metricCard(QString::fromUtf8("Non disponibles"), QString::number(stationsUnavailable),
                                      QString("%1 %").arg(pctUnavailable),
                                      QString::fromUtf8("Maintenance ou Offline"), "red", "offline", "statsOffline", true), 1);
        metrics->addWidget(metricCard("Equipment", QString::number(totalEquipment), "items",
                                      "Across shown stations", "purple", "equipment", "statsEquipment", true), 1);
        metrics->addWidget(metricCard("Availability", QString::number(averageAvailability) + "%",
                                      "average", "Across shown stations", "red", "gauge", "statsAvailability", true), 1);
        layout->addLayout(metrics);

        auto *columns = new QHBoxLayout;
        columns->setSpacing(12);

        auto *statusColumn = new QVBoxLayout;
        statusColumn->setSpacing(8);
        statusColumn->addWidget(label("Status Breakdown", "mapTitle"));
        auto *statusCard = card();
        auto *statusLayout = new QVBoxLayout(statusCard);
        statusLayout->setContentsMargins(8, 8, 8, 8);
        statusLayout->addWidget(new StationBarChart(
            {"Online", "Maintenance", "Offline"}, {online, maintenance, offline},
            qMax(1, total), "", {QColor("#00bd70"), QColor("#ffb000"), QColor("#fa354b")}));
        statusColumn->addWidget(statusCard);
        columns->addLayout(statusColumn, 1);

        auto *regionColumn = new QVBoxLayout;
        regionColumn->setSpacing(8);
        regionColumn->addWidget(label("Regional Equipment Availability", "mapTitle"));
        auto *regionCard = card();
        auto *regionLayout = new QVBoxLayout(regionCard);
        regionLayout->setContentsMargins(8, 8, 8, 8);
        auto *regionNote = label(
            "Exact percentages by region = available equipment / all equipment of the region. A / N under each region are the available / non-available counts; reopen Statistics after changing an equipment state.",
            "muted");
        regionNote->setWordWrap(true);
        regionLayout->addWidget(regionNote);
        if (!equipmentLoaded) {
            regionNote->setText(QString("Equipment availability could not be loaded: %1")
                                    .arg(equipmentLoadError));
        }
        QStringList regionNames;
        QStringList regionEquipmentCounts;
        QVector<int> regionAvailable;
        QVector<int> regionUnavailable;
        auto *regionScroll = new QScrollArea;
        regionScroll->setWidgetResizable(false);
        regionScroll->setFrameShape(QFrame::NoFrame);
        if (equipmentLoaded) {
            for (auto it = regions.constBegin(); it != regions.constEnd(); ++it) {
                const RegionSummary &summary = it.value();
                if (summary.equipmentCount == 0)
                    continue;
                // Pourcentage exact : équipements disponibles / équipements de la région.
                const int availablePercent = qRound(100.0 * summary.available / summary.equipmentCount);
                regionNames.append(it.key());
                regionEquipmentCounts.append(
                    QString("A:%1  N:%2").arg(summary.available).arg(summary.unavailable));
                regionAvailable.append(availablePercent);
                regionUnavailable.append(100 - availablePercent);
            }
            if (regionNames.isEmpty())
                regionNote->setText("No equipment is assigned to the stations currently shown.");
        }
        auto *regionChart = new RegionalStationAvailabilityChart(
            regionNames, regionAvailable, regionUnavailable, regionEquipmentCounts);
        regionChart->setFixedSize(qMax(420, regionNames.size() * 76 + 60), 260);
        regionScroll->setWidget(regionChart);
        regionLayout->addWidget(regionScroll, 1);
        regionColumn->addWidget(regionCard, 1);
        columns->addLayout(regionColumn, 2);
        layout->addLayout(columns, 1);

        auto *actions = new QHBoxLayout;
        actions->addStretch();
        auto *close = button(QString::fromUtf8("×  Close"), true);
        actions->addWidget(close);
        layout->addLayout(actions);
        QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
        dialog.exec();
    }

private:
    QVector<QPointer<StationMetricGlyph>> pulseGlyphs;
    QVector<QPair<QPointer<QLabel>,QString>> pulseStatuses;
    StationModel stationModel;
    QVector<Station> stations;
    QVector<Station> displayedStations;
    QString displayedOnlineId;
    QVector<int> visibleStationIndices;
    QTableWidget *table = nullptr;
    QScrollArea *scrollArea = nullptr;
    QLabel *databaseStatus = nullptr;
    QPushButton *addStationButton = nullptr;
    QPushButton *editStationButton = nullptr;
    QPushButton *deleteStationButton = nullptr;
    QLineEdit *globalSearch = nullptr;
    QLineEdit *tableSearch = nullptr;
    QComboBox *regionFilter = nullptr;
    QComboBox *statusFilter = nullptr;
    QComboBox *typeFilter = nullptr;
    QComboBox *sortFilter = nullptr;
    QLabel *stationSituation = nullptr;
    QSpinBox *staleDays = nullptr;
    bool oracleMode = false;
    bool storageReady = false;
    QString databaseError;

    void loadInitialStations() {
        if (Connection::createInstance().isConnected()) {
            oracleMode = true;
            if (!stationModel.ensureSchema(&databaseError) ||
                !stationModel.afficher(&stations, &databaseError)) {
                storageReady = false;
                stations.clear();
                return;
            }
            storageReady = true;
            return;
        }

        stations = {
            {"STN-01","Alpine Ridge","Mountain Station","Aspen, CO\nRocky Mountains",8,100,"Online","2026-10-18"},
            {"STN-02","Coastal Bay","Coastal Station","Santa Cruz, CA\nPacific Coast",6,100,"Online","2026-10-18"},
            {"STN-06","Pine Forest","Forest Station","Bend, OR\nCascade Range",7,86,"Online","2026-10-17"},
            {"STN-05","Green Valley","Valley Station","Boise, ID\nTreasure Valley",9,22,"Offline","2026-10-12"},
            {"STN-03","Desert View","Desert Station","Phoenix, AZ\nSonoran Desert",5,60,"Maintenance","2026-10-16"},
            {"STN-04","Great Plains","Plains Station","Dodge City, KS\nGreat Plains",6,96,"Online","2026-10-18"}
        };
    }

    void updateDatabaseStatus() {
        if (!databaseStatus)
            return;
        // Indicateur d'etat Oracle masque dans l'interface (les erreurs restent signalees par message).
        databaseStatus->hide();
        return;

        if (!oracleMode) {
            databaseStatus->setText("Temporary preview");
            databaseStatus->setToolTip("The database is not connected. Changes in this preview stay in memory only.");
            databaseStatus->setStyleSheet(
                "QLabel { color:#805b00; background:#fff4cc; border-radius:7px; "
                "padding:5px 9px; font-size:10px; font-weight:700; }");
        } else if (!storageReady) {
            databaseStatus->setText("Station storage unavailable");
            databaseStatus->setToolTip(databaseError);
            databaseStatus->setStyleSheet(
                "QLabel { color:#9f1d1d; background:#fee2e2; border-radius:7px; "
                "padding:5px 9px; font-size:10px; font-weight:700; }");
        } else {
            databaseStatus->setText("Database connected");
            databaseStatus->setToolTip("Station records are read from and saved to the STATION table.");
            databaseStatus->setStyleSheet(
                "QLabel { color:#166534; background:#dcfce7; border-radius:7px; "
                "padding:5px 9px; font-size:10px; font-weight:700; }");
        }
        const bool stationStoreAvailable = !oracleMode || storageReady;
        if (addStationButton)
            addStationButton->setEnabled(stationStoreAvailable);
        if (editStationButton)
            editStationButton->setEnabled(stationStoreAvailable);
        if (deleteStationButton)
            deleteStationButton->setEnabled(stationStoreAvailable);
    }

    bool reloadOracleStations(QString *error) {
        QVector<Station> loaded;
        if (!stationModel.afficher(&loaded, error)) {
            storageReady = false;
            databaseError = error ? *error : QStringLiteral("Could not reload Station records from the database.");
            stations.clear();
            updateDatabaseStatus();
            return false;
        }
        stations = loaded;
        storageReady = true;
        databaseError.clear();
        updateDatabaseStatus();
        return true;
    }

    QDateTime stationUpdateDate(const QString &value) const {
        const QString v=value.trimmed();
        const QDateTime iso=QDateTime::fromString(v,Qt::ISODate); if(iso.isValid()) return iso;
        for(const QString &format:{QString("yyyy-MM-dd HH:mm:ss"),QString("yyyy-MM-dd"),QString("MMM d, yyyy HH:mm"),QString("MMM d, yyyy")}) {
            const QDateTime dt=QDateTime::fromString(v,format); if(dt.isValid()) return dt;
            const QDate d=QDate::fromString(v,format); if(d.isValid()) return QDateTime(d,QTime(0,0));
        }
        return {};
    }
    bool updateIsStale(const QString &value) const {
        const QDateTime updated=stationUpdateDate(value);
        return updated.isValid() && updated.daysTo(QDateTime::currentDateTime())>staleDays->value();
    }
    void updateSituation() {
        if(!stationSituation || !table || !staleDays) return;
        const int row=table->currentRow();
        if(row<0 || row>=visibleStationIndices.size() || visibleStationIndices[row]>=stations.size()
           || visibleStationIndices[row]>=displayedStations.size()) {
            stationSituation->setText("Station situation: select a row to inspect its available status, location, availability and last update.");
            stationSituation->setStyleSheet(QString()); return;
        }
        const Station &st=stations[visibleStationIndices[row]];
        const auto availability=displayedStations[visibleStationIndices[row]].availability;
        const QDateTime updated=stationUpdateDate(st.lastUpdate);
        const bool stale=updateIsStale(st.lastUpdate);
        const QString freshness=!updated.isValid()?"Last update date unavailable":stale?QString("Stale update — %1 days old").arg(updated.daysTo(QDateTime::currentDateTime())):"Update within selected threshold";
        stationSituation->setText(QString("%1  |  %2  |  %3  |  %4% availability  |  %5 equipment  |  Last update: %6  |  %7")
            .arg(st.name,st.type,st.cityRegion.simplified()).arg(availability).arg(st.equipment).arg(st.lastUpdate.isEmpty()?QString("Unknown"):st.lastUpdate,freshness));
        const QString serviceNeed=serviceReason(st);
        const bool inMaintenance=st.status=="Offline"||st.status=="Maintenance";
        stationSituation->setText(stationSituation->text()+"\nService : "+
            (!serviceNeed.isEmpty()?QString("À traiter par le service — %1").arg(serviceNeed)
             :inMaintenance?QString("Non concernée (relève de la maintenance)")
             :QString("Aucun service nécessaire")));
        stationSituation->setStyleSheet(stale?"color:#b42318;font-weight:600;":!updated.isValid()?"color:#a15c00;font-weight:600;":"color:#264788;");
    }

    QString recommendedAction(const Station &station) const {
        const QDateTime updated = stationUpdateDate(station.lastUpdate);
        const bool stale = updated.isValid() &&
                           updated.daysTo(QDateTime::currentDateTime()) > staleDays->value();

        if (station.status == "Offline")
            return "Prioriser un diagnostic technique, puis planifier une intervention de maintenance.";
        if (station.status == "Maintenance")
            return "Suivre l'intervention de maintenance et confirmer la remise en service.";
        if (stale)
            return QString("Contacter le responsable local et vérifier les données : dernière mise à jour datant de %1 jours.")
                .arg(updated.daysTo(QDateTime::currentDateTime()));
        if (!updated.isValid())
            return "Vérifier la date de dernière mise à jour et contrôler la station.";
        return "Contrôler la station et confirmer son état sur le terrain.";
    }

    bool writeStationPdf(const QString &fileName, const QString &title,
                         const QString &subtitle, const QStringList &headers,
                         const QVector<QStringList> &rows) {
        QPdfWriter writer(fileName);
        writer.setTitle(title);
        writer.setPageSize(QPageSize(QPageSize::A4));
        writer.setPageOrientation(QPageLayout::Landscape);
        writer.setPageMargins(QMarginsF(12, 12, 12, 12), QPageLayout::Millimeter);
        writer.setResolution(96);

        QPainter painter(&writer);
        if (!painter.isActive()) {
            showMessage(this, QMessageBox::Warning, "PDF Export",
                        "The PDF file could not be created.");
            return false;
        }

        // Le QPainter d'un QPdfWriter commence déjà à l'intérieur des marges :
        // on travaille donc depuis (0, 0), sinon la marge est appliquée deux fois
        // et le tableau est coupé à droite.
        const QRect printable = writer.pageLayout().paintRectPixels(writer.resolution());
        const QRect page(0, 0, printable.width(), printable.height());
        const int left = page.left();
        const int width = page.width();
        int y = page.top();
        const int columnCount = headers.size();
        QVector<int> columnWidths(columnCount);
        QVector<qreal> ratios;
        if (columnCount == 5)
            ratios = {0.10, 0.16, 0.18, 0.16, 0.40};
        else if (columnCount == 6)
            ratios = {0.10, 0.19, 0.19, 0.14, 0.14, 0.24};
        else if (columnCount == 7)
            ratios = {0.08, 0.17, 0.15, 0.10, 0.11, 0.14, 0.25};
        else
            ratios.fill(1.0 / qMax(1, columnCount), columnCount);
        int allocatedWidth = 0;
        for (int i = 0; i < columnCount; ++i) {
            columnWidths[i] = (i == columnCount - 1)
                ? width - allocatedWidth : qRound(width * ratios.value(i, 1.0 / columnCount));
            allocatedWidth += columnWidths[i];
        }

        QFont titleFont("Segoe UI");
        titleFont.setPointSizeF(19);
        titleFont.setBold(true);
        painter.setFont(titleFont);
        painter.setPen(QColor("#10152e"));
        painter.drawText(QRect(left, y, width, 32), Qt::AlignVCenter | Qt::AlignLeft, title);
        y += 38;

        QFont detailFont("Segoe UI");
        detailFont.setPointSizeF(9);
        painter.setFont(detailFont);
        painter.setPen(QColor("#60749c"));
        painter.drawText(QRect(left, y, width, 24), Qt::AlignVCenter | Qt::AlignLeft, subtitle);
        y += 32;

        QFont headerFont("Segoe UI");
        headerFont.setPointSizeF(8.5);
        headerFont.setBold(true);
        QFont cellFont("Segoe UI");
        cellFont.setPointSizeF(8.5);

        auto drawHeader = [&]() {
            const int h = 34;
            painter.fillRect(QRect(left, y, width, h), QColor("#061b35"));
            painter.setFont(headerFont);
            painter.setPen(Qt::white);
            int x = left;
            for (int c = 0; c < columnCount; ++c) {
                painter.drawText(QRect(x + 5, y + 2, columnWidths[c] - 10, h - 4),
                                 Qt::AlignVCenter | Qt::AlignLeft | Qt::TextWordWrap, headers[c]);
                x += columnWidths[c];
            }
            y += h;
        };
        drawHeader();

        painter.setFont(cellFont);
        for (int r = 0; r < rows.size(); ++r) {
            const int rowHeight = 86;
            if (y + rowHeight > page.bottom() - 12) {
                writer.newPage();
                y = page.top();
                QFont continuation("Segoe UI");
                continuation.setPointSizeF(12);
                continuation.setBold(true);
                painter.setFont(continuation);
                painter.setPen(QColor("#10152e"));
                painter.drawText(QRect(left, y, width, 25), Qt::AlignVCenter,
                                 title + " — continued");
                y += 30;
                drawHeader();
                painter.setFont(cellFont);
            }

            painter.fillRect(QRect(left, y, width, rowHeight),
                             r % 2 == 0 ? QColor("#f5f8fd") : QColor(Qt::white));
            painter.setPen(QColor("#e3ebf5"));
            painter.drawRect(QRect(left, y, width, rowHeight));
            painter.setPen(QColor("#14234b"));
            int x = left;
            for (int c = 0; c < columnCount; ++c) {
                const QString value = c < rows[r].size() ? rows[r][c] : QString();
                painter.drawText(QRect(x + 5, y + 3, columnWidths[c] - 10, rowHeight - 6),
                                 Qt::AlignVCenter | Qt::AlignLeft | Qt::TextWordWrap, value);
                x += columnWidths[c];
            }
            y += rowHeight;
        }

        if (rows.isEmpty()) {
            painter.setPen(QColor("#60749c"));
            painter.drawText(QRect(left, y + 12, width, 30), Qt::AlignVCenter | Qt::AlignLeft,
                             "Aucune station à afficher.");
        }
        painter.end();
        return true;
    }

    // Service (affiché dans l'interface, plus d'export PDF) :
    // stations en fonctionnement (ni Offline ni Maintenance) qui demandent un suivi :
    // disponibilité faible ou mise à jour ancienne / inconnue.
    static constexpr int serviceAvailabilityThreshold = 80;

    // Retourne le motif si la station doit passer par le service, sinon une chaîne vide.
    QString serviceReason(const Station &st) const {
        if (st.status == "Offline" || st.status == "Maintenance")
            return QString();
        if (st.availability < serviceAvailabilityThreshold)
            return QString("Disponibilité faible (%1 %)").arg(st.availability);
        const QDateTime updated = stationUpdateDate(st.lastUpdate);
        if (!updated.isValid())
            return QStringLiteral("Date de mise à jour inconnue");
        const qint64 age = updated.daysTo(QDateTime::currentDateTime());
        if (age > staleDays->value())
            return QString("Mise à jour ancienne (%1 jours)").arg(age);
        return QString();
    }

    // B3 — PDF uniquement pour la gestion de la maintenance : stations en panne (Offline)
    // ou à maintenir (Maintenance).
    QString maintenanceReason(const Station &st) const {
        if (st.status == "Offline")
            return QStringLiteral("En panne / hors ligne");
        if (st.status == "Maintenance")
            return QStringLiteral("Maintenance à suivre");
        return QString();
    }

    void exportPdf() {
        const QString destination = QStringLiteral("Gestion de la maintenance");

        // Liste filtrée/triée de l'écran, puis sélection des stations qui concernent la maintenance.
        QVector<QStringList> rows;
        for (int index : visibleStationIndices) {
            const Station &st = stations[index];
            const QString reason = maintenanceReason(st);
            if (reason.isEmpty())
                continue;
            rows.append({st.name + " (" + st.type + ")",
                         st.cityRegion.simplified(), st.status,
                         QString::number(st.availability) + "%",
                         st.lastUpdate.isEmpty() ? "Inconnue" : st.lastUpdate,
                         reason});
        }

        if (rows.isEmpty()) {
            showMessage(this, QMessageBox::Information, "B3 — Aucune station à transmettre",
                        QString("Parmi les %1 station(s) de la liste filtrée, aucune ne concerne « %2 ».\n\n"
                                "Modifiez les filtres.")
                            .arg(visibleStationIndices.size()).arg(destination));
            return;
        }

        const QString suggestedName =
            QString("stations-maintenance-%1.pdf").arg(QDate::currentDate().toString("yyyyMMdd"));
        QString fileName = QFileDialog::getSaveFileName(
            this, "Exporter le PDF pour " + destination, suggestedName, "PDF files (*.pdf)");
        if (fileName.isEmpty())
            return;
        if (!fileName.endsWith(".pdf", Qt::CaseInsensitive))
            fileName += ".pdf";

        const QString subtitle = QString("Destinataire : %1 | Critère : stations en panne ou en maintenance | %2 station(s) sur %3 dans la liste filtrée | Généré le %4")
            .arg(destination).arg(rows.size()).arg(visibleStationIndices.size())
            .arg(QDate::currentDate().toString("dd/MM/yyyy"));
        if (writeStationPdf(fileName, "SkySense — Stations à transmettre : " + destination,
                            subtitle,
                            {"Station / Type", "Ville / Région", "Statut",
                             "Disponibilité", "Dernière mise à jour", "Motif"}, rows)) {
            showMessage(this, QMessageBox::Information, "B3 — PDF créé",
                        "Le PDF destiné uniquement à " + destination +
                        " a été enregistré :\n" + fileName);
        }
    }

    // ---------------------------------------------------------------------------------------
    // I1 — Décision : synthèse des stations à traiter, affichée dans une fenêtre. Chaque ligne
    // propose une décision qui s'applique dans Oracle (table STATION : STATUT et DATE_MISE_A_JOUR,
    // colonnes existantes) :
    //   Offline      ➜ « Passer en Maintenance »     (STATUT = Maintenance)
    //   Maintenance  ➜ « Remettre en service »       (STATUT = Online)
    //   mise à jour ancienne / inconnue ➜ « Confirmer la mise à jour » (DATE_MISE_A_JOUR = maintenant)
    // ---------------------------------------------------------------------------------------
    struct DecisionRow {
        QString stationId, name, place, equipmentSummary, reason, recommended, buttonLabel, newStatus;
    };

    QVector<DecisionRow> buildDecisionRows() {
        QVector<DecisionRow> rows;
        QVector<EquipmentStateRecord> equipmentItems;
        QString equipmentError;
        const bool equipmentLoaded = loadEquipmentItems(&equipmentItems, &equipmentError);
        const QDateTime now = QDateTime::currentDateTime();
        for (const Station &st : stations) {
            const QDateTime updated = stationUpdateDate(st.lastUpdate);
            const bool stale = updated.isValid() && updated.daysTo(now) > staleDays->value();
            const bool dateUnknown = !updated.isValid();
            if (!(st.status == "Offline" || st.status == "Maintenance" || stale || dateUnknown))
                continue;

            DecisionRow row;
            row.stationId = st.id;
            row.name = st.name;
            row.place = st.cityRegion.simplified();
            if (!equipmentLoaded) {
                row.equipmentSummary = QString::fromUtf8("État des équipements indisponible");
            } else {
                int equipmentCount = 0;
                int availableCount = 0;
                QStringList unavailableNames;
                for (const EquipmentStateRecord &equipment : equipmentItems) {
                    if (equipment.stationId.compare(st.id, Qt::CaseInsensitive) != 0)
                        continue;
                    ++equipmentCount;
                    if (equipment.available) {
                        ++availableCount;
                    } else if (unavailableNames.size() < 3) {
                        QString equipmentName = equipment.type.trimmed();
                        if (!equipment.model.trimmed().isEmpty())
                            equipmentName = equipmentName.isEmpty()
                                                ? equipment.model.trimmed()
                                                : equipmentName + QStringLiteral(" — ") + equipment.model.trimmed();
                        if (!equipment.location.trimmed().isEmpty())
                            equipmentName += QStringLiteral(" — ") + stationLocationLabel(equipment.location);
                        if (equipmentName.isEmpty())
                            equipmentName = QString::fromUtf8("Équipement sans nom");
                        if (!unavailableNames.contains(equipmentName, Qt::CaseInsensitive))
                            unavailableNames.append(equipmentName);
                    }
                }
                const int unavailableCount = equipmentCount - availableCount;
                if (equipmentCount == 0) {
                    row.equipmentSummary = QString::fromUtf8("Aucun équipement affecté");
                } else if (unavailableCount == 0) {
                    row.equipmentSummary = QString::fromUtf8("%1 équipement(s), tous disponibles")
                                               .arg(equipmentCount);
                } else {
                    QString unavailableList = unavailableNames.join(", ");
                    if (unavailableCount > unavailableNames.size())
                        unavailableList += QString::fromUtf8(" + %1").arg(unavailableCount - unavailableNames.size());
                    row.equipmentSummary = QString::fromUtf8(
                        "%1 équipement(s) : %2 disponible(s), %3 indisponible(s) (%4)")
                                               .arg(equipmentCount).arg(availableCount)
                                               .arg(unavailableCount).arg(unavailableList);
                }
            }
            row.recommended = recommendedAction(st);
            if (st.status == "Offline") {
                row.reason = QString::fromUtf8("En panne / hors ligne");
                row.buttonLabel = QString::fromUtf8("Passer en Maintenance");
                row.newStatus = QStringLiteral("Maintenance");
            } else if (st.status == "Maintenance") {
                row.reason = QString::fromUtf8("Maintenance en cours");
                row.buttonLabel = QString::fromUtf8("Remettre en service");
                row.newStatus = QStringLiteral("Online");
            } else if (stale) {
                row.reason = QString::fromUtf8("Mise à jour ancienne (%1 jours)").arg(updated.daysTo(now));
                row.buttonLabel = QString::fromUtf8("Confirmer la mise à jour");
            } else {
                row.reason = QString::fromUtf8("Date de mise à jour inconnue");
                row.buttonLabel = QString::fromUtf8("Confirmer la mise à jour");
            }
            rows.append(row);
        }
        return rows;
    }

    // Applique une décision : Oracle (UPDATE STATION) ou, en mode aperçu, en mémoire.
    bool applyDecision(const DecisionRow &decision, QString *error) {
        if (oracleMode)
            return stationModel.changerStatutStation(decision.stationId, decision.newStatus, error);
        for (Station &st : stations) {
            if (st.id.compare(decision.stationId, Qt::CaseInsensitive) != 0)
                continue;
            if (!decision.newStatus.isEmpty())
                st.status = decision.newStatus;
            st.lastUpdate = QDate::currentDate().toString(Qt::ISODate);
            return true;
        }
        if (error)
            *error = QStringLiteral("The station was not found in the database. Refresh the list and try again.");
        return false;
    }

    // Après une décision : relecture des stations (Oracle) puis rafraîchissement de la page.
    void refreshAfterStationChange() {
        if (oracleMode) {
            QString error;
            reloadOracleStations(&error);
        }
        refreshFilterOptions();
        refreshTable();
    }

    void showDecision() {
        const QString dialogTitle = QString::fromUtf8("I1 — Décision");
        QDialog dialog(this);
        dialog.setWindowTitle(dialogTitle);
        dialog.resize(1100, 620);
        dialog.setMinimumSize(800, 440);
        auto *layout = new QVBoxLayout(&dialog);
        layout->setContentsMargins(18, 16, 18, 14);
        layout->setSpacing(10);

        layout->addWidget(label(dialogTitle, "pageTitle"));
        auto *subtitle = label(QString::fromUtf8(
            "Stations à traiter, avec l'action recommandée. Sélectionnez une ligne puis appliquez la décision : "
            "elle est enregistrée dans la base de données."), "subtitle");
        subtitle->setWordWrap(true);
        layout->addWidget(subtitle);
        auto *info = label(QString(), "muted");
        info->setWordWrap(true);
        layout->addWidget(info);

        auto *emptyLabel = label(QString::fromUtf8("Aucune station à traiter."), "subtitle");
        layout->addWidget(emptyLabel);

        // 6 colonnes : Station, Ville / Région, Équipements, Motif, Action recommandée, Décision à appliquer.
        auto *decisionTable = new QTableWidget(0, 6);
        // Meme habillage que le tableau des stations (voir styles/station.qss).
        decisionTable->setObjectName("stationsTable");
        decisionTable->setHorizontalHeaderLabels({QString::fromUtf8("Station"),
                                                  QString::fromUtf8("Ville / Région"),
                                                  QString::fromUtf8("Équipements"),
                                                  QString::fromUtf8("Motif"),
                                                  QString::fromUtf8("Action recommandée"),
                                                  QString::fromUtf8("Décision à appliquer")});
        decisionTable->verticalHeader()->hide();
        decisionTable->horizontalHeader()->setFixedHeight(40);
        for (int column : {0, 1, 2, 3, 5})
            decisionTable->horizontalHeader()->setSectionResizeMode(column, QHeaderView::Interactive);
        decisionTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
        decisionTable->setColumnWidth(0, 125);
        decisionTable->setColumnWidth(1, 150);
        decisionTable->setColumnWidth(2, 240);
        decisionTable->setColumnWidth(3, 150);
        decisionTable->setColumnWidth(5, 170);
        decisionTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
        decisionTable->setSelectionBehavior(QAbstractItemView::SelectRows);
        decisionTable->setSelectionMode(QAbstractItemView::SingleSelection);
        decisionTable->setShowGrid(false);
        decisionTable->setWordWrap(true);
        decisionTable->verticalHeader()->setDefaultSectionSize(52);
        layout->addWidget(decisionTable, 1);

        auto *actions = new QHBoxLayout;
        auto *applyOne = button(QString::fromUtf8("✓  Appliquer la décision"), true);
        auto *applyAll = button(QString::fromUtf8("Tout appliquer"));
        auto *close = button(QString::fromUtf8("Fermer"));
        applyOne->setEnabled(false);
        applyOne->setToolTip(QString::fromUtf8("Applique la décision de la ligne sélectionnée."));
        applyAll->setToolTip(QString::fromUtf8("Applique la décision de chaque station de la liste."));
        actions->addWidget(applyOne);
        actions->addWidget(applyAll);
        actions->addStretch();
        actions->addWidget(close);
        layout->addLayout(actions);

        QVector<DecisionRow> rows;
        auto fill = [&] {
            rows = buildDecisionRows();
            info->setText(QString::fromUtf8("Généré le %1  |  Seuil de mise à jour : %2 jours  |  %3 station(s) à traiter")
                              .arg(QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm:ss"))
                              .arg(staleDays->value()).arg(rows.size()));
            emptyLabel->setVisible(rows.isEmpty());
            decisionTable->setVisible(!rows.isEmpty());
            decisionTable->setRowCount(0);
            decisionTable->setRowCount(rows.size());
            for (int r = 0; r < rows.size(); ++r) {
                const DecisionRow &row = rows[r];
                const QString values[] = {row.name, row.place, row.equipmentSummary,
                                          row.reason, row.recommended, row.buttonLabel};
                for (int c = 0; c < 6; ++c) {
                    auto *item = new QTableWidgetItem(values[c]);
                    item->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft);
                    item->setToolTip(values[c]);
                    if (c == 0)
                        item->setData(Qt::UserRole, row.stationId);
                    decisionTable->setItem(r, c, item);
                }
            }
            decisionTable->resizeRowsToContents();
            applyOne->setEnabled(false);
            applyAll->setEnabled(!rows.isEmpty());
        };

        // Le texte long passe à la ligne : la hauteur des lignes suit la largeur des colonnes.
        QObject::connect(decisionTable->horizontalHeader(), &QHeaderView::sectionResized,
                         decisionTable, [decisionTable] { decisionTable->resizeRowsToContents(); });
        QObject::connect(decisionTable, &QTableWidget::itemSelectionChanged, &dialog, [&] {
            const int row = decisionTable->currentRow();
            applyOne->setEnabled(row >= 0 && row < rows.size());
        });

        QObject::connect(applyOne, &QPushButton::clicked, &dialog, [&] {
            const int row = decisionTable->currentRow();
            if (row < 0 || row >= rows.size())
                return;
            const DecisionRow decision = rows[row];
            QString error;
            if (!applyDecision(decision, &error)) {
                showMessage(&dialog, QMessageBox::Critical, dialogTitle,
                            friendlyStationError(error, QString::fromUtf8("modifier")), error);
                return;
            }
            refreshAfterStationChange();
            fill();
        });

        QObject::connect(applyAll, &QPushButton::clicked, &dialog, [&] {
            if (rows.isEmpty())
                return;
            QMessageBox confirmation(&dialog);
            confirmation.setIcon(QMessageBox::Question);
            confirmation.setWindowTitle(dialogTitle);
            confirmation.setText(QString::fromUtf8("Appliquer la décision aux %1 station(s) de la liste ?")
                                     .arg(rows.size()));
            confirmation.setInformativeText(QString::fromUtf8(
                "Offline ➜ Maintenance, Maintenance ➜ Online, mise à jour ancienne ➜ date de mise à jour "
                "confirmée.\nLes changements sont enregistrés %1.")
                    .arg(oracleMode ? QString::fromUtf8("dans Oracle")
                                    : QString::fromUtf8("en mémoire (mode aperçu)")));
            auto *cancelButton = confirmation.addButton(QString::fromUtf8("×  Annuler"), QMessageBox::RejectRole);
            auto *okButton = confirmation.addButton(QString::fromUtf8("✓  Appliquer"), QMessageBox::AcceptRole);
            confirmation.setDefaultButton(cancelButton);
            confirmation.exec();
            if (confirmation.clickedButton() != okButton)
                return;

            const QVector<DecisionRow> todo = rows;
            int done = 0;
            QString error;
            for (const DecisionRow &decision : todo) {
                if (!applyDecision(decision, &error))
                    break;
                ++done;
            }
            refreshAfterStationChange();
            fill();
            if (done < todo.size()) {
                showMessage(&dialog, QMessageBox::Critical, dialogTitle,
                            QString::fromUtf8("%1 décision(s) appliquée(s) sur %2.\n\n%3")
                                .arg(done).arg(todo.size())
                                .arg(friendlyStationError(error, QString::fromUtf8("modifier"))), error);
            } else {
                showMessage(&dialog, QMessageBox::Information, dialogTitle,
                            QString::fromUtf8("%1 décision(s) appliquée(s).").arg(done));
            }
        });
        QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);

        fill();
        dialog.exec();
    }

    // ---------------------------------------------------------------------------------------
    // État d'équipement : chaque équipement d'une station est "Disponible" (STATUT = Online) ou
    // "Non disponible" (Maintenance / Offline). L'utilisateur peut affecter l'état d'un équipement
    // ou appliquer des règles automatiques ; les changements sont enregistrés dans Oracle
    // (colonnes STATUT et DATE_DERNIERE_MAJ de EQUIPEMENT, aucun changement de schéma).
    // ---------------------------------------------------------------------------------------

    // Mode aperçu (sans Oracle) : état des équipements fictifs, clé = identifiant de l'équipement.
    QMap<QString, bool> previewState;
    QMap<QString, QString> previewDate; // mode aperçu : équipementId -> dernière mise à jour

    void resetPreviewEquipment() {
        previewState = QMap<QString, bool>();
        previewDate = QMap<QString, QString>();
    }

    static QString previewEquipmentKey(const Station &st, int index) {
        return QString("EQP-%1-%2").arg(st.id.mid(4)).arg(index + 1, 2, 10, QChar('0'));
    }

    // Équipements fictifs cohérents avec le nombre d'équipements et la disponibilité de chaque station.
    QVector<EquipmentStateRecord> previewEquipmentItems() {
        static const QStringList previewTypes = {"Weather Station", "Anemometer", "Rain Gauge",
                                                 "Pyranometer", "Barometer", "Sky Camera"};
        QVector<EquipmentStateRecord> result;
        for (const Station &st : stations) {
            const int availableCount = qBound(0, qRound(st.equipment * st.availability / 100.0), st.equipment);
            for (int i = 0; i < st.equipment; ++i) {
                const QString key = previewEquipmentKey(st, i);
                if (!previewState.contains(key))
                    previewState.insert(key, i < availableCount);
                EquipmentStateRecord record;
                record.stationId = st.id;
                record.equipmentId = key;
                record.type = previewTypes.value(i % previewTypes.size());
                record.lastUpdate = previewDate.value(key, st.lastUpdate);
                record.available = previewState.value(key);
                record.status = record.available ? QStringLiteral("Online")
                              : st.status == "Maintenance" ? QStringLiteral("Maintenance")
                              : QStringLiteral("Offline");
                result.append(record);
            }
        }
        return result;
    }

    bool loadEquipmentItems(QVector<EquipmentStateRecord> *items, QString *error) {
        if (oracleMode)
            return stationModel.etatEquipements(items, error);
        *items = previewEquipmentItems();
        return true;
    }

    // Après un changement d'état : la disponibilité (%) des stations est recalculée
    // (relecture Oracle, ou recalcul local en mode aperçu) puis la page Stations est rafraîchie.
    void refreshAfterEquipmentChange() {
        if (oracleMode) {
            QString error;
            reloadOracleStations(&error);
        } else {
            const QVector<EquipmentStateRecord> items = previewEquipmentItems();
            for (Station &st : stations) {
                int total = 0;
                int online = 0;
                for (const EquipmentStateRecord &record : items) {
                    if (record.stationId.compare(st.id, Qt::CaseInsensitive) != 0)
                        continue;
                    ++total;
                    online += record.available ? 1 : 0;
                }
                if (total > 0)
                    st.availability = qRound(100.0 * online / total);
            }
        }
        refreshFilterOptions();
        refreshTable();
    }

    // Mode aperçu : mêmes règles que Oracle, appliquées en mémoire.
    int applyPreviewEquipmentRules(bool stationOffline, bool staleUpdate, int days) {
        int changed = 0;
        const QDateTime now = QDateTime::currentDateTime();
        const QVector<EquipmentStateRecord> items = previewEquipmentItems();
        for (const EquipmentStateRecord &record : items) {
            if (!record.available)
                continue;
            const Station *owner = nullptr;
            for (const Station &st : stations)
                if (st.id.compare(record.stationId, Qt::CaseInsensitive) == 0)
                    owner = &st;
            if (!owner)
                continue;
            bool down = stationOffline && owner->status == "Offline";
            if (staleUpdate) {
                const QDateTime updated = stationUpdateDate(owner->lastUpdate);
                down = down || !updated.isValid() || updated.daysTo(now) > days;
            }
            if (down) {
                previewState[record.equipmentId] = false;
                previewDate[record.equipmentId] = now.toString("yyyy-MM-dd HH:mm:ss");
                ++changed;
            }
        }
        return changed;
    }

    void showEquipmentState() {
        if (oracleMode && !storageReady) {
            showMessage(this, QMessageBox::Warning, "Station storage unavailable",
                        databaseError.isEmpty() ? "The STATION table is not ready." : databaseError);
            return;
        }

        const QString dialogTitle = QString::fromUtf8("État d'équipement");
        auto friendlyEquipmentError = [](const QString &raw) {
            if (raw.contains(QLatin1String("no longer exists")))
                return QString::fromUtf8("Cet équipement n'existe plus dans la base. Actualisez la liste.");
            return friendlyStationError(raw, QString::fromUtf8("modifier"));
        };

        QVector<EquipmentStateRecord> items;
        {
            QString error;
            if (!loadEquipmentItems(&items, &error)) {
                showMessage(this, QMessageBox::Critical, dialogTitle,
                            friendlyStationError(error, QString::fromUtf8("afficher")), error);
                return;
            }
        }

        QVector<int> order;
        for (int i = 0; i < stations.size(); ++i)
            order.append(i);
        std::sort(order.begin(), order.end(), [this](int a, int b) {
            return QString::compare(stations[a].name, stations[b].name, Qt::CaseInsensitive) < 0;
        });

        QDialog dialog(this);
        dialog.setWindowTitle(dialogTitle);
        dialog.resize(1040, 660);
        dialog.setMinimumSize(800, 500);
        auto *layout = new QVBoxLayout(&dialog);
        layout->setContentsMargins(18, 16, 18, 14);
        layout->setSpacing(10);

        layout->addWidget(label(dialogTitle, "pageTitle"));
        auto *subtitle = label(QString::fromUtf8(
            "Sélectionnez un équipement pour lui affecter un état, ou appliquez les règles automatiques."),
            "subtitle");
        subtitle->setWordWrap(true);
        layout->addWidget(subtitle);

        auto *metrics = new QHBoxLayout;
        metrics->setSpacing(8);
        metrics->addWidget(metricCard(QString::fromUtf8("Équipements"), "0", "au total",
                                      "Stations affichées", "blue", "equipment", "eqTotal"), 1);
        metrics->addWidget(metricCard("Disponibles", "0", "en service",
                                      "Statut Online", "green", "wifi", "eqAvailable"), 1);
        metrics->addWidget(metricCard("Non disponibles", "0", "à traiter",
                                      "Maintenance ou hors ligne", "red", "offline", "eqUnavailable"), 1);
        layout->addLayout(metrics);

        auto *stationPicker = new QComboBox;
        stationPicker->setMinimumHeight(44);
        stationPicker->addItem(QString::fromUtf8("Toutes les stations"), QString());
        for (int index : order)
            stationPicker->addItem(stations[index].name, stations[index].id);
        layout->addWidget(stationPicker);

        auto *equipmentTable = new QTableWidget(0, 5);
        // Meme habillage que le tableau des stations (voir styles/station.qss).
        equipmentTable->setObjectName("stationsTable");
        equipmentTable->setHorizontalHeaderLabels({QString::fromUtf8("Station"),
                                                   QString::fromUtf8("Type / Modèle"),
                                                   QString::fromUtf8("Emplacement"),
                                                   QString::fromUtf8("Dernière mise à jour"),
                                                   QString::fromUtf8("État")});
        equipmentTable->verticalHeader()->hide();
        equipmentTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        equipmentTable->horizontalHeader()->setFixedHeight(40);
        equipmentTable->verticalHeader()->setDefaultSectionSize(48);
        equipmentTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
        equipmentTable->setSelectionBehavior(QAbstractItemView::SelectRows);
        equipmentTable->setSelectionMode(QAbstractItemView::SingleSelection);
        equipmentTable->setShowGrid(false);
        layout->addWidget(equipmentTable, 1);

        auto *actions = new QHBoxLayout;
        auto *markAvailable = button(QString::fromUtf8("✓  Marquer disponible"));
        auto *markUnavailable = button(QString::fromUtf8("×  Marquer non disponible"));
        auto *applyRules = button(QString::fromUtf8("⚙  Appliquer les règles"), true);
        auto *close = button(QString::fromUtf8("Fermer"));
        markAvailable->setEnabled(false);
        markUnavailable->setEnabled(false);
        markAvailable->setToolTip(QString::fromUtf8("Affecte l'état « Disponible » (Online) à l'équipement sélectionné."));
        markUnavailable->setToolTip(QString::fromUtf8("Affecte l'état « Non disponible » (Offline) à l'équipement sélectionné."));
        applyRules->setToolTip(QString::fromUtf8("Passe en « Non disponible » les équipements qui ne respectent pas les règles."));
        actions->addWidget(markAvailable);
        actions->addWidget(markUnavailable);
        actions->addStretch();
        actions->addWidget(applyRules);
        actions->addWidget(close);
        layout->addLayout(actions);

        // Remplit le tableau et les compteurs selon la station choisie.
        auto fill = [&] {
            const QString onlyStation = stationPicker->currentData().toString();
            struct Row {
                QString station, equipment, type, location, status, lastUpdate;
                bool hasEquipment = false;
                bool available = false;
            };
            QVector<Row> rows;
            int total = 0;
            int availableTotal = 0;
            for (int index : order) {
                const Station &st = stations[index];
                if (!onlyStation.isEmpty() && st.id != onlyStation)
                    continue;
                QVector<EquipmentStateRecord> own;
                for (const EquipmentStateRecord &record : items)
                    if (record.stationId.compare(st.id, Qt::CaseInsensitive) == 0)
                        own.append(record);
                int availableCount = 0;
                for (const EquipmentStateRecord &record : own)
                    availableCount += record.available ? 1 : 0;
                total += own.size();
                availableTotal += availableCount;
                const QString summary = own.isEmpty()
                    ? st.name + QString::fromUtf8("\nAucun équipement")
                    : st.name + QString("\n%1 / %2 disponible(s)").arg(availableCount).arg(own.size());
                if (own.isEmpty()) {
                    Row row;
                    row.station = summary;
                    rows.append(row);
                    continue;
                }
                for (const EquipmentStateRecord &record : own) {
                    Row row;
                    row.station = summary;
                    row.equipment = record.equipmentId;
                    row.type = record.model.isEmpty() ? record.type : record.type + "\n" + record.model;
                    row.location = stationLocationLabel(record.location);
                    row.lastUpdate = record.lastUpdate;
                    row.status = record.status;
                    row.hasEquipment = true;
                    row.available = record.available;
                    rows.append(row);
                }
            }

            equipmentTable->setRowCount(0);
            equipmentTable->setRowCount(rows.size());
            for (int r = 0; r < rows.size(); ++r) {
                const Row &row = rows[r];
                const QString shownDate = !row.hasEquipment ? QString()
                    : row.lastUpdate.isEmpty() ? QString::fromUtf8("Inconnue") : row.lastUpdate.left(16);
                const QString values[] = {row.station, row.type, row.location, shownDate};
                for (int c = 0; c < 4; ++c) {
                    auto *item = new QTableWidgetItem(values[c]);
                    item->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft);
                    equipmentTable->setItem(r, c, item);
                }
                if (!row.hasEquipment) {
                    equipmentTable->item(r, 1)->setText(QString::fromUtf8("Aucun équipement lié à cette station"));
                    continue;
                }
                // L'identifiant de l'équipement est conservé pour les boutons d'affectation.
                equipmentTable->item(r, 1)->setData(Qt::UserRole, row.equipment);
                equipmentTable->item(r, 1)->setData(Qt::UserRole + 1, row.available);
                // Date de dernière mise à jour de l'équipement : rouge si plus ancienne que le seuil.
                const QDateTime updatedAt = stationUpdateDate(row.lastUpdate);
                const bool staleEquipment = updatedAt.isValid() &&
                                            updatedAt.daysTo(QDateTime::currentDateTime()) > staleDays->value();
                equipmentTable->item(r, 3)->setForeground(AppTheme::color(
                    QColor(!updatedAt.isValid() ? "#a15c00" : staleEquipment ? "#b42318" : "#087cff"),
                    AppTheme::Role::Text));
                auto *cell = new QWidget;
                cell->setAttribute(Qt::WA_TransparentForMouseEvents);
                auto *line = new QHBoxLayout(cell);
                line->setContentsMargins(8, 0, 8, 0);
                auto *badge = new QLabel(row.available ? QString("Disponible") : QString("Non disponible"));
                badge->setAlignment(Qt::AlignCenter);
                badge->setFixedHeight(28);
                badge->setMinimumWidth(120);
                const QString background = row.available ? "#dcfce7" : "#fee2e2";
                const QString foreground = row.available ? "#16a34a" : "#ef4444";
                badge->setStyleSheet(QString("background:%1;color:%2;border-radius:14px;font-size:13px;border:2px solid %1;")
                                         .arg(background, foreground));
                badge->setToolTip(QString::fromUtf8("Statut en base : %1").arg(row.status));
                line->addWidget(badge);
                line->addStretch();
                equipmentTable->setCellWidget(r, 4, cell);
            }

            dialog.findChild<QLabel *>("eqTotal")->setText(QString::number(total));
            dialog.findChild<QLabel *>("eqAvailable")->setText(QString::number(availableTotal));
            dialog.findChild<QLabel *>("eqUnavailable")->setText(QString::number(total - availableTotal));
        };

        auto selectedEquipmentId = [&]() -> QString {
            const int row = equipmentTable->currentRow();
            const QTableWidgetItem *item = row >= 0 ? equipmentTable->item(row, 1) : nullptr;
            return item ? item->data(Qt::UserRole).toString() : QString();
        };
        auto updateButtons = [&] {
            const int row = equipmentTable->currentRow();
            const QTableWidgetItem *item = row >= 0 ? equipmentTable->item(row, 1) : nullptr;
            const bool hasEquipment = item && !item->data(Qt::UserRole).toString().isEmpty();
            const bool currentlyAvailable = hasEquipment && item->data(Qt::UserRole + 1).toBool();
            markAvailable->setEnabled(hasEquipment && !currentlyAvailable);
            markUnavailable->setEnabled(hasEquipment && currentlyAvailable);
        };

        // Relit les équipements (Oracle ou aperçu) et redessine le tableau.
        auto reloadAll = [&](const QString &keepSelected) {
            QString error;
            if (!loadEquipmentItems(&items, &error)) {
                showMessage(&dialog, QMessageBox::Critical, dialogTitle,
                            friendlyStationError(error, QString::fromUtf8("afficher")), error);
                return;
            }
            fill();
            for (int r = 0; r < equipmentTable->rowCount() && !keepSelected.isEmpty(); ++r) {
                const QTableWidgetItem *item = equipmentTable->item(r, 1);
                if (item && item->data(Qt::UserRole).toString() == keepSelected) {
                    equipmentTable->selectRow(r);
                    break;
                }
            }
            updateButtons();
        };

        // Affectation manuelle de l'état de l'équipement sélectionné.
        auto setState = [&](bool available) {
            const QString equipmentId = selectedEquipmentId();
            if (equipmentId.isEmpty())
                return;
            if (oracleMode) {
                QString error;
                if (!stationModel.modifierEtatEquipement(equipmentId, available, &error)) {
                    showMessage(&dialog, QMessageBox::Critical, dialogTitle,
                                friendlyEquipmentError(error), error);
                    return;
                }
            } else {
                previewState[equipmentId] = available;
                previewDate[equipmentId] = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
            }
            refreshAfterEquipmentChange();
            reloadAll(equipmentId);
        };

        // Règles automatiques.
        auto runRules = [&] {
            QDialog rules(&dialog);
            rules.setWindowTitle(QString::fromUtf8("Règles d'affectation de l'état"));
            rules.setMinimumWidth(520);
            auto *rulesLayout = new QVBoxLayout(&rules);
            rulesLayout->setContentsMargins(18, 16, 18, 14);
            rulesLayout->setSpacing(10);
            auto *intro = label(QString::fromUtf8(
                "Un équipement Disponible passe en « Non disponible » (Offline) s'il remplit "
                "au moins une des règles cochées :"), "subtitle");
            intro->setWordWrap(true);
            rulesLayout->addWidget(intro);
            auto *ruleOffline = new QCheckBox(QString::fromUtf8(
                "Sa station est hors ligne (statut Offline)"));
            ruleOffline->setChecked(true);
            rulesLayout->addWidget(ruleOffline);
            auto *ruleStale = new QCheckBox(QString::fromUtf8(
                "Sa dernière mise à jour est absente ou plus ancienne que :"));
            ruleStale->setChecked(true);
            rulesLayout->addWidget(ruleStale);
            auto *daysBox = new QSpinBox;
            daysBox->setRange(1, 3650);
            daysBox->setValue(staleDays->value());
            daysBox->setSuffix(" jours");
            rulesLayout->addWidget(daysBox);
            QObject::connect(ruleStale, &QCheckBox::toggled, daysBox, &QWidget::setEnabled);
            auto *note = label(QString::fromUtf8(
                "Les équipements déjà non disponibles ne changent pas. Vous pouvez remettre un "
                "équipement « Disponible » à la main ensuite."), "muted");
            note->setWordWrap(true);
            rulesLayout->addWidget(note);
            auto *rulesActions = new QHBoxLayout;
            rulesActions->addStretch();
            auto *cancel = button(QString::fromUtf8("×  Annuler"));
            auto *apply = button(QString::fromUtf8("✓  Appliquer"), true);
            rulesActions->addWidget(cancel);
            rulesActions->addWidget(apply);
            rulesLayout->addLayout(rulesActions);
            QObject::connect(cancel, &QPushButton::clicked, &rules, &QDialog::reject);
            QObject::connect(apply, &QPushButton::clicked, &rules, &QDialog::accept);
            if (rules.exec() != QDialog::Accepted)
                return;

            const bool byOffline = ruleOffline->isChecked();
            const bool byStale = ruleStale->isChecked();
            if (!byOffline && !byStale) {
                showMessage(&dialog, QMessageBox::Information, dialogTitle,
                            QString::fromUtf8("Cochez au moins une règle."));
                return;
            }
            int changed = 0;
            if (oracleMode) {
                QString error;
                if (!stationModel.appliquerReglesEquipements(byOffline, byStale, daysBox->value(),
                                                             &changed, &error)) {
                    showMessage(&dialog, QMessageBox::Critical, dialogTitle,
                                friendlyEquipmentError(error), error);
                    return;
                }
            } else {
                changed = applyPreviewEquipmentRules(byOffline, byStale, daysBox->value());
            }
            refreshAfterEquipmentChange();
            reloadAll(QString());
            showMessage(&dialog, QMessageBox::Information, dialogTitle,
                        changed > 0
                            ? QString::fromUtf8("%1 équipement(s) passé(s) en « Non disponible ».").arg(changed)
                            : QString::fromUtf8("Aucun équipement à modifier : tous respectent les règles."));
        };

        QObject::connect(stationPicker, &QComboBox::currentIndexChanged, &dialog, [&](int) {
            fill();
            updateButtons();
        });
        QObject::connect(equipmentTable, &QTableWidget::itemSelectionChanged, &dialog, [&] { updateButtons(); });
        QObject::connect(markAvailable, &QPushButton::clicked, &dialog, [&] { setState(true); });
        QObject::connect(markUnavailable, &QPushButton::clicked, &dialog, [&] { setState(false); });
        QObject::connect(applyRules, &QPushButton::clicked, &dialog, [&] { runRules(); });
        QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
        fill();
        dialog.exec();
    }

    void showLocalAssignments() {
        showLocalEquipmentAssignments(this, stations);
    }

    // cityRegion = "Ville\nRégion" : sans retour à la ligne, il n'y a pas de région (seulement la ville).
    static QString stationRegion(const Station &station) {
        if (!station.cityRegion.contains('\n'))
            return QString();
        return station.cityRegion.section('\n', 1, 1).trimmed();
    }

    static void replaceFilterOptions(QComboBox *combo, const QString &allLabel,
                                     const QStringList &options) {
        const QString previousSelection = combo->currentText();
        const QSignalBlocker blocker(combo);
        combo->clear();
        combo->addItem(allLabel, QString());
        for (const QString &option : options)
            combo->addItem(option, option);
        const int previousIndex = combo->findText(previousSelection);
        combo->setCurrentIndex(previousIndex < 0 ? 0 : previousIndex);
    }

    void refreshFilterOptions() {
        QStringList regions;
        QStringList types;
        for (const Station &station : stations) {
            const QString region = stationRegion(station);
            if (!region.isEmpty() && !regions.contains(region, Qt::CaseInsensitive))
                regions.append(region);
            const QString type = station.type.trimmed();
            if (!type.isEmpty() && !types.contains(type, Qt::CaseInsensitive))
                types.append(type);
        }
        regions.sort(Qt::CaseInsensitive);
        types.sort(Qt::CaseInsensitive);
        replaceFilterOptions(regionFilter, "All Regions", regions);
        replaceFilterOptions(typeFilter, "All Station Types", types);
    }

    int selectedStationRow(const QString &action) {
        // On lit la ligne réellement sélectionnée (surlignée), et non currentRow() :
        // après une recherche ou un filtre, la sélection est effacée mais currentRow()
        // peut encore pointer sur une ligne, et Edit/Delete viseraient alors une autre station.
        const QModelIndexList selected = table->selectionModel()
                                             ? table->selectionModel()->selectedRows()
                                             : QModelIndexList();
        const int row = selected.isEmpty() ? -1 : selected.first().row();
        if (row < 0 || row >= visibleStationIndices.size()) {
            showMessage(this, QMessageBox::Information, action,
                        "Select a station from the table first.");
            return -1;
        }
        return visibleStationIndices[row];
    }

    

    

    // Prochain identifiant : "STN-" + (plus grand numero existant + 1), ex. STN-13.
    QString generateStationId() const {
        static const QRegularExpression trailingNumber(QStringLiteral("(\\d+)$"));
        int highest = 0;
        for (const Station &station : stations) {
            const QRegularExpressionMatch match = trailingNumber.match(station.id.trimmed());
            if (match.hasMatch())
                highest = qMax(highest, match.captured(1).toInt());
        }
        return QStringLiteral("STN-%1").arg(highest + 1, 2, 10, QLatin1Char('0'));
    }

    void openStationForm(bool editing) {
        const int row = editing ? selectedStationRow("Edit Station") : -1;
        if (editing && row < 0)
            return;
        if (oracleMode && !storageReady) {
            showMessage(this, QMessageBox::Warning, "Station storage unavailable",
                        databaseError.isEmpty() ? "The STATION table is not ready." : databaseError);
            return;
        }

        QDialog dialog(this);
        dialog.setWindowTitle(editing ? "Edit Station" : "Add Station");
        dialog.setMinimumWidth(440);
        auto *layout = new QVBoxLayout(&dialog);
        auto *form = new QFormLayout;
        auto *id = new QLineEdit(&dialog);
        auto *name = new QLineEdit(&dialog);
        auto *type = new QComboBox(&dialog);
        auto *city = new QComboBox(&dialog);
        auto *region = new QComboBox(&dialog);
        auto *equipmentCount = new QSpinBox(&dialog);
        auto *availability = new QSpinBox(&dialog);
        id->setMaxLength(30);name->setMaxLength(100);

        // ID_STATION est genere par l'application dans la limite VARCHAR2(30), sans DDL.
        id->setReadOnly(true);
        id->setToolTip(QString::fromUtf8("Identifiant généré automatiquement par SkySense."));
        if (editing)
            id->setText(stations[row].id);
        else if (oracleMode)
            id->setPlaceholderText(QString::fromUtf8("Généré automatiquement"));
        else
            id->setText(generateStationId());

        // Nom : lettres uniquement (aucun chiffre).
        name->setValidator(new QRegularExpressionValidator(
            QRegularExpression(QStringLiteral("[\\p{L} '.\\-]*")), name));
        name->setPlaceholderText(QString::fromUtf8("Lettres uniquement (sans chiffres)"));

        // Type : liste deroulante fermee de types definis (Tunisie).
        type->addItem(QString::fromUtf8("— Sélectionner un type —"), QString());
        for (const QString &typeName : tunisianStationTypes())
            type->addItem(typeName, typeName);

        // Region : gouvernorats de Tunisie (liste fermee). Ville : suggestions selon la region,
        // saisie libre limitee aux lettres.
        region->addItem(QString::fromUtf8("— Sélectionner une région —"), QString());
        for (const auto &entry : tunisianLocations())
            region->addItem(entry.first, entry.first);
        city->setEditable(true);
        city->setInsertPolicy(QComboBox::NoInsert);
        city->lineEdit()->setMaxLength(100); // VILLE VARCHAR2(100)
        city->setValidator(new QRegularExpressionValidator(
            QRegularExpression(QStringLiteral("[\\p{L} '.\\-]*")), city));
        city->lineEdit()->setPlaceholderText(QString::fromUtf8("Choisir ou saisir une ville (lettres uniquement)"));
        auto fillCities = [region, city] {
            city->clear();
            for (const auto &entry : tunisianLocations()) {
                if (entry.first == region->currentData().toString()) {
                    city->addItems(entry.second);
                    break;
                }
            }
            city->setCurrentIndex(-1);
            city->clearEditText();
        };
        QObject::connect(region, &QComboBox::currentIndexChanged, &dialog, fillCities);
        equipmentCount->setObjectName("stationEquipmentCount");
        equipmentCount->setRange(0, 999999);
        availability->setObjectName("stationAvailability");
        availability->setRange(0, 100);
        availability->setSuffix("%");
        availability->setValue(100);
        auto *status = new QComboBox(&dialog);
        status->addItems({"Online", "Maintenance", "Offline"});

        if (editing) {
            const Station &station = stations[row];
            name->setText(station.name);
            // Valeurs historiques hors liste : conservees telles quelles pour ne rien perdre.
            if (!station.type.isEmpty() && type->findData(station.type) < 0)
                type->addItem(station.type, station.type);
            type->setCurrentIndex(qMax(0, type->findData(station.type)));
            const QStringList locationParts = station.cityRegion.split('\n');
            const QString savedRegion = locationParts.value(1).trimmed();
            if (!savedRegion.isEmpty() && region->findData(savedRegion) < 0)
                region->addItem(savedRegion, savedRegion);
            region->setCurrentIndex(qMax(0, region->findData(savedRegion)));
            city->setCurrentIndex(-1);
            city->setEditText(locationParts.value(0).trimmed());
            equipmentCount->setValue(station.equipment);
            availability->setValue(station.availability);
            status->setCurrentText(station.status);
        }

        id->hide(); // l'identifiant technique n'est jamais affiché
        form->addRow("Name:", name);
        form->addRow("Station Type:", type);
        form->addRow("City:", city);
        form->addRow("Region:", region);
        if (oracleMode) {
            // Schema approuve : ces deux valeurs ne sont pas des colonnes de STATION, elles sont calculees.
            equipmentCount->setEnabled(false);
            availability->setEnabled(false);
            const QString derived = "Calculated from the equipment linked to this station.";
            equipmentCount->setToolTip(derived);
            availability->setToolTip(derived);
        }
        form->addRow(oracleMode ? "Equipment count (calculated):" : "Equipment count:", equipmentCount);
        form->addRow(oracleMode ? "Availability (calculated):" : "Availability:", availability);
        form->addRow(oracleMode ? "Status (Oracle):" : "Status:", status);
        layout->addLayout(form);

        auto *actions = new QHBoxLayout;
        actions->addStretch();
        auto *cancel = button(QString::fromUtf8("×  Cancel"));
        auto *save = button(editing ? QString::fromUtf8("✓  Save")
                                    : QString::fromUtf8("＋  Add"), true);
        actions->addWidget(cancel);
        actions->addWidget(save);
        layout->addLayout(actions);

        QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
        QObject::connect(save, &QPushButton::clicked, &dialog, [&] {
            const QString cleanId = id->text().trimmed().toUpper();
            const QString cleanName = name->text().trimmed();
            const QString cleanCity = city->currentText().trimmed();
            const QString title = QString::fromUtf8("Saisie incorrecte");
            if (cleanName.isEmpty()) {
                showMessage(&dialog, QMessageBox::Warning, title,
                            QString::fromUtf8("Le nom de la station est obligatoire."));
                name->setFocus();
                return;
            }
            if (!isLettersOnly(cleanName)) {
                showMessage(&dialog, QMessageBox::Warning, title,
                            QString::fromUtf8("Le nom de la station ne doit pas contenir de chiffres "
                                              "ni de caractères spéciaux : utilisez uniquement des lettres."));
                name->setFocus();
                return;
            }
            if (type->currentData().toString().isEmpty()) {
                showMessage(&dialog, QMessageBox::Warning, title,
                            QString::fromUtf8("Veuillez choisir un type de station dans la liste."));
                type->setFocus();
                return;
            }
            if (region->currentData().toString().isEmpty()) {
                showMessage(&dialog, QMessageBox::Warning, title,
                            QString::fromUtf8("Veuillez choisir une région dans la liste."));
                region->setFocus();
                return;
            }
            if (cleanCity.isEmpty() || !isLettersOnly(cleanCity)) {
                showMessage(&dialog, QMessageBox::Warning, title,
                            QString::fromUtf8("La ville est obligatoire et ne doit contenir que des lettres "
                                              "(aucun chiffre)."));
                city->setFocus();
                return;
            }
            for (int index = 0; !cleanId.isEmpty() && index < stations.size(); ++index) {
                if (index != row && stations[index].id.compare(cleanId, Qt::CaseInsensitive) == 0) {
                    showMessage(&dialog, QMessageBox::Warning, QString::fromUtf8("Station déjà existante"),
                                QString::fromUtf8("Cette station existe déjà. Fermez puis rouvrez le "
                                                  "formulaire pour recommencer."));
                    return;
                }
            }
            dialog.accept();
        });

        if (dialog.exec() != QDialog::Accepted)
            return;

        Station station;
        const QString originalId = editing ? stations[row].id : QString();
        station.id = id->text().trimmed().toUpper();
        station.name = name->text().trimmed();
        station.type = type->currentData().toString();
        station.cityRegion = city->currentText().trimmed();
        if (!region->currentData().toString().isEmpty())
            station.cityRegion += '\n' + region->currentData().toString();
        station.equipment = equipmentCount->value();
        station.availability = availability->value();
        station.status = status->currentText();
        station.lastUpdate = QDate::currentDate().toString(Qt::ISODate);

        if (oracleMode) {
            QString error;
            QString newId;
            const bool saved = editing
                ? stationModel.modifier(station, originalId, &error)
                : stationModel.ajouter(station, &error, &newId);
            if (saved && !editing && !newId.isEmpty())
                station.id = newId;
            if (!saved) {
                databaseError = error;
                updateDatabaseStatus();
                showMessage(this, QMessageBox::Critical,
                            editing ? QString::fromUtf8("Modification impossible")
                                    : QString::fromUtf8("Ajout impossible"),
                            friendlyStationError(error, editing ? QString::fromUtf8("modifier")
                                                                 : QString::fromUtf8("ajouter")),
                            error);
                return;
            }
            if (!reloadOracleStations(&error)) {
                refreshFilterOptions();
                refreshTable();
                showMessage(this, QMessageBox::Warning, "Saved, but refresh failed",
                            "The database accepted the change, but the station list could not be reloaded.\n\n" + error);
                return;
            }
        } else if (editing) {
            stations[row] = station;
            resetPreviewEquipment();
        } else {
            stations.append(station);
            resetPreviewEquipment();
        }

        int changedStationIndex = -1;
        for (int index = 0; index < stations.size(); ++index) {
            if (stations[index].id.compare(station.id, Qt::CaseInsensitive) == 0) {
                changedStationIndex = index;
                break;
            }
        }
        refreshFilterOptions();
        refreshTable();
        const int visibleRow = visibleStationIndices.indexOf(changedStationIndex);
        if (visibleRow >= 0)
            table->selectRow(visibleRow);
    }

    void addStation() {
        openStationForm(false);
    }

    void editStation() {
        openStationForm(true);
    }

    void deleteStation() {
        const int row = selectedStationRow("Delete Station");
        if (row < 0)
            return;
        if (oracleMode && !storageReady) {
            showMessage(this, QMessageBox::Warning, "Station storage unavailable",
                        databaseError.isEmpty() ? "The STATION table is not ready." : databaseError);
            return;
        }

        QMessageBox confirmation(this);
        confirmation.setIcon(QMessageBox::Question);
        confirmation.setWindowTitle("Delete Station");
        confirmation.setText(QString("Delete station “%1”?").arg(stations[row].name));
        if (oracleMode) {
            int managers = 0;
            QString countError;
            if (stationModel.nombreGestionnaires(stations[row].id, &managers, &countError) && managers > 0) {
                confirmation.setInformativeText(QString::fromUtf8(
                    "Cette station est gérée par %1 membre(s) du personnel. Leurs affectations à cette "
                    "station (table GERER) seront supprimées aussi. Le personnel lui-même n'est pas supprimé.")
                        .arg(managers));
            }
        }
        auto *cancelButton = confirmation.addButton(QString::fromUtf8("×  Cancel"), QMessageBox::RejectRole);
        auto *deleteButton = confirmation.addButton(QString::fromUtf8("×  Delete"), QMessageBox::DestructiveRole);
        confirmation.setDefaultButton(cancelButton);
        confirmation.exec();
        if (confirmation.clickedButton() != deleteButton)
            return;

        if (oracleMode) {
            QString error;
            if (!stationModel.supprimer(stations[row].id, &error)) {
                databaseError = error;
                updateDatabaseStatus();
                showMessage(this, QMessageBox::Critical, QString::fromUtf8("Suppression impossible"),
                            friendlyStationError(error, QString::fromUtf8("supprimer")), error);
                return;
            }
            if (!reloadOracleStations(&error)) {
                refreshFilterOptions();
                refreshTable();
                showMessage(this, QMessageBox::Warning, "Deleted, but refresh failed",
                            "The database accepted the deletion, but the station list could not be reloaded.\n\n" + error);
                return;
            }
        } else {
            stations.removeAt(row);
            resetPreviewEquipment();
        }
        refreshFilterOptions();
        refreshTable();
    }

    void refreshTable() {
        // Keep maintenance decisions and edit forms on the original Oracle records.
        displayedOnlineId=StationLink::onlineId();
        displayedStations=stations;
        if(oracleMode) {
            for(auto &station:displayedStations) {
                const bool online=StationLink::connected(station.id,displayedOnlineId);
                station.status=online ? "Online" : "Offline";
                if(!online) station.availability=0;
            }
        }
        pulseStatuses.clear();
        table->clearSelection();
        QVector<int> matchingStations;
        const QString globalQuery = globalSearch->text().trimmed();
        const QString tableQuery = tableSearch->text().trimmed();
        const QString selectedRegion = regionFilter->currentData().toString();
        const QString selectedStatus = statusFilter->currentData().toString();
        const QString selectedType = typeFilter->currentData().toString();
        for (int index = 0; index < stations.size(); ++index) {
            const Station &station = displayedStations[index];
            const QString searchableText = station.name + " " + station.type + " " + station.cityRegion;
            if ((!globalQuery.isEmpty() && !searchableText.contains(globalQuery, Qt::CaseInsensitive)) ||
                (!tableQuery.isEmpty() && !searchableText.contains(tableQuery, Qt::CaseInsensitive)))
                continue;
            if (!selectedRegion.isEmpty() && stationRegion(station) != selectedRegion)
                continue;
            if (!selectedStatus.isEmpty() && station.status != selectedStatus)
                continue;
            if (!selectedType.isEmpty() && station.type != selectedType)
                continue;
            matchingStations.append(index);
        }

        const QString sortKey = sortFilter->currentData().toString();
        std::sort(matchingStations.begin(), matchingStations.end(), [this, &sortKey](int left, int right) {
            const Station &a = displayedStations[left];
            const Station &b = displayedStations[right];
            if (sortKey == "availability")
                return a.availability > b.availability;
            if (sortKey == "region") {
                const int regionOrder = QString::compare(stationRegion(a), stationRegion(b), Qt::CaseInsensitive);
                if (regionOrder != 0)
                    return regionOrder < 0;
                return QString::compare(a.name, b.name, Qt::CaseInsensitive) < 0;
            }
            if (sortKey == "status") {
                const int statusOrder = QString::compare(a.status, b.status, Qt::CaseInsensitive);
                if (statusOrder != 0)
                    return statusOrder < 0;
                return QString::compare(a.name, b.name, Qt::CaseInsensitive) < 0;
            }
            return QString::compare(a.name, b.name, Qt::CaseInsensitive) < 0;
        });

        visibleStationIndices = matchingStations;
        table->clearContents();
        table->setRowCount(visibleStationIndices.size());
        for (int row = 0; row < visibleStationIndices.size(); ++row) {
            const int stationIndex = visibleStationIndices[row];
            const Station &station = displayedStations[stationIndex];
            QString stationDescription = station.name + '\n' + station.type;
            QString values[] = {station.id, stationDescription, station.cityRegion,
                                QString::number(station.equipment), QString::number(station.availability) + "%",
                                station.status, station.lastUpdate};
            for (int column = 0; column < 7; ++column) {
                if (column == 4) {
                    auto *cell = new QWidget;
                    cell->setAttribute(Qt::WA_TransparentForMouseEvents);
                    auto *line = new QHBoxLayout(cell);
                    line->setContentsMargins(5, 0, 5, 0);
                    line->setSpacing(5);
                    const QColor fill = station.status == "Maintenance" ? QColor("#ffb000") :
                                        station.status == "Offline" ? QColor("#fa354b") : QColor("#00bd70");
                    line->addWidget(new Bar(station.availability, fill), 1);
                    line->addWidget(label(QString::number(station.availability) + "%", "tiny"));
                    table->setCellWidget(row, column, cell);
                    continue;
                }
                if (column == 5) {
                    auto *cell = new QWidget;
                    cell->setAttribute(Qt::WA_TransparentForMouseEvents);
                    auto *line = new QHBoxLayout(cell);
                    line->setContentsMargins(8, 0, 8, 0);
                    auto *status = new QLabel(station.status);
                    status->setAlignment(Qt::AlignCenter);
                    status->setFixedHeight(28);
                    status->setMinimumWidth(106);
                    const QString background = station.status == "Maintenance" ? "#fef3c7" :
                                               station.status == "Offline" ? "#fee2e2" : "#dcfce7";
                    const QString foreground = station.status == "Maintenance" ? "#d97706" :
                                               station.status == "Offline" ? "#ef4444" : "#16a34a";
                    status->setStyleSheet(QString("background:%1;color:%2;border-radius:14px;font-size:13px;border:2px solid %1;")
                                          .arg(background, foreground));
                    pulseStatuses.append({status,station.status});
                    line->addWidget(status);
                    line->addStretch();
                    table->setCellWidget(row, column, cell);
                    continue;
                }
                auto *item = new QTableWidgetItem(values[column]);
                // La couleur du texte est définie ici (et non dans le QSS) pour que la date
                // de dernière mise à jour puisse passer en rouge quand elle est trop ancienne.
                item->setForeground(AppTheme::color(QColor("#14234b"), AppTheme::Role::Text));
                item->setTextAlignment(column == 3 ? Qt::AlignCenter : Qt::AlignVCenter | Qt::AlignLeft);
                if (column == 1)
                    if (stationIndex < 8)
                        item->setIcon(QIcon(QString(":/assets/stations/station_%1.png").arg(stationIndex + 1, 2, 10, QChar('0'))));
                if (column == 6)
                    item->setForeground(AppTheme::color(QColor("#087cff"), AppTheme::Role::Text));
                table->setItem(row, column, item);
            }
        }
        const QDateTime now=QDateTime::currentDateTime();
        for(int row=0;row<table->rowCount();++row) {
            auto *item=table->item(row,6); if(!item) continue;
            const QString raw=stations[visibleStationIndices[row]].lastUpdate;
            const QDateTime updated=stationUpdateDate(raw);
            if(!updated.isValid()) { item->setForeground(AppTheme::color(QColor("#a15c00"), AppTheme::Role::Text)); item->setToolTip("Last update date unavailable; freshness cannot be assessed."); }
            else if(updated.daysTo(now)>staleDays->value()) { item->setForeground(AppTheme::color(QColor("#b42318"), AppTheme::Role::Text)); item->setToolTip(QString("Stale update: %1 days old. Threshold: %2 days.").arg(updated.daysTo(now)).arg(staleDays->value())); }
            else { item->setForeground(AppTheme::color(QColor("#087cff"), AppTheme::Role::Text)); item->setToolTip("Last update is within the selected freshness threshold."); }
        }
        refreshMetrics();
        updateSituation();
    }

    void refreshMetrics() {
        int online = 0;
        int offline = 0;
        int totalAvailability = 0;
        for (const Station &station : displayedStations) {
            if (station.status == "Online")
                ++online;
            if (station.status == "Offline")
                ++offline;
            totalAvailability += station.availability;
        }
        const int average = stations.isEmpty() ? 0 : qRound(double(totalAvailability) / stations.size());
        findChild<QLabel *>("totalValue")->setText(QString::number(stations.size()));
        findChild<QLabel *>("onlineValue")->setText(QString::number(online));
        findChild<QLabel *>("offlineValue")->setText(QString::number(offline));
        findChild<QLabel *>("availabilityValue")->setText(QString::number(average) + "%");
    }
};
}

void setupStationUi(QWidget *root) {
    // Integration : la barre de navigation, l'en-tete, le son des boutons et la connexion Oracle
    // viennent de la fenetre principale SkySense ; ce module ne fournit que la page Stations.
    root->setObjectName("stationRoot");
    auto *layout = new QHBoxLayout(root);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(new StationPage, 1);

    QFile stylesheet(":/styles/station.qss");
    if (stylesheet.open(QIODevice::ReadOnly))
        root->setStyleSheet(QString::fromUtf8(stylesheet.readAll()));
}
