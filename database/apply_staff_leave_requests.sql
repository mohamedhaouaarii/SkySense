-- Run with: sqlplus / as sysdba @database/apply_staff_leave_requests.sql
WHENEVER SQLERROR EXIT SQL.SQLCODE
ALTER SESSION SET CONTAINER=XEPDB1;
ALTER SESSION SET CURRENT_SCHEMA=SKYSENSE_MERIEM_STAFF;
@@13_staff_leave_requests.sql
EXIT
