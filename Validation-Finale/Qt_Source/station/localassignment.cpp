#include "localassignment.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QDialog>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

namespace {
struct LocalAssignment {
    QString stationName;
    QString equipmentName;
    QString type;
    QString model;
    QString location;
    QString status;
    QString assignedAt;
};

QString assignmentFilePath()
{
    QString dataDirectory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dataDirectory.isEmpty())
        dataDirectory = QDir::home().filePath(QStringLiteral(".skysense"));
    return QDir(dataDirectory).filePath(QStringLiteral("affectations_station_equipement.json"));
}

bool saveAssignments(const QVector<LocalAssignment> &assignments, QString *error)
{
    const QString path = assignmentFilePath();
    const QString directory = QFileInfo(path).absolutePath();
    if (!QDir().mkpath(directory)) {
        if (error)
            *error = QStringLiteral("Impossible de créer le dossier local : %1").arg(directory);
        return false;
    }

    QJsonArray rows;
    for (const LocalAssignment &assignment : assignments) {
        QJsonObject row;
        row.insert(QStringLiteral("nomStation"), assignment.stationName);
        row.insert(QStringLiteral("nomEquipement"), assignment.equipmentName);
        row.insert(QStringLiteral("type"), assignment.type);
        row.insert(QStringLiteral("modele"), assignment.model);
        row.insert(QStringLiteral("emplacement"), assignment.location);
        row.insert(QStringLiteral("etat"), assignment.status);
        row.insert(QStringLiteral("dateAffectation"), assignment.assignedAt);
        rows.append(row);
    }

    QJsonObject root;
    root.insert(QStringLiteral("version"), 2);
    root.insert(QStringLiteral("affectations"), rows);

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (error)
            *error = QStringLiteral("Impossible d'écrire le fichier local %1 : %2")
                         .arg(path, file.errorString());
        return false;
    }
    const QByteArray contents = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(contents) != contents.size()) {
        if (error)
            *error = QStringLiteral("Écriture incomplète du fichier local %1 : %2")
                         .arg(path, file.errorString());
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        if (error)
            *error = QStringLiteral("Impossible de finaliser le fichier local %1 : %2")
                         .arg(path, file.errorString());
        return false;
    }
    if (error)
        error->clear();
    return true;
}

bool loadAssignments(QVector<LocalAssignment> *assignments, QString *error)
{
    if (!assignments) {
        if (error)
            *error = QStringLiteral("La destination des affectations est invalide.");
        return false;
    }

    const QString path = assignmentFilePath();
    if (!QFileInfo::exists(path)) {
        assignments->clear();
        return saveAssignments(*assignments, error);
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error)
            *error = QStringLiteral("Impossible de lire le fichier local %1 : %2")
                         .arg(path, file.errorString());
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error) {
            *error = QStringLiteral("Le fichier local %1 n'est pas un JSON valide (position %2) : %3")
                         .arg(path).arg(parseError.offset).arg(parseError.errorString());
        }
        return false;
    }

    const QJsonObject root = document.object();
    const int version = root.value(QStringLiteral("version")).toInt();
    if ((version != 1 && version != 2) ||
        !root.value(QStringLiteral("affectations")).isArray()) {
        if (error)
            *error = QStringLiteral("Le format du fichier local %1 n'est pas reconnu.").arg(path);
        return false;
    }

    QVector<LocalAssignment> loaded;
    for (const QJsonValue &value : root.value(QStringLiteral("affectations")).toArray()) {
        if (!value.isObject()) {
            if (error)
                *error = QStringLiteral("Le fichier local contient une affectation invalide.");
            return false;
        }
        const QJsonObject row = value.toObject();
        LocalAssignment assignment;
        assignment.stationName = row.value(QStringLiteral("nomStation")).toString().trimmed();
        assignment.type = row.value(QStringLiteral("type")).toString().trimmed();
        assignment.model = row.value(QStringLiteral("modele")).toString().trimmed();
        assignment.location = row.value(QStringLiteral("emplacement")).toString().trimmed();
        assignment.equipmentName = row.value(QStringLiteral("nomEquipement")).toString().trimmed();
        if (version == 1 && assignment.equipmentName.isEmpty()) {
            assignment.equipmentName = assignment.model.isEmpty() ? assignment.type : assignment.model;
            if (!assignment.location.isEmpty())
                assignment.equipmentName += QStringLiteral(" — ") + assignment.location;
        }
        assignment.status = row.value(QStringLiteral("etat")).toString().trimmed();
        assignment.assignedAt = row.value(QStringLiteral("dateAffectation")).toString().trimmed();

        if (assignment.stationName.isEmpty() || assignment.equipmentName.isEmpty() || assignment.type.isEmpty()) {
            if (error)
                *error = QStringLiteral("Chaque affectation doit contenir le nom de la station, le nom "
                                        "de l'équipement et son type.");
            return false;
        }
        for (const LocalAssignment &existing : loaded) {
            if (existing.equipmentName.compare(assignment.equipmentName, Qt::CaseInsensitive) == 0) {
                if (version == 1) {
                    const QString baseName = assignment.equipmentName;
                    int suffix = 2;
                    do {
                        assignment.equipmentName = QStringLiteral("%1 (%2)").arg(baseName).arg(suffix++);
                    } while (std::any_of(loaded.cbegin(), loaded.cend(), [&](const LocalAssignment &item) {
                        return item.equipmentName.compare(assignment.equipmentName, Qt::CaseInsensitive) == 0;
                    }));
                    break;
                }
                if (error)
                    *error = QStringLiteral("Le nom d'équipement %1 apparaît plusieurs fois dans le fichier.")
                                 .arg(assignment.equipmentName);
                return false;
            }
        }
        if (assignment.status.isEmpty())
            assignment.status = QString::fromUtf8("Disponible");
        if (assignment.assignedAt.isEmpty())
            assignment.assignedAt = QDateTime::currentDateTime().toString(Qt::ISODate);
        loaded.append(assignment);
    }

    *assignments = loaded;
    if (error)
        error->clear();
    return true;
}

QLabel *makeLabel(const QString &text, const QString &role = QString())
{
    auto *result = new QLabel(text);
    if (!role.isEmpty())
        result->setProperty("role", role);
    return result;
}

QPushButton *makeButton(const QString &text, bool primary = false)
{
    auto *result = new QPushButton(text);
    result->setProperty("primary", primary);
    result->setMinimumHeight(42);
    return result;
}

void showFileError(QWidget *parent, const QString &message)
{
    QMessageBox::critical(parent, QString::fromUtf8("Affectations locales"), message);
}
}

void showLocalEquipmentAssignments(QWidget *parent, const QVector<StationRecord> &stations)
{
    QVector<LocalAssignment> assignments;
    QString error;
    if (!loadAssignments(&assignments, &error)) {
        showFileError(parent, error);
        return;
    }

    const QString path = assignmentFilePath();
    QDialog dialog(parent);
    dialog.setWindowTitle(QString::fromUtf8("Affectations station – équipement (fichier local)"));
    dialog.resize(1080, 720);
    dialog.setMinimumSize(850, 600);

    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(18, 16, 18, 14);
    layout->setSpacing(10);
    layout->addWidget(makeLabel(QString::fromUtf8("Affectations locales"), "pageTitle"));

    auto *subtitle = makeLabel(QString::fromUtf8(
        "Associez chaque équipement à une station. Les ajouts, modifications et suppressions sont "
        "enregistrés dans un fichier JSON local, sans écriture dans la base de données."), "subtitle");
    subtitle->setWordWrap(true);
    layout->addWidget(subtitle);

    auto *pathLabel = makeLabel(QString::fromUtf8("Fichier : %1").arg(path), "muted");
    pathLabel->setWordWrap(true);
    pathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(pathLabel);

    auto *formGroup = new QGroupBox(QString::fromUtf8("Nouvelle affectation / modification"));
    auto *form = new QGridLayout(formGroup);
    form->setContentsMargins(12, 10, 12, 10);
    form->setHorizontalSpacing(10);
    form->setVerticalSpacing(8);

    auto *stationPicker = new QComboBox;
    stationPicker->setMinimumHeight(40);
    stationPicker->addItem(QString::fromUtf8("Choisir une station pour remplir les champs…"), QString());

    QVector<StationRecord> orderedStations = stations;
    std::sort(orderedStations.begin(), orderedStations.end(), [](const StationRecord &a, const StationRecord &b) {
        return QString::compare(a.name, b.name, Qt::CaseInsensitive) < 0;
    });
    for (const StationRecord &station : orderedStations) {
        if (station.name.trimmed().isEmpty())
            continue;
        if (stationPicker->findData(station.name.trimmed(), Qt::UserRole, Qt::MatchFixedString) >= 0)
            continue;
        stationPicker->addItem(station.name.trimmed(), station.name.trimmed());
        stationPicker->setItemData(stationPicker->count() - 1, station.name.trimmed(), Qt::UserRole + 1);
    }

    auto *stationNameEdit = new QLineEdit;
    stationNameEdit->setPlaceholderText(QString::fromUtf8("Nom de la station"));
    auto *equipmentNameEdit = new QLineEdit;
    equipmentNameEdit->setPlaceholderText(QString::fromUtf8("Nom unique de l'équipement"));
    // Type : liste de types connus (modifiable pour en saisir un autre).
    auto *typeEdit = new QComboBox;
    typeEdit->setEditable(true);
    typeEdit->setMinimumHeight(40);
    typeEdit->addItems({QStringLiteral("Weather Station"), QStringLiteral("Anemometer"),
                        QStringLiteral("Rain Gauge"), QStringLiteral("Pyranometer"),
                        QStringLiteral("Barometer"), QStringLiteral("Sky Camera")});
    typeEdit->lineEdit()->setPlaceholderText(QString::fromUtf8("Choisir ou saisir un type"));
    typeEdit->setCurrentIndex(-1);
    typeEdit->setCurrentText(QString());
    equipmentNameEdit->setPlaceholderText(QString::fromUtf8("Rempli automatiquement : type — modèle — emplacement"));
    // Modèle et emplacement : listes de valeurs connues (modifiables pour en saisir une autre).
    const QStringList knownTypes = {QStringLiteral("Weather Station"), QStringLiteral("Anemometer"),
                                    QStringLiteral("Rain Gauge"), QStringLiteral("Pyranometer"),
                                    QStringLiteral("Barometer"), QStringLiteral("Sky Camera")};
    const QStringList knownModels = {QStringLiteral("Vaisala WXT536"), QStringLiteral("WindMaster Pro"),
                                     QStringLiteral("RG-200"), QStringLiteral("SMP10"),
                                     QStringLiteral("PTB110"), QStringLiteral("SkyCam 4K")}; // même ordre que knownTypes
    auto *modelEdit = new QComboBox;
    modelEdit->setEditable(true);
    modelEdit->setMinimumHeight(40);
    modelEdit->addItems(knownModels);
    modelEdit->setCurrentIndex(-1);
    modelEdit->setCurrentText(QString());
    modelEdit->lineEdit()->setPlaceholderText(QString::fromUtf8("Choisir ou saisir un modèle"));
    auto *locationEdit = new QComboBox;
    locationEdit->setEditable(true);
    locationEdit->setMinimumHeight(40);
    locationEdit->addItems({QStringLiteral("North tower, rooftop"), QStringLiteral("Mast 2, 10 m"),
                            QStringLiteral("Open field, east"), QStringLiteral("Solar platform"),
                            QStringLiteral("Instrument shelter"), QStringLiteral("Camera mast"),
                            QStringLiteral("Warehouse, shelf A"), QStringLiteral("Warehouse, shelf B")});
    locationEdit->setCurrentIndex(-1);
    locationEdit->setCurrentText(QString());
    locationEdit->lineEdit()->setPlaceholderText(QString::fromUtf8("Choisir ou saisir un emplacement"));
    auto *statusPicker = new QComboBox;
    statusPicker->addItems({QString::fromUtf8("Disponible"), QString::fromUtf8("Maintenance"),
                            QString::fromUtf8("Hors ligne")});
    statusPicker->setMinimumHeight(40);

    form->addWidget(makeLabel(QString::fromUtf8("Choisir dans la liste")), 0, 0);
    form->addWidget(stationPicker, 0, 1, 1, 3);
    form->addWidget(makeLabel(QString::fromUtf8("Nom station *")), 1, 0);
    form->addWidget(stationNameEdit, 1, 1, 1, 3);
    form->addWidget(makeLabel(QString::fromUtf8("Nom équipement *")), 2, 0);
    form->addWidget(equipmentNameEdit, 2, 1);
    form->addWidget(makeLabel(QString::fromUtf8("Type *")), 2, 2);
    form->addWidget(typeEdit, 2, 3);
    form->addWidget(makeLabel(QString::fromUtf8("Modèle")), 3, 0);
    form->addWidget(modelEdit, 3, 1);
    form->addWidget(makeLabel(QString::fromUtf8("Emplacement")), 3, 2);
    form->addWidget(locationEdit, 3, 3);
    form->addWidget(makeLabel(QString::fromUtf8("État")), 4, 0);
    form->addWidget(statusPicker, 4, 1);
    layout->addWidget(formGroup);

    auto *table = new QTableWidget(0, 6);
    table->setObjectName("stationsTable");
    table->setHorizontalHeaderLabels({QString::fromUtf8("Station"), QString::fromUtf8("Équipement"),
                                      QString::fromUtf8("Type"), QString::fromUtf8("Modèle"),
                                      QString::fromUtf8("Emplacement"), QString::fromUtf8("État")});
    table->verticalHeader()->hide();
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->horizontalHeader()->setFixedHeight(40);
    table->verticalHeader()->setDefaultSectionSize(42);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setShowGrid(false);
    layout->addWidget(table, 1);

    auto *actions = new QHBoxLayout;
    auto *openFile = makeButton(QString::fromUtf8("Ouvrir le fichier"));
    auto *reloadFile = makeButton(QString::fromUtf8("Actualiser"));
    auto *add = makeButton(QString::fromUtf8("+  Ajouter"), true);
    auto *update = makeButton(QString::fromUtf8("Modifier"));
    auto *remove = makeButton(QString::fromUtf8("Supprimer"));
    auto *close = makeButton(QString::fromUtf8("Fermer"));
    update->setEnabled(false);
    remove->setEnabled(false);
    actions->addWidget(openFile);
    actions->addWidget(reloadFile);
    actions->addStretch();
    actions->addWidget(add);
    actions->addWidget(update);
    actions->addWidget(remove);
    actions->addWidget(close);
    layout->addLayout(actions);

    bool nameManual = false;
    auto clearForm = [&] {
        nameManual = false;
        stationPicker->setCurrentIndex(0);
        stationNameEdit->clear();
        equipmentNameEdit->clear();
        typeEdit->setCurrentText(QString());
        modelEdit->setCurrentText(QString());
        locationEdit->setCurrentText(QString());
        statusPicker->setCurrentIndex(0);
        table->clearSelection();
        update->setEnabled(false);
        remove->setEnabled(false);
    };

    auto fillTable = [&] {
        const QSignalBlocker blocker(table);
        table->setRowCount(0);
        for (int index = 0; index < assignments.size(); ++index) {
            const LocalAssignment &assignment = assignments[index];
            const int row = table->rowCount();
            table->insertRow(row);
            const QString values[] = {assignment.stationName, assignment.equipmentName,
                                      assignment.type, assignment.model, assignment.location,
                                      assignment.status};
            for (int column = 0; column < 6; ++column) {
                auto *item = new QTableWidgetItem(values[column]);
                item->setData(Qt::UserRole, index);
                item->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft);
                table->setItem(row, column, item);
            }
        }
        clearForm();
    };

    auto fillFormFromSelection = [&] {
        const int row = table->currentRow();
        const QTableWidgetItem *item = row >= 0 ? table->item(row, 0) : nullptr;
        const bool selected = item != nullptr;
        update->setEnabled(selected);
        remove->setEnabled(selected);
        if (!selected)
            return;

        const int index = item->data(Qt::UserRole).toInt();
        if (index < 0 || index >= assignments.size())
            return;
        const LocalAssignment &assignment = assignments[index];
        nameManual = true; // garder le nom enregistré tel quel
        int stationIndex = stationPicker->findData(assignment.stationName, Qt::UserRole, Qt::MatchFixedString);
        if (stationIndex < 0) {
            stationPicker->addItem(QStringLiteral("%1 (fichier local)").arg(assignment.stationName),
                                   assignment.stationName);
            stationPicker->setItemData(stationPicker->count() - 1, assignment.stationName, Qt::UserRole + 1);
            stationIndex = stationPicker->count() - 1;
        }
        stationPicker->setCurrentIndex(stationIndex);
        stationNameEdit->setText(assignment.stationName);
        equipmentNameEdit->setText(assignment.equipmentName);
        typeEdit->setCurrentText(assignment.type);
        modelEdit->setCurrentText(assignment.model);
        locationEdit->setCurrentText(assignment.location);
        const int statusIndex = statusPicker->findText(assignment.status, Qt::MatchFixedString);
        statusPicker->setCurrentIndex(statusIndex < 0 ? 0 : statusIndex);
    };

    auto readForm = [&](LocalAssignment *assignment) -> bool {
        if (!assignment)
            return false;
        assignment->stationName = stationNameEdit->text().trimmed();
        assignment->equipmentName = equipmentNameEdit->text().trimmed();
        assignment->type = typeEdit->currentText().trimmed();
        assignment->model = modelEdit->currentText().trimmed();
        assignment->location = locationEdit->currentText().trimmed();
        assignment->status = statusPicker->currentText();

        if (assignment->stationName.isEmpty() || assignment->equipmentName.isEmpty() ||
            assignment->type.isEmpty()) {
            QMessageBox::warning(&dialog, QString::fromUtf8("Champs obligatoires"),
                                 QString::fromUtf8("Remplissez le nom de la station, le nom de l'équipement et son type."));
            return false;
        }
        return true;
    };

    auto duplicateEquipment = [&](const QString &equipmentName, int exceptIndex) {
        for (int i = 0; i < assignments.size(); ++i) {
            if (i != exceptIndex && assignments[i].equipmentName.compare(equipmentName, Qt::CaseInsensitive) == 0)
                return true;
        }
        return false;
    };

    // Le nom de l'équipement se compose tout seul (type — modèle — emplacement) tant qu'il n'est pas saisi à la main.
    auto composeName = [&] {
        if (nameManual)
            return;
        QStringList parts;
        for (const QString &part : {typeEdit->currentText().trimmed(), modelEdit->currentText().trimmed(),
                                    locationEdit->currentText().trimmed()})
            if (!part.isEmpty())
                parts << part;
        equipmentNameEdit->setText(parts.join(QStringLiteral(" — ")));
    };
    QObject::connect(equipmentNameEdit, &QLineEdit::textEdited, &dialog, [&](const QString &) { nameManual = true; });
    QObject::connect(typeEdit, &QComboBox::currentTextChanged, &dialog, [&](const QString &) { composeName(); });
    QObject::connect(modelEdit, &QComboBox::currentTextChanged, &dialog, [&](const QString &) { composeName(); });
    QObject::connect(locationEdit, &QComboBox::currentTextChanged, &dialog, [&](const QString &) { composeName(); });
    // Choisir un type propose automatiquement son modèle habituel.
    QObject::connect(typeEdit, &QComboBox::currentTextChanged, &dialog, [&](const QString &typeText) {
        const int index = knownTypes.indexOf(typeText.trimmed());
        if (index >= 0 && !nameManual)
            modelEdit->setCurrentText(knownModels.value(index));
    });
    QObject::connect(stationPicker, qOverload<int>(&QComboBox::currentIndexChanged), &dialog,
                     [stationPicker, stationNameEdit](int index) {
        if (index < 0 || stationPicker->itemData(index).toString().isEmpty())
            return;
        stationNameEdit->setText(stationPicker->itemData(index, Qt::UserRole + 1).toString());
    });
    QObject::connect(table, &QTableWidget::itemSelectionChanged, &dialog, fillFormFromSelection);
    QObject::connect(add, &QPushButton::clicked, &dialog, [&] {
        LocalAssignment assignment;
        if (!readForm(&assignment))
            return;
        if (duplicateEquipment(assignment.equipmentName, -1)) {
            QMessageBox::warning(&dialog, QString::fromUtf8("Équipement déjà affecté"),
                                 QString::fromUtf8("Ce nom d'équipement existe déjà dans le fichier local."));
            return;
        }
        assignment.assignedAt = QDateTime::currentDateTime().toString(Qt::ISODate);
        QVector<LocalAssignment> updated = assignments;
        updated.append(assignment);
        if (!saveAssignments(updated, &error)) {
            showFileError(&dialog, error);
            return;
        }
        assignments = updated;
        fillTable();
    });
    QObject::connect(update, &QPushButton::clicked, &dialog, [&] {
        const int row = table->currentRow();
        const QTableWidgetItem *item = row >= 0 ? table->item(row, 0) : nullptr;
        if (!item)
            return;
        const int index = item->data(Qt::UserRole).toInt();
        if (index < 0 || index >= assignments.size())
            return;
        LocalAssignment edited = assignments[index];
        if (!readForm(&edited))
            return;
        if (duplicateEquipment(edited.equipmentName, index)) {
            QMessageBox::warning(&dialog, QString::fromUtf8("Équipement déjà affecté"),
                                 QString::fromUtf8("Ce nom d'équipement est déjà utilisé dans le fichier local."));
            return;
        }
        QVector<LocalAssignment> updated = assignments;
        updated[index] = edited;
        if (!saveAssignments(updated, &error)) {
            showFileError(&dialog, error);
            return;
        }
        assignments = updated;
        fillTable();
    });
    QObject::connect(remove, &QPushButton::clicked, &dialog, [&] {
        const int row = table->currentRow();
        const QTableWidgetItem *item = row >= 0 ? table->item(row, 0) : nullptr;
        if (!item)
            return;
        const int index = item->data(Qt::UserRole).toInt();
        if (index < 0 || index >= assignments.size())
            return;
        const LocalAssignment assignment = assignments[index];
        if (QMessageBox::question(&dialog, QString::fromUtf8("Supprimer l'affectation"),
                                  QString::fromUtf8("Retirer %1 de la station %2 du fichier local ?")
                                      .arg(assignment.equipmentName, assignment.stationName)) != QMessageBox::Yes)
            return;
        QVector<LocalAssignment> updated = assignments;
        updated.removeAt(index);
        if (!saveAssignments(updated, &error)) {
            showFileError(&dialog, error);
            return;
        }
        assignments = updated;
        fillTable();
    });
    QObject::connect(reloadFile, &QPushButton::clicked, &dialog, [&] {
        QVector<LocalAssignment> loaded;
        if (!loadAssignments(&loaded, &error)) {
            showFileError(&dialog, error);
            return;
        }
        assignments = loaded;
        fillTable();
    });
    QObject::connect(openFile, &QPushButton::clicked, &dialog, [&] {
        if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
            QMessageBox::warning(&dialog, QString::fromUtf8("Ouverture du fichier"),
                                 QString::fromUtf8("Le fichier ne peut pas être ouvert automatiquement : %1").arg(path));
    });
    QObject::connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);

    fillTable();
    dialog.exec();
}
