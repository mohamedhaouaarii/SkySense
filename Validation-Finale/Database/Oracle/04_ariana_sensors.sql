-- Register the three physical sensors. Internal inventory tags, not manufacturer serials.
WHENEVER SQLERROR EXIT FAILURE ROLLBACK
SET SERVEROUTPUT ON
SET DEFINE OFF
DECLARE
  station_key STATION.ID_STATION%TYPE;
  staff_key PERSONNEL.ID_PERSONNEL%TYPE;
  latest RELEVE_METEO%ROWTYPE;
  PROCEDURE register_sensor(tag VARCHAR2,kind VARCHAR2,model_name VARCHAR2,unit_name VARCHAR2,healthy BOOLEAN) IS
    n NUMBER;
    item_id VARCHAR2(30);
    state_name VARCHAR2(30) := 'Offline';
  BEGIN
    SELECT COUNT(*) INTO n FROM EQUIPEMENT WHERE UPPER(NUMERO_SERIE)=tag;
    IF n>0 THEN
      SELECT COUNT(*) INTO n FROM EQUIPEMENT WHERE NUMERO_SERIE=tag AND ID_STATION=station_key AND TYPE_EQUIPEMENT=kind;
      IF n<>1 THEN RAISE_APPLICATION_ERROR(-20015,'Inventory tag conflict: '||tag); END IF;
      RETURN;
    END IF;
    IF healthy AND latest.DATE_RELEVE >= LOCALTIMESTAMP - INTERVAL '6' SECOND THEN state_name:='Online'; END IF;
    LOOP
      SELECT TO_CHAR(SEQ_EQUIPEMENT.NEXTVAL) INTO item_id FROM DUAL;
      item_id:='EQP-'||LPAD(item_id,GREATEST(3,LENGTH(item_id)),'0');
      SELECT COUNT(*) INTO n FROM EQUIPEMENT WHERE IDENTIFIANT_EQUIPEMENT=item_id;
      EXIT WHEN n=0;
    END LOOP;
    INSERT INTO EQUIPEMENT(IDENTIFIANT_EQUIPEMENT,NUMERO_SERIE,TYPE_EQUIPEMENT,MODELE,UNITE,EMPLACEMENT,STATUT,DATE_DERNIERE_MAJ,ID_PERSONNEL,DISPONIBILITE,ID_STATION)
    VALUES(item_id,tag,kind,model_name,unit_name,'Station Ariana - Arduino Uno',state_name,LOCALTIMESTAMP,staff_key,UNISTR('Affect\00E9'),station_key);
    DBMS_OUTPUT.PUT_LINE(item_id||' '||tag||' '||state_name);
  END;
BEGIN
  IF SYS_CONTEXT('USERENV','CURRENT_SCHEMA') <> 'SKYSENSE' THEN RAISE_APPLICATION_ERROR(-20010,'Wrong schema'); END IF;
  SELECT ID_STATION INTO station_key FROM STATION WHERE UPPER(TRIM(NOM_STATION))='STATION ARIANA';
  SELECT ID_PERSONNEL INTO staff_key FROM PERSONNEL WHERE ROLE='ADMIN' AND UPPER(STATUT)='ACTIVE';
  BEGIN
    SELECT * INTO latest FROM (SELECT * FROM RELEVE_METEO WHERE ID_STATION=station_key ORDER BY DATE_RELEVE DESC, ID_RELEVE DESC) WHERE ROWNUM=1;
  EXCEPTION WHEN NO_DATA_FOUND THEN NULL;
  END;
  -- Stations counts equipment through GERER. Do not link unrelated devices to Ariana.
  DECLARE others NUMBER;
  BEGIN
    SELECT COUNT(*) INTO others FROM EQUIPEMENT WHERE ID_PERSONNEL=staff_key
      AND (ID_STATION IS NULL OR ID_STATION<>station_key);
    IF others>0 THEN RAISE_APPLICATION_ERROR(-20016,'Check station assignment before linking this staff member'); END IF;
    SELECT COUNT(*) INTO others FROM GERER WHERE ID_PERSONNEL=staff_key AND ID_STATION<>station_key;
    IF others>0 THEN RAISE_APPLICATION_ERROR(-20017,'Staff member already assigned to another station'); END IF;
    INSERT INTO GERER(ID_PERSONNEL,ID_STATION)
      SELECT staff_key,station_key FROM DUAL WHERE NOT EXISTS
        (SELECT 1 FROM GERER WHERE ID_PERSONNEL=staff_key AND ID_STATION=station_key);
  END;
  register_sensor('AR-DHT11','Weather Station','DHT11 - Temperature / Humidity','C / %',latest.TEMPERATURE_C IS NOT NULL AND latest.HUMIDITE_PCT IS NOT NULL);
  register_sensor('AR-MH-RD','Rain Gauge','MH-RD - Rain detector','OUI / NON',latest.PLUIE IN ('OUI','NON'));
  register_sensor('AR-RPM','Anemometer','Rotation sensor','RPM',latest.VITESSE_RPM IS NOT NULL);
END;
/
COMMIT;


