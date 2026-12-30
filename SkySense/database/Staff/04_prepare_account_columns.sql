-- Non-destructive account migration for an existing PERSONNEL table.
-- Run as SKYSENSE before 05_create_admin_account.sql when these columns are
-- missing. It adds only nullable/account metadata columns; existing rows and
-- existing values are preserved.

DECLARE
    PROCEDURE add_column_if_missing(p_name VARCHAR2, p_definition VARCHAR2) IS
        v_count NUMBER;
    BEGIN
        SELECT COUNT(*) INTO v_count
          FROM USER_TAB_COLUMNS
         WHERE TABLE_NAME = 'PERSONNEL' AND COLUMN_NAME = UPPER(p_name);
        IF v_count = 0 THEN
            EXECUTE IMMEDIATE 'ALTER TABLE PERSONNEL ADD (' || p_name || ' ' || p_definition || ')';
            DBMS_OUTPUT.PUT_LINE('Added PERSONNEL.' || UPPER(p_name));
        ELSE
            DBMS_OUTPUT.PUT_LINE('PERSONNEL.' || UPPER(p_name) || ' already exists; unchanged.');
        END IF;
    END;
BEGIN
    add_column_if_missing('MOT_DE_PASSE_HASH', 'VARCHAR2(128)');
    add_column_if_missing('SEL', 'VARCHAR2(64)');
    add_column_if_missing('ROLE', 'VARCHAR2(30)');
    add_column_if_missing('ACCOUNT_REVISION', 'NUMBER DEFAULT 1');
END;
/

UPDATE PERSONNEL
   SET ACCOUNT_REVISION = NVL(ACCOUNT_REVISION, 1)
 WHERE ACCOUNT_REVISION IS NULL;
COMMIT;
