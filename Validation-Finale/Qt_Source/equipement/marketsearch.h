#pragma once
#include "equipmentdata.h"
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QProgressDialog>
#include <QRegularExpression>
#include <QSet>
#include <QTextDocumentFragment>
#include <QTimer>
#include <QUrlQuery>
#include <algorithm>

namespace EquipmentMarket {
struct MarketOffer {
    QString title;
    QString retailer;
    QString price;
    QString snippet;
    QUrl url;
    QString description;
    QString match;
    QString check;
    QString contact;
    qint64 millimes=0;
    int fit=1;
    bool available=false;
    QString api;
    QUrl contactUrl;
    QStringList branches;
    bool orderable=false;
    QUrl requestUrl;
    QJsonObject product;
};

struct MarketSearchResult {
    QVector<MarketOffer> offers;
    QString query;

    QStringList failed;
    QString checkedAt;
};


inline QString normalizeMarketText(QString value)
{
    value=value.normalized(QString::NormalizationForm_D).toCaseFolded();
    value.remove(QRegularExpression(QStringLiteral("[^\\p{L}\\p{N}]+")));
    return value;
}

// Match the use of the device before comparing prices. No model is inferred from a brand alone.
enum class Use { Surveillance, Sky, CameraBoard, Weather, Rain, Wet, Wind, Rotation,
                 Pressure, Solar, Display, Climate, BackupBattery, General, Unknown };

struct Profile {
    Use use = Use::Unknown;
    QString label, reference, brand, spec, type, purpose, unit, requirements;
    QStringList terms;
};
inline QString words(QString v) {
    v=v.normalized(QString::NormalizationForm_D).toCaseFolded();
    v.remove(QRegularExpression("[\\p{Mn}]"));
    return v.replace(QRegularExpression("[^\\p{L}\\p{N}]+")," ").simplified();
}
inline bool has(const QString &s, const char *pattern) {
    return QRegularExpression(QString::fromLatin1(pattern)).match(s).hasMatch();
}
inline QString capture(const QString &s,const char *pattern) {
    return QRegularExpression(QString::fromLatin1(pattern)).match(s).captured();
}

// Suppliers spell the same character layout as 1602, 16x2 or 2*16.
inline QStringList lcdFormats(QString value){
    value=value.toLower().replace(QChar(0x00d7),'x').replace('*','x');
    QStringList formats;
    if(has(value,R"((?<!\d)(1602|16\s*x\s*2|2\s*x\s*16)(?!\d))"))formats<<"1602";
    if(has(value,R"((?<!\d)(2004|20\s*x\s*4|4\s*x\s*20)(?!\d))"))formats<<"2004";
    return formats;
}

inline Profile profileFor(const EquipmentRecord &r) {
    Profile p;
    const auto suffix=QRegularExpression(R"( \[([^\[\]]+)\]$)").match(r.model);
    p.requirements=suffix.captured(1);
    const QString modelName=suffix.hasMatch()?r.model.left(suffix.capturedStart()):r.model;
    const QString m=words(modelName), k=normalizeMarketText(modelName);
    p.type=words(r.type);
    p.purpose=words(r.intendedUse);
    p.unit=words(r.unit);
    p.spec=words(r.model)+" "+p.purpose;
    p.brand=capture(m,R"(\b(imou|tapo|ezviz|hikvision|dahua|reolink|uniview|hilook|vigi)\b)");
    auto set=[&](Use use,QString label,QString term){p.use=use;p.label=label;p.terms<<term;};
    const auto intent=p.purpose;
    // The device family sets the search boundary. Use the model to refine it.
    const bool automatic=intent.isEmpty();
    const bool legacy=automatic && (p.type=="weather station" || p.type.isEmpty());
    const bool camera=p.type.contains("camera") || (legacy && (!p.brand.isEmpty() || m.contains("camera")));
    if(has(p.type,R"(^(battery|backup battery|batterie|batterie de secours)$)") &&
       (automatic || has(intent,R"(^(backup power|backup|secours|alimentation de secours)\b)"))){
        set(Use::BackupBattery,"Backup battery","batterie de secours");
        p.terms<<"batterie onduleur"<<"batterie plomb"<<"batterie";
        p.spec=r.model+" / "+r.intendedUse+" / "+r.unit;
    }else if(p.type=="lcd display" || p.type=="lcd" || p.type=="ecran lcd" || p.type=="afficheur lcd" ||
       (legacy && (r.serialNumber=="LCD-1602" || has(k,"^lcd|^1602|^2004")))){
        if(!lcdFormats(r.intendedUse).isEmpty())p.spec=intent;
        set(Use::Display,"LCD display","LCD");
    }else if(camera){
        if(intent=="camera module" || (automatic && p.type!="security camera" && has(k,"ov[0-9]{4}|esp32cam|raspberrypi|cameramodule|modulecamera")))
            set(Use::CameraBoard,"Camera module","module camera");
        else if(intent=="sky observation" || (automatic && p.type!="security camera" &&
                (has(k,"allsky|skycamera|cloudcamera|cameraciel") || (p.type=="sky camera" && p.brand.isEmpty()))))
            set(Use::Sky,"Sky observation","all sky");
        else set(Use::Surveillance,"Video surveillance","caméra surveillance");
    }else if(p.type=="thermo hygrometer" || (p.type=="weather station" && intent=="temperature and humidity") ||
             (legacy && (r.serialNumber=="AR-DHT11" || has(k,"dht(11|21|22)|sht[0-9]|aht[0-9]|am2302"))))
        set(Use::Climate,"Temperature and humidity",has(k,"sht|aht")?"température humidité":"DHT");
    else if(p.type=="rain detector" || (p.type=="rain gauge" && (intent=="rain detection" ||
            (automatic && (normalizeMarketText(r.unit)=="ouinon" || has(k,"mhrd|yl83"))))) ||
            (legacy && (r.serialNumber=="AR-MH-RD" || has(k,"mhrd|yl83|raindetect|rainsensor|capteurdepluie"))))
        set(Use::Wet,"Rain detection","pluie");
    else if(p.type=="rotation sensor" || (p.type=="anemometer" && (intent=="rotation speed" ||
            (automatic && (p.unit=="rpm" || k.contains("rpm"))))) ||
            (legacy && (r.serialNumber=="AR-RPM" || has(k,"rpm|rotationsensor|tachymet"))))
        set(Use::Rotation,"Rotation / pulses","capteur de vitesse");
    else if(p.type=="weather station") set(Use::Weather,"Weather station","station météo");
    else if(p.type=="rain gauge") set(Use::Rain,"Rainfall amount","pluviomètre");
    else if(p.type=="anemometer") set(Use::Wind,"Wind speed","anémomètre");
    else if(p.type=="barometer") set(Use::Pressure,"Atmospheric pressure","baromètre");
    else if(p.type=="pyranometer") set(Use::Solar,"Solar irradiance","pyranomètre");
    else if(auto kind=kindFor(r.type))set(Use::General,r.type,kind->term);
    else if(!p.type.isEmpty())set(Use::General,r.type,r.type.simplified());
    if(p.use==Use::Unknown)return p;
    if(p.use==Use::General)p.spec=r.model+" / "+r.intendedUse;
    if(p.use==Use::General && !intent.isEmpty() && usesFor(r.type).size()!=1)
        p.terms<<p.terms.first()+" "+r.intendedUse;
    if(p.use==Use::General&&intent.isEmpty()&&usesFor(r.type).size()==1)p.purpose=words(usesFor(r.type).first());
    auto ref=QRegularExpression(R"(\b(?:ipc[-_][a-z0-9-]+|[a-z]{1,10}[-_]?\d{2,}[a-z0-9_-]*|[ct]\d{2,}[a-z]*)\b)",QRegularExpression::CaseInsensitiveOption).match(modelName).captured();
    if(ref.isEmpty() && p.use==Use::Surveillance)
        ref=capture(m,R"(\b(?:ranger|bullet|cruiser|cell|rex|turret|dome|argus|duo) [a-z0-9]+\b)");
    if(ref.isEmpty() && m.size()>=3 && m.size()<=40 && m!=p.brand && m!=words(p.label) && m!=words(r.type) && has(m,"[a-z]") && has(m,"[0-9]"))
        ref=modelName.simplified();
    if(p.use==Use::Display){
        auto layouts=lcdFormats(r.intendedUse);
        if(layouts.isEmpty())layouts=lcdFormats(r.model);
        if(layouts.size()==1)ref=layouts.first();
        else if(ref.isEmpty() && has(m,R"(^\d{3,12}$)"))ref=m;
        p.terms=QStringList{"LCD"};
        if(layouts.isEmpty() || layouts.contains("1602"))p.terms<<"1602";
        if(layouts.isEmpty() || layouts.contains("2004"))p.terms<<"2004";
    }
    if(p.use==Use::Wet && k.contains("mhrd"))ref="MH-RD";
    if(p.use==Use::Climate && ref.isEmpty() && r.serialNumber=="AR-DHT11")ref="DHT11";
    p.reference=words(ref);
    if(p.use==Use::Surveillance && !p.brand.isEmpty())p.terms.prepend(p.brand);
    if(ref.isEmpty() && p.use==Use::Surveillance && !p.brand.isEmpty() && m!=p.brand && m.size()<=40)p.terms.prepend(modelName.simplified());
    if(p.use==Use::General && ref.isEmpty() && m.size()>=3 && m!=p.type && m.size()<=40)p.terms.prepend(modelName.simplified());
    if(!ref.isEmpty() && !p.terms.contains(ref,Qt::CaseInsensitive))p.terms.prepend(ref);
    if(!p.requirements.isEmpty() && p.terms.size()<4)
        p.terms<<p.terms.first()+" "+p.requirements;
    p.terms.removeDuplicates();
    return p;
}

// Preserve decimals and units. A bare model number is neither voltage nor capacity.
struct BatteryRatings {
    double volts=0, ah=0;
    explicit BatteryRatings(const QString &text){
        static const QRegularExpression re(R"((?<![\d.,])(\d+(?:[.,]\d+)?)\s*(mah|ah|vdc|volts?|v)(?![a-z]))",
                                           QRegularExpression::CaseInsensitiveOption);
        auto it=re.globalMatch(text);
        while(it.hasNext()){
            const auto m=it.next();
            const auto unit=m.captured(2).toLower();
            const double value=m.captured(1).replace(',','.').toDouble();
            if(unit.startsWith('v'))volts=value;
            else ah=unit=="mah"?value/1000.0:value;
        }
    }
};
inline bool matchBackupBattery(const Profile &p, MarketOffer &o,const QString &title,const QString &details){
    // Require a battery as the product itself, not a product containing a battery.
    if(!has(title,R"(^(?:(?:pack de|backup|ups|agm|vrla|sla|rechargeable|sealed|lead acid|12v|6v|24v) )*(?:batterie|battery)\b)"))return false;
    if(has(title,R"(\b(support|cale|chargeur|charger|indicateur|indicator|testeur|tester|boitier|module|cable|porte|holder|case|bms|carte|adaptateur|convertisseur|pince|niveau|tp4056|ordinateur|portable|laptop|pc|smartphone|iphone|telephone|drone|visseuse|perceuse|outillage|moto|voiture|demarrage|auto|vehicule|externe|powerbank|alarme|alarm|sirene|incendie|centrale|airsoft|18650|lipo|station de charge)\b)"))return false;
    const BatteryRatings wanted(p.spec), offered(o.title);
    if(!offered.volts || !offered.ah || (wanted.volts && wanted.volts!=offered.volts) ||
       (wanted.ah && wanted.ah!=offered.ah))return false;
    const auto evidence=title+" "+details;
    const bool backup=has(evidence,R"(\b(secours|onduleurs?|ups|backup|back up|standby|stand by|alimentation sans interruption)\b)");
    const bool stationary=has(title,R"(\b(agm|vrla|sla|plomb|acid|acide|gel|etanche|sealed)\b)");
    if(!backup && !stationary)return false;
    for(const QString &chemistry:QStringList{"agm","vrla","gel","lifepo4","lithium","plomb"})
        if(words(p.spec).split(' ').contains(chemistry) && !evidence.split(' ').contains(chemistry))return false;
    o.fit=backup?1:2;
    o.match=backup?"Backup battery":"Verify backup use";
    o.check=backup?"Backup use listed. ":"Backup use not confirmed by seller. ";
    o.check+="Verify voltage (V), capacity (Ah), chemistry, charger, dimensions and terminals for the station.";
    return true;
}

// Ignore French linking words only when comparing product families.
// Keep full words for capabilities, e.g. CO vs CO2 and PM1 vs PM10.
inline QString familyWords(QString text){
    static const QRegularExpression links(R"(\b(de|du|des|d|l|le|la|les|of|the)\b)");
    return text.replace(links," ").simplified();
}
inline bool familyMatches(const Profile &p,const QString &title,const QString &details){
    const auto *kind=kindFor(p.type);
    const auto key=familyWords(p.type);
    const QString name=familyWords(title);
    const QString evidence=title+" "+details;
    const auto contains=[](const QString &text,const QString &phrase){
        return !phrase.isEmpty() && (" "+text+" ").contains(" "+phrase+" ");
    };
    QStringList families{key};
    if(kind)families<<familyWords(words(kind->term));
    static const QMap<QString,QStringList> synonyms{
        {"temperature sensor",{"sonde temperature"}},
        {"water level sensor",{"sonde niveau eau"}},
        {"tensiometer",{"tensiometre pour sol"}},
        {"gas sensor",{"detecteur gaz","sonde gaz"}},
        {"air quality monitor",{"analyseur air","moniteur qualite air"}},
        {"controller",{"controleur affichage","display controller","controleur acquisition"}},
        {"charge controller",{"regulateur charge solaire","controleur charge solaire"}},
        {"lightning detector",{"detecteur foudre"}},
        {"soil moisture sensor",{"sonde humidite sol"}},
        {"humidity sensor",{"sonde humidite"}},
        {"data logger",{"datalogger"}},
        {"weatherproof enclosure",{"boitier etanche"}}
    };
    families.append(synonyms.value(p.type));
    int start=-1;
    for(const auto &family:families){
        if(!contains(name,family))continue;
        const int pos=(" "+name+" ").indexOf(" "+family+" ");
        if(start<0 || pos<start)start=pos;
    }
    if(start<0)return false;
    const QString prefix=name.left(start);
    if(has(prefix,R"(\b(pour|for|avec|with|support|fixation|boitier|cale|holder|housse|adaptateur|chargeur|indicateur|testeur|cable|connecteur|piece|accessoire|protection|etui|kit|pack|relais|convertisseur|nettoyant|ecran|lampe|projecteur|camera|telephone|montre|disque|routeur|piles?|logiciel)\b)"))return false;
    if(has(p.type,"soil moisture sensor|soil temperature sensor|water level sensor|snow depth sensor|leaf wetness sensor|dew point sensor|present weather sensor") &&
       !has(title,R"(\b(sonde|capteur|sensor|probe|detecteur)\b)"))return false;
    if(p.type=="soil heat flux plate" && !has(title,"plaque|plate"))return false;
    if(p.type=="air quality monitor" && (!has(title,"moniteur|monitor|capteur|analyseur|detecteur|mesure") || has(title,"purificateur|filtre|humidificateur")))return false;
    if(p.type=="infrared thermometer" && has(evidence,R"(\b(medical\w*|frontal\w*|corporel\w*|fievre|bebe|ut30h|ut305r|ut300r)\b)"))return false;
    if(p.type=="tensiometer" && !has(evidence,R"(\b(sol|soil|irrigation)\b)"))return false;
    if(p.type=="ultrasonic anemometer" && !has(evidence,"direction|girouette"))return false;
    if(p.type=="par sensor" && !has(evidence,R"(\b(par sensor|photosynth\w*|ppfd|quantique)\b)"))return false;
    if(p.type=="solar panel" && (!has(title,R"(\d+ ?(w|wc|wp|watts?|v)\b)") || has(title,"lampe|kit|projecteur|chargeur|camera|eclairage")))return false;
    if(p.type=="power supply" && (!has(title,R"(\d+ ?(v|vdc|volts?)\b)") ||
       !has(title,R"(\b(dc|cc|vdc|decoupage|continu|regulated)\b|\d+ ?a\b)") ||
       has(title,"capteur|diesel|injecteur|raspberry|ordinateur|convertisseur|module|imprimante|pc portable|kria|emplacement|batterie|nettoyant|laboratoire|atx|reglable")))return false;
    if(p.type=="tripod" && !has(evidence,R"(\b(instruments?|mesure|meteo|station|survey|measurement|meteorologique)\b)"))return false;
    if(p.type=="radiation shield" && !has(evidence,"radiation|rayonnement|solaire|solar|sonde|capteur"))return false;
    if(p.type=="weatherproof enclosure" && has(title,"prise|disjoncteur|piscine|multiprise"))return false;
    if(p.type=="surge protector" && has(title,"multiprise|rallonge"))return false;
    if(p.type=="wind vane" && has(title,"decoration|decorative|toiture"))return false;
    if(p.type=="temperature sensor" && has(title,"max44009|luxmetre|luminosite"))return false;
    if(p.type=="antenna" && has(title,R"(\b(tv|television|tnt|parabolique|module|amplificateur|amplifier|auto|shield|recepteur|receiver)\b)"))return false;

    if(p.purpose.isEmpty())return true;
    const auto uses=usesFor(p.type);
    if(uses.size()==1 && words(uses.first())==p.purpose)return true;
    static const QMap<QString,QStringList> capabilities{
        {"soil temperature",{"sol","soil"}},{"water temperature",{"eau","water"}},
        {"air temperature",{"air","ambiante"}},{"surface temperature",{"surface"}},
        {"4g telemetry",{"4g","lte"}},{"gsm telemetry",{"gsm"}},{"lora telemetry",{"lora"}},
        {"wi fi",{"wifi"}},{"radio link",{"radio","uhf","vhf","lora"}},
        {"gnss reception",{"gnss","gps"}},{"display control",{"affichage","display controller"}},
        {"data acquisition",{"acquisition","daq"}},{"co2",{"dioxyde de carbone"}},
        {"co",{"monoxyde de carbone"}},{"o3",{"ozone"}},{"no2",{"dioxyde d azote"}},
        {"so2",{"dioxyde de soufre"}}
    };
    auto options=capabilities.value(p.purpose);
    options.append(p.purpose);
    for(const auto &option:options)if(contains(title,option))return true;
    // Do not infer a different gas or particle size from comparison text in a description.
    if(p.type=="gas sensor" || p.type=="particulate matter sensor")return false;
    for(const auto &option:options)if(contains(details,option))return true;
    return false;
}

// Explicit interface, protection and measurement limits must appear in supplier data.
inline bool satisfiesSpecs(const Profile &p,const MarketOffer &o){
    if(p.requirements.isEmpty())return true;
    const auto need=normalizeMarketText(p.requirements);
    const auto product=normalizeMarketText(o.title+" "+o.description.left(900));
    for(const QString &protocol:QStringList{"rs485","rs232","modbus","uart","i2c","poe","wifi","onvif","rtsp","420ma","lorawan","ethernet","spi","bluetooth","4g","zigbee"})
        if(need.contains(protocol) && !product.contains(protocol))return false;
    auto ip=capture(need,"ip[0-9]{2}");
    if(!ip.isEmpty() && !product.contains(ip))return false;
    static const QRegularExpression range(R"(([+-]?\d+(?:[.,]\d+)?)\s*°?\s*c?\s*(?:to|à|a|\.\.|-|…|/)\s*([+-]?\d+(?:[.,]\d+)?)\s*°?\s*c\b)",QRegularExpression::CaseInsensitiveOption);
    auto requested=range.match(p.requirements);
    if(requested.hasMatch()){
        auto supplied=range.match(o.title+" "+o.description.left(900));
        auto number=[](QString n){return n.replace(',','.').toDouble();};
        if(!supplied.hasMatch() || number(supplied.captured(1))>number(requested.captured(1)) ||
           number(supplied.captured(2))<number(requested.captured(2)))return false;
    }
    return true;
}

inline bool matchOffer(const Profile &p,MarketOffer &o){
    if(!satisfiesSpecs(p,o))return false;
    const QString title=words(o.title);
    const QString t=normalizeMarketText(title);
    const QString details=words(o.description.left(600));
    const QString model=words(o.product.value("reference").toString()+" "+o.product.value("sku").toString());
    const QString brand=words(o.product.value("manufacturer_name").toString());
    const QString identity=" "+title+" "+model+" ";
    const bool exact=!p.reference.isEmpty() && (identity.contains(" "+p.reference+" ") ||
        normalizeMarketText(model)==normalizeMarketText(p.reference));
    const bool sameBrand=!p.brand.isEmpty() && (" "+brand+identity).contains(" "+p.brand+" ");
    if(has(title,R"(\b(smartphone|smartwatch|detecteur de fumee|enceinte|radio reveil|reveil|porte cles|nettoyant|telephone portable|spare part|replacement part|piece de rechange|kit de reparation|housse|cables?|connecteurs?|testeur|tester|charger|adaptateur|accessoires?|accessory|coque|etui|fixation|bracket|holder)\b)"))return false;
    if(title.isEmpty() || (p.use!=Use::General && p.use!=Use::BackupBattery && has(title,R"(^(kit|lot|pack|accessoires?|boitier|support|adaptateur|nappe|cable|connecteur|alimentation|chargeur|batterie|fixation|telecommande|housse|etui|sac|pied|trepied|verre|plaque|coque|convertisseur|extension|relais|protection|lentille|objectif|carte memoire|memory card|disque dur|logiciel|license|licence|reparation|installation|service|panneau solaire)\b)")) ||
       (p.use!=Use::General && has(title,R"(\b(pour|for) (une? |la |les |votre |the )?(camera|station meteo|pluviometre|anemometre|barometre|pyranometre|capteur|lcd|imou|tapo|dht\w*)\b)"))) return false;
    o.fit=exact?0:sameBrand?1:2;
    o.match=exact?"Reference listed":sameBrand?"Same brand":"Candidate";
    switch(p.use){
    case Use::BackupBattery:return matchBackupBattery(p,o,title,details);
    case Use::Surveillance:{
        if(!has(title,R"(\b(cameras?|cam|webcam)\b)") ||
           has(t,"module|ov[0-9]{4}|raspberry|esp32|arduino|jetson|webcam|usb|csi|microscope|endoscope|voiture|dashcam|recul|sportcam|cameraaction|appareilphoto|babyphone|thermique|interphone|sonnette|enregistreur|videoprojecteur|projecteurir|carte[m]?emoire|micro[s]?dcard|factice|connecteur|imprimante|objectif|adaptateur|cable|nappe|boitier|supportcamera|lumiere|piecepour|kitcamera|dvr|nvr") ||
           has(title,R"(\b(smartphone|telephone|tablette|laptop|drone|pc portable|action cam|camera sport|mini camera espion|camera de chasse|ip phone|tv box)\b)"))return false;
        if(!has(t,"surveillance|security|cctv|cameraip|ipcamera|camera(4g|wifi|dome|bullet)|imou|ezviz|tapo|hikvision|dahua|reolink|hilook|uniview|vigi|camera(de)?securite") &&
           !has(words(o.product["category_name"].toString()),"surveillance|cctv"))return false;
        const QString specs=normalizeMarketText(p.spec), info=normalizeMarketText(title+" "+details);
        const QString evidence=words(title+" "+details);
        constexpr auto inside=R"(\b(indoor|interieure?s?|interne|inside)\b)";
        constexpr auto outside=R"(\b(outdoor|exterieure?s?|externe)\b)";
        const auto location=p.purpose.isEmpty()?p.spec:p.purpose;
        if(has(location,inside) && (!has(evidence,inside) || has(title,outside)))return false;
        if(has(location,outside) && ((!has(evidence,outside) && !has(evidence,R"(\bip ?6[5678]\b)")) || has(title,inside)))return false;
        for(auto item:QStringList{"wifi","poe","4g","ethernet","onvif","rtsp"})
            if(specs.contains(item) && !info.contains(item))return false;
        auto mp=capture(p.spec,R"(\b\d{1,2} mp\b|\b\d{1,2}mp\b)");
        if(!mp.isEmpty() && !has(info,("(?:^|[^0-9])"+normalizeMarketText(mp)).toLatin1().constData()))return false;
        o.check="Surveillance camera. Confirm installation, resolution, power, network and recorder support.";
        if(p.reference.isEmpty()) o.check.prepend("Exact model unknown. ");
        break;
    }
    case Use::Sky:
        if(!has(t,"allskycamera|cameraallsky|skycamera|cameraciel") || has(t,"module|accessoire|objectif"))return false;
        o.check="Confirm field of view, sky imaging software and weather protection.";break;
    case Use::CameraBoard:
        if(!has(t,"modulecamera|cameramodule|esp32cam|ov[0-9]{4}|cameraraspberry") || has(t,"support|cable|boitier"))return false;
        o.check="Check the board interface, pinout and firmware.";break;
    case Use::Climate:
        if(!has(t,"dht11|dht21|dht22|sht[0-9]|aht[0-9]|am2302") ||
           !has(t,"capteur|sensor|module|temperature|humidity|humidite") || has(t,"esp8266|esp32|kit|stationmeteo|shield|thermostat|relay"))return false;
        o.check="Temperature and humidity sensor. Check data protocol, supply, pinout and software support.";break;
    case Use::Wet:
        if(!has(t,"pluie|raindrop|rainsensor") || !has(t,"capteur|sensor|detecteur|mhrd|yl83") || has(t,"relais|microbit|pluviometre|essuieglace"))return false;
        o.check="Rain detection only. Verify analog/digital output and wet threshold.";break;
    case Use::Rain:
        if(!has(t,"pluviometre|raingauge") || has(t,"stationmeteo|capteurdepluie|detecteurdepluie"))return false;
        o.check="Confirm rainfall in mm, resolution, mounting and interface.";break;
    case Use::Wind:
        if(!has(t,"anemometre|anemometer|capteurdevitesseduvent") || t.contains("stationmeteo"))return false;
        o.check="Confirm wind range, m/s output, connector and outdoor mounting.";break;
    case Use::Rotation:
        if(!has(t,"tachymet|capteurdevitesse|capteurderotation|speedsensor|encodeurrotatif") ||
           !has(t,"rotation|rpm|optique|infra|lm393|h2010|tachymet|encodeur|\\dir") || has(t,"anemomet|air|vent|voiture"))return false;
        o.check="Confirm pulse output, pulses per revolution and mechanical fit.";break;
    case Use::Solar:
        if(!has(t,"pyranometre|pyranometer|solarirradiance|irradiancesolaire"))return false;
        o.check="Confirm spectral range, calibration and W/m² output.";break;
    case Use::Pressure:
        if(!has(t,"baromet|pressionatmospherique|barometric|bmp[0-9]|bme[0-9]") || has(t,"stationmeteo|pneus|pneu|manometre"))return false;
        o.check="Check atmospheric pressure range, hPa and interface.";break;
    case Use::Weather:
        if(!has(t,"stationmeteo|weatherstation|stationmeteorologique") || has(t,"sondepour|capteurpour|kitarduino"))return false;
        o.check="Confirm required probes, operating range, logging and data interface.";break;
    case Use::Display:{
        if(!t.contains("lcd") || has(t,"clavier|keypad|shield|adaptateur|convertisseur|cable|boitier|imprimante|telephone|smartphone|multimetre|support|boite|protecteur|tactil|bouton|ramps|reprap|controleur|backpack|pcf8574|tft|oled|graphique|pourafficheur|pourecran|avececran|avecafficheur|pourlcd|forlcd|sanslcd"))return false;
        const auto layouts=lcdFormats(o.title);
        const bool specified=p.reference=="1602" || p.reference=="2004";
        if(specified && !layouts.contains(p.reference))return false;
        if(layouts.isEmpty() && (!exact || !has(title,"afficheur|display|ecran")))return false;
        const bool variants=layouts.size()>1 || t.contains("0802");
        const auto src=normalizeMarketText(p.spec);
        const bool i2c=has(t,"i2c|iic");
        const bool parallel=src.contains("parallel");
        if((has(src,"i2c|iic") && !i2c) || (parallel && (i2c || t.contains("grove"))))return false;
        o.fit=specified && !variants?1:2;
        o.match=specified ? (variants?"Select LCD size":"LCD format match") : "LCD alternative";
        o.check=specified ? QString() : "Model fit unverified. Confirm rows and columns. ";
        if(variants)o.check+="Select the correct size on the seller's page. ";
        o.check+="Verify interface (parallel or I2C), pinout, voltage and controller before ordering.";
        break;
    }
    case Use::General:{
        if(!familyMatches(p,title,details))return false;
        o.match=exact?"Reference listed":"Candidate";
        if(has(p.type,"battery|power supply|solar panel|charge controller")){
            static const QRegularExpression rating(R"((?<![\d.,])(\d+(?:[.,]\d+)?)\s*(mah|ah|w|a|v)(?![a-z]))",QRegularExpression::CaseInsensitiveOption);
            const auto values=[](const QString &text){
                QMap<QString,double> result;
                auto it=rating.globalMatch(text);
                while(it.hasNext()){
                    const auto m=it.next();
                    result.insert(m.captured(2).toLower(),m.captured(1).replace(',','.').toDouble());
                }
                return result;
            };
            const auto required=values(p.spec),offered=values(o.title);
            for(auto it=required.cbegin();it!=required.cend();++it)
                if(!offered.contains(it.key()) || offered.value(it.key())!=it.value())return false;
        }
        o.check="Check the specified function, measurement range, units, connector and power requirements.";
        break;
    }
    default:return false;
    }
    const bool builtInUse=usesFor(p.type).contains(p.purpose,Qt::CaseInsensitive) ||
                          (p.use==Use::Climate && p.purpose=="temperature and humidity");
    if(!p.purpose.isEmpty() && p.use!=Use::General && !builtInUse &&
       !(p.use==Use::Display && (!lcdFormats(p.purpose).isEmpty() || p.purpose=="local display")) &&
       !(p.use==Use::Surveillance && has(p.purpose,"^(indoor surveillance|outdoor surveillance|video surveillance|surveillance (interieure|exterieure|interne|externe))$"))
        && !(" "+title+" "+details+" ").contains(" "+p.purpose+" "))return false;
    return true;
}
struct Shop {
    QString name,host,contact,contactPath;
    bool presta=false;
};
inline const QVector<Shop> shops{
    {"Tunisianet","www.tunisianet.com.tn","+216 31 31 00 00\n10 Rue Saint Augustin, Tunis","/",true},
    {"SpaceNet","spacenet.tn","+216 70 22 33 00 • support-client@spacenet.tn\n56 Rue de l’Industrie, Charguia I, Tunis","/nous-contacter",true},
    {"Promotek","www.promotek.tn","+216 70 161 561 • +216 21 002 016 • info@promotek.tn\nAvenue Othman Ibn Affane, 2091 Ariana","/nous-contacter",true},
    {"CH Pro","chpro.tn","+216 54 008 852 • contact@chpro.tn\n26 Rue Hamza Ibn Abdelmottaleb, Menzah 6, Ariana","/contact/"},
    {"ClicSoft","clicsoft.tn","+216 53 888 020 • +216 52 000 883 • contact@clicsoft.tn\n20 Rue Hédi Chaker, Lafayette, Tunis","/contact/"},
    {"SELI","seli.tn","+216 92 168 725 • +216 29 002 608\n8 rue Chedhly Kallela, 1er étage, Boumhel 2097","/contact-v1/"},
    {"HobbyStart","hobbystart.tn","+216 22 974 387 • contact@hobbystart.tn\n8 rue Benghazi, Lafayette, Tunis 1002","/contact/"},
    {"Didactico","didactico.tn","+216 54 776 776 • contact@didactico.tn","/nous-contacter/"},
    {"Dali Key","dali-keyelectronics.tn","+216 71 380 217 • +216 98 817 821\n20 Avenue de France, Ben Arous","/"},
    {"Tool4U","tool4u.tn","+216 99 290 500 • +216 75 270 462 • commercial@gei.com.tn","/"}
};

inline QString plain(const QString &html){
    return QTextDocumentFragment::fromHtml(html.left(12000)).toPlainText().simplified();
}

// Store-level evidence must belong to the selected product, never to another search hit.
inline void readBranchStock(MarketOffer &o,const QString &markup,const QString &id){
    if(!has(id,"^[0-9]+$"))return;
    const int at=markup.indexOf("data-id-product=\""+id+"\"");
    if(at<0)return;
    const int end=markup.indexOf("</article>",at);
    if(end<0)return;
    const auto card=markup.mid(at,end-at);
    if(card.contains("<article"))return;
    o.available=card.contains("class=\"in-stock\"");
    if(o.available)o.snippet="In stock";
    else if(card.contains("class=\"out-of-stock\""))o.snippet="Out of stock";
    static const QRegularExpression stores(R"re(class="store-availability-list stock"[^>]*>([^<]+)<)re");
    auto it=stores.globalMatch(card);
    while(it.hasNext())o.branches<<plain(it.next().captured(1));
    o.branches.removeDuplicates();
}

inline MarketOffer parseOffer(const Shop &shop,const QJsonObject &obj,const QString &markup,const QUrl &request){
    MarketOffer o;
    o.url=QUrl(obj[shop.presta?"url":"permalink"].toString());
    if(!o.url.isValid() || o.url.scheme()!="https" || o.url.host()!=shop.host ||
       o.url.port(443)!=443 || !o.url.userInfo().isEmpty() || o.url.path().size()<2 ||
       o.url.hasQuery())return {};
    o.title=plain(obj["name"].toString());
    if(o.title.isEmpty())return {};
    o.retailer=shop.name;o.contact=shop.contact;o.requestUrl=request;
    o.contactUrl=QUrl("https://"+shop.host+shop.contactPath);
    o.price="Ask seller";o.snippet="Stock unconfirmed";
    o.api=shop.presta?"PrestaShop · AJAX search":"WooCommerce Store API";
    // Public product fields only. Exclude checkout/session URLs and unrelated response data.
    for(const auto &key:QStringList{"name","reference","sku","category_name","manufacturer_name","price","price_amount",
        "prices","permalink","url","is_in_stock","is_purchasable","is_on_backorder","type","id_product","id"})
        if(obj.contains(key))o.product.insert(key,obj.value(key));
    if(shop.presta){
        o.description=plain(obj["description_short"].toString());
        if(words(o.title)==words(obj["reference"].toString()) && !o.description.isEmpty())
            o.title+=" · "+o.description.left(135);
        const auto price=obj["price"].toString();
        bool ok=false;
        double val=obj["price_amount"].toVariant().toDouble(&ok);
        if(ok && val>0 && val<1e9 && has(price.toUpper(),R"(\b(TND|DT)\b)"))o.millimes=qRound64(val*1000);
        readBranchStock(o,markup,obj["id_product"].toVariant().toString());
        o.orderable=o.available && !obj["add_to_cart_url"].toString().isEmpty();
    }else{
        auto desc=obj["short_description"].toString();
        o.description=plain(desc.isEmpty()?obj["description"].toString():desc);
        const auto prices=obj["prices"].toObject();
        int digits=prices["currency_minor_unit"].toInt(-1);
        bool ok=false;
        auto amount=prices["price"].toString().toLongLong(&ok);
        if(ok && amount>0 && amount<1000000000000LL && digits>=0 && digits<=3 && prices["currency_code"].toString()=="TND"){
            while(digits++<3)amount*=10;
            o.millimes=amount;
        }
        const bool back=obj["is_on_backorder"].toBool();
        o.available=obj["is_in_stock"].toBool()&&!back;
        if(back)o.snippet="Backorder";
        else if(obj["is_in_stock"].isBool())o.snippet=o.available?"In stock":"Out of stock";
        o.orderable=o.available && obj["is_purchasable"].toBool() && obj["type"].toString()=="simple";
    }
    if(o.millimes){
        o.price=QString::number(o.millimes/1000.0,'f',3)+" DT";
        if(obj["type"].toString()=="variable"){o.price.prepend("From ");o.millimes=0;}
    }
    return o;
}

inline void rankOffers(QVector<MarketOffer> &offers){
    std::stable_sort(offers.begin(),offers.end(),[](const auto &a,const auto &b){
        auto stock=[](const MarketOffer &x){return x.available?0:x.snippet=="Stock unconfirmed"?1:2;};
        if(stock(a)!=stock(b))return stock(a)<stock(b);
        if(a.fit!=b.fit)return a.fit<b.fit;
        if(bool(a.millimes)!=bool(b.millimes))return a.millimes>0;
        return a.millimes<b.millimes;
    });
}

inline MarketSearchResult searchMarketForReplacement(const EquipmentRecord &equipment,QWidget *parent,QString *error){
    MarketSearchResult result;
    error->clear();
    const auto p=profileFor(equipment);
    if(p.terms.isEmpty()){*error="No supported function. Check the device type and model.";return {};}
    result.query=equipment.type+" · "+(equipment.intendedUse.isEmpty()?p.label:equipment.intendedUse)+" · "+equipment.model.simplified().left(30);
    QNetworkAccessManager manager;
    QEventLoop loop;
    QProgressDialog progress("Searching Tunisian catalogues · "+p.label,"Cancel",0,0,parent);
    progress.setWindowTitle("SkySense | Compare suppliers");
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(0);
    struct Pending{int shop; QNetworkReply *reply;};
    QVector<Pending> pending;
    int remaining=0;
    for(int i=0;i<shops.size();++i){
        const auto &shop=shops[i];
        for(const auto &term:p.terms){
            QUrl url("https://"+shop.host+(shop.presta?"/recherche":"/wp-json/wc/store/v1/products"));
            QUrlQuery query;
            query.addQueryItem(shop.presta?"s":"search",QString::fromLatin1(QUrl::toPercentEncoding(term)));
            if(shop.presta)query.addQueryItem("ajax","1");
            query.addQueryItem(shop.presta?"resultsPerPage":"per_page","30");
            url.setQuery(query);
            QNetworkRequest req(url);
            req.setAttribute(QNetworkRequest::CacheLoadControlAttribute,QNetworkRequest::AlwaysNetwork);
            req.setAttribute(QNetworkRequest::CacheSaveControlAttribute,false);
            req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::SameOriginRedirectPolicy);
            req.setRawHeader("Accept","application/json");
            if(shop.presta)req.setRawHeader("X-Requested-With","XMLHttpRequest");
            req.setAttribute(QNetworkRequest::Http2AllowedAttribute,false);
            req.setRawHeader("User-Agent","SkySense/1.0");
            auto *reply=manager.get(req);pending.append({i,reply});++remaining;
            QObject::connect(reply,&QNetworkReply::finished,&loop,[&]{if(--remaining==0)loop.quit();});
        }
    }
    QObject::connect(&progress,&QProgressDialog::canceled,&loop,&QEventLoop::quit);
    QTimer::singleShot(14500,&loop,&QEventLoop::quit);
    progress.show();
    if(remaining && !progress.wasCanceled())loop.exec();
    const bool cancelled=progress.wasCanceled();
    progress.hide();
    if(cancelled)return {};
    QSet<QUrl> seen;
    QSet<int> answered;
    for(const auto &entry:pending){
        const auto &shop=shops[entry.shop];
        auto *reply=entry.reply;
        QJsonDocument doc;
        if(reply->isFinished() && reply->error()==QNetworkReply::NoError && reply->bytesAvailable()<10000000)
            doc=QJsonDocument::fromJson(reply->readAll());
        const auto root=doc.object();
        if(shop.presta?!root["products"].isArray():!doc.isArray()){
            if(!result.failed.contains(shop.name))result.failed<<shop.name;
            continue;
        }
        answered.insert(entry.shop);
        const auto products=shop.presta?root["products"].toArray():doc.array();
        const auto html=root["rendered_products"].toString();
        for(const auto &product:products){
            auto offer=parseOffer(shop,product.toObject(),html,reply->request().url());
            if(offer.title.isEmpty() || seen.contains(offer.url) || !matchOffer(p,offer))continue;
            seen.insert(offer.url);
            result.offers<<offer;
        }
    }
    if(answered.isEmpty()){*error="No catalogue returned usable data. Check your connection and retry.";return {};}
    result.checkedAt=QDateTime::currentDateTime().toString("HH:mm:ss");
    rankOffers(result.offers);
    return result;
}


} // namespace EquipmentMarket
