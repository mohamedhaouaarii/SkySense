-- SkySense administrator account (non-destructive, run once as SKYSENSE).
-- This script never overwrites an existing ADMIN account or changes its password.
-- The password is stored as the same salted, iterated SHA-256 value used by the Qt app.
-- Login: admin@skysense.com
-- Password supplied by the project owner: skysense123
-- Run 04_prepare_account_columns.sql first if the account columns were absent.

SET SERVEROUTPUT ON

DECLARE
    v_admin_count NUMBER;
    v_email_count NUMBER;
    v_next_id     NUMBER;
BEGIN
    SELECT COUNT(*) INTO v_admin_count FROM PERSONNEL WHERE ROLE = 'ADMIN';
    IF v_admin_count > 0 THEN
        DBMS_OUTPUT.PUT_LINE('An administrator already exists; nothing was changed.');
        RETURN;
    END IF;

    SELECT COUNT(*) INTO v_email_count
      FROM PERSONNEL WHERE LOWER(EMAIL) = LOWER('admin@skysense.com');
    IF v_email_count > 0 THEN
        RAISE_APPLICATION_ERROR(-20001,
            'admin@skysense.com already belongs to a staff member; no account was overwritten.');
    END IF;

    SELECT NVL(MAX(ID_PERSONNEL), 0) + 1 INTO v_next_id FROM PERSONNEL;

    INSERT INTO PERSONNEL
        (ID_PERSONNEL, CIN, NOM, PRENOM, EMAIL, FONCTION, STATUT, DATE_ENTREE,
         MOT_DE_PASSE_HASH, SEL, ROLE, ACCOUNT_REVISION)
    VALUES
        (v_next_id, 'ADMIN-001', 'Administrator', 'SkySense',
         'admin@skysense.com', 'Administrator', 'Active', SYSDATE,
         '00f95b7b3e8bd8675e274244e4fbb2cfcfbf859cbe748def4286de278a06f866',
         '9f4b1c7d2a8e6f0135b9c4d8e7a1f203', 'ADMIN', 1);

    COMMIT;
    DBMS_OUTPUT.PUT_LINE('Administrator account created: admin@skysense.com');
EXCEPTION
    WHEN OTHERS THEN
        ROLLBACK;
        RAISE;
END;
/

SELECT ID_PERSONNEL, EMAIL, ROLE, STATUT
  FROM PERSONNEL WHERE LOWER(EMAIL) = LOWER('admin@skysense.com');
