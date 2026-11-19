-- SkySense account bootstrap - run ONCE AFTER database/install_integration.sql.
-- Non-destructive: no DROP, TRUNCATE, UPDATE of existing staff/accounts.
-- Execute in SQL Developer as the schema owner or a DBA with DML rights on
-- SKYSENSE_MERIEM_STAFF. Ensure the connection is to the correct PDB.
-- Default administrator password must be changed before production use.
WHENEVER SQLERROR EXIT SQL.SQLCODE ROLLBACK
SET SERVEROUTPUT ON
ALTER SESSION SET CURRENT_SCHEMA=SKYSENSE_MERIEM_STAFF;
DECLARE
    v_count NUMBER;
    v_staff VARCHAR2(80);
    v_used NUMBER;
BEGIN
    -- This guards an existing administrator even if its email differs.
    SELECT COUNT(*) INTO v_count FROM STAFF_ACCOUNT WHERE ACCOUNT_ROLE='Administrator';
    IF v_count > 0 THEN
        DBMS_OUTPUT.PUT_LINE('Administrator already exists: credentials unchanged.');
    ELSE
        -- Prevent a collision with another manager account.
        SELECT COUNT(*) INTO v_used FROM STAFF_ACCOUNT WHERE LOGIN_EMAIL='admin@skysense.com';
        IF v_used > 0 THEN
            RAISE_APPLICATION_ERROR(-20041,'admin@skysense.com belongs to another account. No change made.');
        END IF;

        -- Reuse an existing staff entry with this email, otherwise create one.
        SELECT COUNT(*) INTO v_count FROM PERSONNEL WHERE LOWER(TRIM(EMAIL))='admin@skysense.com';
        IF v_count > 1 THEN
            RAISE_APPLICATION_ERROR(-20042,'Multiple matching staff records. Resolve manually.');
        ELSIF v_count = 1 THEN
            SELECT STAFF_KEY INTO v_staff FROM PERSONNEL WHERE LOWER(TRIM(EMAIL))='admin@skysense.com';
            SELECT COUNT(*) INTO v_used FROM STAFF_ACCOUNT WHERE ID_PERSONNEL=v_staff;
            IF v_used > 0 THEN
                RAISE_APPLICATION_ERROR(-20043,'Administrator staff record has another account. No change made.');
            END IF;
            SELECT COUNT(*) INTO v_used FROM PERSONNEL WHERE STAFF_KEY=v_staff AND STATUT='Active';
            IF v_used <> 1 THEN
                RAISE_APPLICATION_ERROR(-20044,'Administrator staff record is inactive. No change made.');
            END IF;
        ELSE
            -- Stable unique staff key; generated numeric ID stays managed by Oracle.
            v_staff:='SKYSENSE-ADMIN';
            INSERT INTO PERSONNEL (STAFF_KEY,NOM,PRENOM,EMAIL,FONCTION,STATUT,DATE_ENTREE)
            VALUES (v_staff,'Administrator','SkySense','admin@skysense.com','Administrator','Active',SYSDATE);
        END IF;
        INSERT INTO STAFF_ACCOUNT (ID_PERSONNEL,LOGIN_EMAIL,ACCOUNT_ROLE,SALT_HEX,HASH_HEX,PBKDF2_ROUNDS,REVISION)
        VALUES (v_staff,'admin@skysense.com','Administrator','cfa0a8ad469a7824213617a040961484','371cc766a3c4bd04d37c81ff8cc3a56d8a3da49bfe15eca8bb1b8ae2485fdc4e',600000,1);
        DBMS_OUTPUT.PUT_LINE('Administrator created: admin@skysense.com');
    END IF;
    COMMIT;
END;
/
