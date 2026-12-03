-- sqlplus / as sysdba @database/apply_staff_payroll.sql
WHENEVER SQLERROR EXIT SQL.SQLCODE
ALTER SESSION SET CONTAINER=XEPDB1;
ALTER SESSION SET CURRENT_SCHEMA=SKYSENSE_MERIEM_STAFF;
@@10_staff_payroll.sql
@@12_staff_identifiers.sql
EXIT
