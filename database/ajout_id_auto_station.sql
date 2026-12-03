-- =====================================================================
--  SkySense - identifiant STATION auto-incremente par Oracle (sans perte de donnees).
--  A executer UNE FOIS, connecte en tant que SKYSENSE, sur une base deja creee :
--      sqlplus SKYSENSE@XE @ajout_id_auto_station.sql
--  Les stations existantes ne sont pas modifiees. Le compteur demarre apres le plus grand
--  numero deja utilise au format STN-n. Le script est relancable.
-- =====================================================================
SET DEFINE OFF
SET SERVEROUTPUT ON

DECLARE
    v_start NUMBER;
    v_exists NUMBER;
BEGIN
    SELECT COUNT(*) INTO v_exists FROM USER_SEQUENCES WHERE SEQUENCE_NAME = 'SEQ_STATION';
    IF v_exists = 0 THEN
        SELECT NVL(MAX(TO_NUMBER(SUBSTR(ID_STATION, 5))), 0) + 1 INTO v_start
          FROM STATION WHERE REGEXP_LIKE(ID_STATION, '^STN-[0-9]+$');
        EXECUTE IMMEDIATE 'CREATE SEQUENCE SEQ_STATION START WITH ' || v_start
                          || ' INCREMENT BY 1 NOCACHE NOCYCLE';
        DBMS_OUTPUT.PUT_LINE('Sequence SEQ_STATION creee (debut : ' || v_start || ').');
    ELSE
        DBMS_OUTPUT.PUT_LINE('Sequence SEQ_STATION deja presente.');
    END IF;
END;
/

-- Renumerotation des anciens identifiants (ALP-03, COA-01, ...) au format STN-n.
-- GERER reference STATION : la cle etrangere est desactivee le temps de la mise a jour, puis reactivee.
-- Relancable : ne touche que les identifiants qui ne sont pas deja au format STN-n.
DECLARE
    v_new VARCHAR2(30);
    n NUMBER;
BEGIN
    EXECUTE IMMEDIATE 'ALTER TABLE GERER DISABLE CONSTRAINT FK_GERER_STATION';
    FOR s IN (SELECT ID_STATION FROM STATION
               WHERE NOT REGEXP_LIKE(ID_STATION, '^STN-[0-9]+$')
               ORDER BY DATE_MISE_A_JOUR, ID_STATION) LOOP
        n := SEQ_STATION.NEXTVAL;
        v_new := 'STN-' || CASE WHEN n < 100 THEN LPAD(TO_CHAR(n), 2, '0') ELSE TO_CHAR(n) END;
        UPDATE GERER   SET ID_STATION = v_new WHERE ID_STATION = s.ID_STATION;
        UPDATE STATION SET ID_STATION = v_new WHERE ID_STATION = s.ID_STATION;
        DBMS_OUTPUT.PUT_LINE(s.ID_STATION || ' -> ' || v_new);
    END LOOP;
    EXECUTE IMMEDIATE 'ALTER TABLE GERER ENABLE CONSTRAINT FK_GERER_STATION';
    COMMIT;
EXCEPTION
    WHEN OTHERS THEN
        ROLLBACK;
        EXECUTE IMMEDIATE 'ALTER TABLE GERER ENABLE NOVALIDATE CONSTRAINT FK_GERER_STATION';
        RAISE;
END;
/

CREATE OR REPLACE TRIGGER TRG_STATION_ID
BEFORE INSERT ON STATION
FOR EACH ROW
WHEN (NEW.ID_STATION IS NULL)
DECLARE
    n NUMBER;
BEGIN
    n := SEQ_STATION.NEXTVAL;
    :NEW.ID_STATION := 'STN-' || CASE WHEN n < 100 THEN LPAD(TO_CHAR(n), 2, '0') ELSE TO_CHAR(n) END;
END;
/

SHOW ERRORS TRIGGER TRG_STATION_ID
