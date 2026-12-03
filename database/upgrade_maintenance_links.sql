-- Non-destructive upgrade for existing SkySense Oracle installations.
-- Connect as SKYSENSE, or run as a DBA with access to the SKYSENSE schema.
-- Adds equipment, station, and date fields used by the Maintenance module.

SET DEFINE OFF
SET SERVEROUTPUT ON
ALTER SESSION SET CURRENT_SCHEMA = SKYSENSE;

DECLARE
    v_count NUMBER;

    PROCEDURE add_column_if_missing(p_name VARCHAR2, p_definition VARCHAR2) IS
    BEGIN
        SELECT COUNT(*) INTO v_count
          FROM ALL_TAB_COLUMNS
         WHERE OWNER = 'SKYSENSE'
           AND TABLE_NAME = 'MAINTENANCE'
           AND COLUMN_NAME = UPPER(p_name);
        IF v_count = 0 THEN
            EXECUTE IMMEDIATE 'ALTER TABLE MAINTENANCE ADD (' || p_name || ' ' || p_definition || ')';
            DBMS_OUTPUT.PUT_LINE('Added MAINTENANCE.' || p_name);
        ELSE
            DBMS_OUTPUT.PUT_LINE('Already present: MAINTENANCE.' || p_name);
        END IF;
    END;
BEGIN
    add_column_if_missing('IDENTIFIANT_EQUIPEMENT', 'VARCHAR2(30)');
    add_column_if_missing('ID_STATION', 'VARCHAR2(30)');
    add_column_if_missing('DATE_FIN_PREVUE', 'TIMESTAMP');
    add_column_if_missing('DATE_DEBUT_REALISEE', 'TIMESTAMP');

    SELECT COUNT(*) INTO v_count
      FROM ALL_CONSTRAINTS
     WHERE OWNER = 'SKYSENSE'
       AND TABLE_NAME = 'MAINTENANCE'
       AND CONSTRAINT_NAME = 'FK_MAINTENANCE_EQUIPEMENT';
    IF v_count = 0 THEN
        EXECUTE IMMEDIATE 'ALTER TABLE MAINTENANCE ADD CONSTRAINT FK_MAINTENANCE_EQUIPEMENT '
            || 'FOREIGN KEY (IDENTIFIANT_EQUIPEMENT) '
            || 'REFERENCES EQUIPEMENT (IDENTIFIANT_EQUIPEMENT)';
        DBMS_OUTPUT.PUT_LINE('Added FK_MAINTENANCE_EQUIPEMENT');
    ELSE
        DBMS_OUTPUT.PUT_LINE('Already present: FK_MAINTENANCE_EQUIPEMENT');
    END IF;

    SELECT COUNT(*) INTO v_count
      FROM ALL_CONSTRAINTS
     WHERE OWNER = 'SKYSENSE'
       AND TABLE_NAME = 'MAINTENANCE'
       AND CONSTRAINT_NAME = 'FK_MAINTENANCE_STATION';
    IF v_count = 0 THEN
        EXECUTE IMMEDIATE 'ALTER TABLE MAINTENANCE ADD CONSTRAINT FK_MAINTENANCE_STATION '
            || 'FOREIGN KEY (ID_STATION) REFERENCES STATION (ID_STATION)';
        DBMS_OUTPUT.PUT_LINE('Added FK_MAINTENANCE_STATION');
    ELSE
        DBMS_OUTPUT.PUT_LINE('Already present: FK_MAINTENANCE_STATION');
    END IF;

    SELECT COUNT(*) INTO v_count
      FROM ALL_INDEXES
     WHERE OWNER = 'SKYSENSE'
       AND INDEX_NAME = 'IX_MAINTENANCE_EQUIPMENT';
    IF v_count = 0 THEN
        EXECUTE IMMEDIATE 'CREATE INDEX IX_MAINTENANCE_EQUIPMENT '
            || 'ON MAINTENANCE (IDENTIFIANT_EQUIPEMENT)';
        DBMS_OUTPUT.PUT_LINE('Added IX_MAINTENANCE_EQUIPMENT');
    ELSE
        DBMS_OUTPUT.PUT_LINE('Already present: IX_MAINTENANCE_EQUIPMENT');
    END IF;

    SELECT COUNT(*) INTO v_count
      FROM ALL_INDEXES
     WHERE OWNER = 'SKYSENSE'
       AND INDEX_NAME = 'IX_MAINTENANCE_STATION';
    IF v_count = 0 THEN
        EXECUTE IMMEDIATE 'CREATE INDEX IX_MAINTENANCE_STATION ON MAINTENANCE (ID_STATION)';
        DBMS_OUTPUT.PUT_LINE('Added IX_MAINTENANCE_STATION');
    ELSE
        DBMS_OUTPUT.PUT_LINE('Already present: IX_MAINTENANCE_STATION');
    END IF;
END;
/

-- Historical records stay intact. Existing rows have no equipment or station
-- assignment; choose both when editing them in the application.
PROMPT Maintenance schema upgrade completed.
