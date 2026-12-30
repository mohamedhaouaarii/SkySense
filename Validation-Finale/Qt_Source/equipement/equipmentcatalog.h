#pragma once
#include <QStringList>
#include <QVector>

// First use is the standard function. Other choices describe a particular deployment.
struct EquipmentKind {QString type,unit,term; QStringList uses;};
inline const QVector<EquipmentKind> weatherKinds{
    {"Weather Station","—","station météo",{"Weather observations","Temperature and humidity"}},
    {"Anemometer","m/s","anémomètre",{"Wind speed","Rotation speed"}},
    {"Rain Gauge","mm","pluviomètre",{"Rainfall amount","Rain detection"}},
    {"Pyranometer","W/m²","pyranomètre",{"Solar irradiance"}},
    {"Barometer","hPa","baromètre",{"Atmospheric pressure"}},
    {"Camera","—","caméra",{"Indoor surveillance","Outdoor surveillance","Video surveillance","Sky observation","Camera module"}},
    {"Sky Camera","—","all sky",{"Sky observation"}},
    {"Security Camera","—","caméra surveillance",{"Video surveillance","Indoor surveillance","Outdoor surveillance"}},
    {"LCD Display","—","LCD",{"Local display","16x2 parallel","16x2 I2C","20x4 parallel","20x4 I2C"}},
    {"Temperature Sensor","°C","capteur de température",{"Air temperature","Soil temperature","Water temperature","Surface temperature"}},
    {"Thermo-Hygrometer","C / %","thermo hygromètre",{"Temperature and humidity"}},
    {"Hygrometer","% RH","hygromètre",{"Relative humidity"}},
    {"Psychrometer","°C","psychromètre",{"Wet bulb temperature"}},
    {"Dew Point Sensor","°C","point de rosée",{"Dew point"}},
    {"Infrared Thermometer","°C","thermomètre infrarouge",{"Surface temperature"}},
    {"Wind Vane","°","girouette",{"Wind direction"}},
    {"Ultrasonic Anemometer","m/s","anémomètre ultrasonique",{"Wind speed and direction"}},
    {"Wind Profiler","m/s","profileur de vent",{"Wind profile"}},
    {"Rotation Sensor","RPM","capteur de vitesse",{"Rotation speed"}},
    {"Rain Detector","OUI / NON","capteur de pluie",{"Rain detection"}},
    {"Disdrometer","mm","disdromètre",{"Drop size distribution"}},
    {"Snow Depth Sensor","cm","hauteur de neige",{"Snow depth"}},
    {"Snow Gauge","mm","nivomètre",{"Snow precipitation"}},
    {"Evaporation Pan","mm","bac évaporation",{"Evaporation"}},
    {"Leaf Wetness Sensor","%","humectation foliaire",{"Leaf wetness"}},
    {"Soil Moisture Sensor","%","humidité du sol",{"Soil moisture"}},
    {"Soil Temperature Sensor","°C","température du sol",{"Soil temperature"}},
    {"Soil Heat Flux Plate","W/m²","flux thermique du sol",{"Soil heat flux"}},
    {"Water Level Sensor","m","capteur de niveau eau",{"Water level"}},
    {"Tensiometer","kPa","tensiomètre sol",{"Soil water tension"}},
    {"Pyrheliometer","W/m²","pyrhéliomètre",{"Direct solar irradiance"}},
    {"Pyrgeometer","W/m²","pyrgéomètre",{"Longwave radiation"}},
    {"Net Radiometer","W/m²","bilanmètre",{"Net radiation"}},
    {"Sunshine Recorder","h","héliographe",{"Sunshine duration"}},
    {"UV Sensor","UVI","capteur UV",{"UV index"}},
    {"Lux Meter","lx","luxmètre",{"Illuminance"}},
    {"PAR Sensor","µmol/m²/s","capteur PAR",{"Plant light exposure"}},
    {"Ceilometer","m","célomètre",{"Cloud base height"}},
    {"Visibility Sensor","m","capteur de visibilité",{"Visibility"}},
    {"Present Weather Sensor","—","temps présent",{"Weather classification"}},
    {"Lightning Detector","km","détecteur orage",{"Lightning detection"}},
    {"Weather Radar","dBZ","radar météo",{"Precipitation radar"}},
    {"Radiosonde","—","radiosonde",{"Upper air observations"}},
    {"Air Quality Monitor","AQI","qualité air",{"Air quality"}},
    {"Particulate Matter Sensor","µg/m³","capteur particules",{"PM2.5","PM10","PM1"}},
    {"Gas Sensor","ppm","capteur gaz",{"CO2","CO","O3","NO2","SO2"}},
    {"Data Logger","—","enregistreur données",{"Data recording"}},
    {"Controller","—","microcontrôleur",{"Data acquisition","Display control"}},
    {"Telemetry Modem","—","modem",{"4G telemetry","GSM telemetry","LoRa telemetry"}},
    {"Gateway","—","passerelle",{"LoRaWAN","Ethernet","Wi-Fi"}},
    {"Antenna","—","antenne",{"Radio link","GNSS reception"}},
    {"GNSS Receiver","—","récepteur GNSS",{"Position and time"}},
    {"Solar Panel","W","panneau solaire",{"Station power"}},
    {"Battery","Ah","batterie",{"Backup power"}},
    {"Charge Controller","A","régulateur solaire",{"Solar charging"}},
    {"Power Supply","V","alimentation",{"DC power"}},
    {"Radiation Shield","—","abri météo",{"Sensor protection"}},
    {"Instrument Shelter","—","abri météorologique",{"Instrument protection"}},
    {"Mast","m","mât météo",{"Instrument mounting"}},
    {"Tripod","—","trépied",{"Instrument mounting"}},
    {"Weatherproof Enclosure","—","coffret étanche",{"Outdoor protection"}},
    {"Surge Protector","—","parafoudre",{"Surge protection"}}
};
inline const EquipmentKind *kindFor(const QString &type){
    for(const auto &k:weatherKinds)if(k.type.compare(type.simplified(),Qt::CaseInsensitive)==0)return &k;
    return nullptr;
}
inline QString canonicalType(const QString &s){
    if(auto k=kindFor(s))return k->type;
    return s.simplified();
}
inline QStringList usesFor(const QString &type){
    if(type.simplified().compare("Caméra",Qt::CaseInsensitive)==0)return kindFor("Camera")->uses;
    if(auto k=kindFor(type))return k->uses;
    return {};
}
inline QString useUnit(const QString &type,const QString &use){
    if(use=="Temperature and humidity")return "C / %";
    if(use=="Rotation speed")return "RPM";
    if(use=="Rain detection")return "OUI / NON";
    if(auto k=kindFor(type))return k->unit;
    return {};
}
