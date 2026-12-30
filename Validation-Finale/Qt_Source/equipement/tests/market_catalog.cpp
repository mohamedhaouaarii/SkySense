#include "../marketsearch.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <cstdio>
using namespace EquipmentMarket;

// One positive title per catalogue use, in catalogue order. These are test inputs only.
static const QMap<QString,QString> examples{
{"Weather Station","Station météo avec sondes|Capteur DHT22"},
{"Anemometer","Anémomètre numérique|Capteur de vitesse LM393"},
{"Rain Gauge","Pluviomètre à augets|Capteur de pluie YL83"},
{"Pyranometer","Pyranomètre solaire"},{"Barometer","Baromètre numérique"},
{"Camera","Caméra IP intérieure IMOU|Caméra IP extérieure IMOU|Caméra de surveillance IP|All sky camera|Module caméra OV7670"},
{"Sky Camera","All sky camera"},
{"Security Camera","Caméra IP IMOU|Caméra IP intérieure IMOU|Caméra IP extérieure IMOU"},
{"LCD Display","LCD 1602|LCD 2*16|LCD 16x2 I2C|LCD 2004|LCD 4x20 I2C"},
{"Temperature Sensor","Capteur de température air|Capteur de température du sol|Sonde de température de l'eau|Capteur de température de surface"},
{"Thermo-Hygrometer","Capteur DHT11"},{"Hygrometer","Hygromètre numérique"},
{"Psychrometer","Psychromètre"},{"Dew Point Sensor","Capteur de point de rosée"},
{"Infrared Thermometer","Thermomètre infrarouge de surface"},{"Wind Vane","Girouette météo"},
{"Ultrasonic Anemometer","Anémomètre ultrasonique vitesse et direction"},
{"Wind Profiler","Profileur de vent"},{"Rotation Sensor","Capteur de rotation RPM"},
{"Rain Detector","Détecteur de pluie"},{"Disdrometer","Disdromètre optique"},
{"Snow Depth Sensor","Sonde de hauteur de neige"},{"Snow Gauge","Nivomètre"},
{"Evaporation Pan","Bac d'évaporation"},{"Leaf Wetness Sensor","Capteur d'humectation foliaire"},
{"Soil Moisture Sensor","Capteur d'humidité du sol"},{"Soil Temperature Sensor","Sonde de température du sol"},
{"Soil Heat Flux Plate","Plaque de flux thermique du sol"},{"Water Level Sensor","Capteur de niveau d'eau"},
{"Tensiometer","Tensiomètre pour sol"},{"Pyrheliometer","Pyrhéliomètre"},
{"Pyrgeometer","Pyrgéomètre"},{"Net Radiometer","Bilanmètre"},
{"Sunshine Recorder","Héliographe"},{"UV Sensor","Capteur UV indice UV"},
{"Lux Meter","Luxmètre"},{"PAR Sensor","Capteur PAR photosynthèse"},
{"Ceilometer","Célomètre laser"},{"Visibility Sensor","Capteur de visibilité"},
{"Present Weather Sensor","Capteur de temps présent"},{"Lightning Detector","Détecteur d'orage"},
{"Weather Radar","Radar météo"},{"Radiosonde","Radiosonde météo"},
{"Air Quality Monitor","Moniteur de qualité de l'air"},
{"Particulate Matter Sensor","Capteur de particules PM2.5|Capteur de particules PM10|Capteur de particules PM1"},
{"Gas Sensor","Capteur de gaz CO2|Capteur de gaz CO|Capteur de gaz O3|Capteur de gaz NO2|Capteur de gaz SO2"},
{"Data Logger","Enregistreur de données"},
{"Controller","Microcontrôleur acquisition de données|Contrôleur d'affichage"},
{"Telemetry Modem","Modem 4G|Modem GSM|Modem LoRa"},
{"Gateway","Passerelle LoRaWAN|Passerelle Ethernet|Passerelle Wi-Fi"},
{"Antenna","Antenne radio UHF|Antenne GNSS"},{"GNSS Receiver","Récepteur GNSS"},
{"Solar Panel","Panneau solaire 50W"},{"Battery","Batterie de secours 12V 7Ah"},
{"Charge Controller","Régulateur de charge solaire MPPT"},
{"Power Supply","Bloc alimentation DC 12V 2A"},
{"Radiation Shield","Abri météo anti-rayonnement pour capteur"},
{"Instrument Shelter","Abri météorologique pour instruments"},
{"Mast","Mât météo"},{"Tripod","Trépied pour instruments de mesure"},
{"Weatherproof Enclosure","Coffret étanche IP65"},{"Surge Protector","Parafoudre 12V"}
};

int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    int failed=0,checks=0,uses=0;
    QMap<QString,QList<QJsonArray>> sample;
    if(argc>1){
        QDir dir(QString::fromLocal8Bit(argv[1]));
        for(const QString &name:dir.entryList({"all-*.jsonl"})){
            QFile file(dir.filePath(name));
            if(!file.open(QIODevice::ReadOnly))return 2;
            while(!file.atEnd()){
                auto row=QJsonDocument::fromJson(file.readLine()).array();
                for(auto val:row.at(1).toArray())sample[row.at(0).toString()]<<val.toArray();
            }
        }
    }
    for(const auto &k:weatherKinds){
        const auto titles=examples.value(k.type).split('|');
        if(titles.size()!=k.uses.size() || titles.first().isEmpty())return 2;
        for(int i=0;i<titles.size();++i){
            ++uses;
            EquipmentRecord r;r.type=k.type;r.model="66";r.unit=k.unit;r.intendedUse=k.uses[i];
            const auto p=profileFor(r);
            auto check=[&](QString title,bool expect){
                MarketOffer o;o.title=title;
                ++checks;
                if(matchOffer(p,o)!=expect){
                    fprintf(stderr,"FAIL %s %s %s\n",qUtf8Printable(k.type),expect?"missing":"accepted",qUtf8Printable(title));++failed;
                }
            };
            check(titles[i],true);
            for(const auto &prefix:QStringList{"Support pour ","ACME Câble pour ","Adaptateur pour ","Pièce de rechange pour ","USB charger for ","Housse de protection pour ","Testeur pour ","Lot de connecteurs pour "})check(prefix+titles[i],false);
            check("Smartphone avec "+titles[i],false);
            check("Kit de réparation "+titles[i],false);
            for(auto it=examples.cbegin();it!=examples.cend();++it){
                if(it.key()==k.type)continue;
                for(auto other:it.value().split('|')){
                    if(other==titles[i])continue;
                    if((k.type=="Camera" || k.type=="Security Camera") && (it.key()=="Camera" || it.key()=="Security Camera") &&
                       (r.intendedUse=="Video surveillance" || other=="Caméra IP IMOU"))continue;
                    if(k.type=="Anemometer" && it.key()=="Ultrasonic Anemometer" && i==0)continue;
                    if(r.intendedUse=="Temperature and humidity" && other.startsWith("Capteur DHT"))continue;
                    if(r.intendedUse=="Rotation speed" && (it.key()=="Rotation Sensor" || it.key()=="Anemometer"))continue;
                    if(r.intendedUse=="Rain detection" && (it.key()=="Rain Detector" || it.key()=="Rain Gauge"))continue;
                    const bool soilProbe=r.intendedUse=="Soil temperature" &&
                        (other=="Sonde de température du sol" || other=="Capteur de température du sol");
                    check(other,soilProbe);
                }
            }
            if(k.type=="Gas Sensor" || k.type=="Particulate Matter Sensor" || k.type=="Temperature Sensor")
                for(auto other:titles)if(other!=titles[i])check(other,false);
            if(k.type=="Power Supply")check("Nettoyant injecteurs et alimentation diesel",false);
            if(k.type=="Antenna")check("Amplificateur antenne auto radio GNSS",false);
            if(k.type=="Infrared Thermometer")check("Thermomètre infrarouge médical",false);
            if(k.type=="Battery")check("Indicateur de charge pour batterie 12V 7Ah",false);
            if(k.type=="LCD Display")check("Carte adaptateur I2C pour LCD 1602",false);
            if(k.type=="Camera")check("Détecteur de fumée avec caméra intégrée Hikvision",false);
            for(auto row:sample[k.type]){
                MarketOffer o;o.title=row.at(0).toString();o.description=row.at(1).toString();
                if(matchOffer(p,o))printf("%s | %s | %s\n",qUtf8Printable(k.type),qUtf8Printable(r.intendedUse),qUtf8Printable(o.title));
            }
        }
    }
    auto regression=[&](QString type, QString use, QString model, QString title, bool expected){
        EquipmentRecord r;
        r.type=type;
        r.intendedUse=use;
        r.model=model;
        MarketOffer o;
        o.title=title;
        ++checks;
        if(matchOffer(profileFor(r),o)!=expected){
            ++failed;
            fprintf(stderr,"FAIL %s %s\n",qUtf8Printable(type),qUtf8Printable(title));
        }
    };
    for(const QString &title:QStringList{"Cale de support pour batterie 18650","MODULE DE CHARGE ET BOOST TP4056 - CHARGEUR BATTERIE",
            "2S Indicateur de niveau de batterie 5,2V-8,4V","Indicateur de capacité pour batterie 1S 2S 3S 4S",
            "Batterie de secours pour alarme 12V 7Ah","Batterie 12V 7A","Batterie pour PC portable 12V 7Ah"})
        regression("Battery","Backup power","66",title,false);
    regression("Battery","Backup power","12V 7Ah","Batterie AGM 12V 7000mAh",true);
    regression("Battery","Backup power","12V 7Ah","Batterie AGM 12V 7.5Ah",false);
    regression("Battery","Backup power","12V 7Ah","Batterie AGM 24V 7Ah",false);
    regression("LCD Display","16x2 parallel","3224","Afficheur LCD 2*16",true);
    regression("LCD Display","16x2 parallel","3224","LCD 1602 I2C",false);
    regression("LCD Display","20x4 I2C","3224","LCD 16x2 I2C",false);
    regression("LCD Display","20x4 I2C","3224","LCD 4x20 I2C",true);
    regression("Security Camera","Outdoor surveillance","IMOU","Camera IP interne IMOU",false);
    regression("Security Camera","Outdoor surveillance","OV7670","Module Camera OV7670",false);
    regression("Power Supply","DC power","12V 2A","Alimentation 12V 2.5A",false);
    regression("Station acoustique","Bruit ambiant","A1","Station acoustique bruit ambiant",true);
    regression("Station acoustique","Bruit ambiant","A1","Station acoustique A1",false);
    regression("Temperature Sensor","Soil temperature","Probe [RS485 -10..50 C]","Sonde de température du sol RS485 -20..70 C",true);
    regression("Temperature Sensor","Soil temperature","Probe [RS485 -10..50 C]","Sonde de température du sol RS485 0..40 C",false);
    regression("Temperature Sensor","Soil temperature","Probe [RS485]","Sonde de température du sol UART",false);
    regression("Security Camera","Outdoor surveillance","IMOU [4MP Wi-Fi]","Caméra IP externe WiFi 2MP",false);
    regression("Security Camera","Outdoor surveillance","IMOU [4MP Wi-Fi]","Caméra IP externe WiFi 4MP",true);
    regression("Solar Panel","Station power","Sun [12V 50W]","Panneau solaire 12V 5W",false);
    regression("Battery","Backup power","66 [12V 7Ah]","Batterie AGM 12V 7Ah",true);
    fprintf(stderr,"%lld types %d uses %d checks %d failures\n",qint64(weatherKinds.size()),uses,checks,failed);
    return failed?1:0;
}
