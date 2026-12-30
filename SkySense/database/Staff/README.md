# Staff integration under zero-new-table constraint

This folder contains only the Staff-specific proposal. It is intentionally not executed.
The real validation schema contains PERSONNEL, GERER, STATION, AFFECTER and REALISER.
It has no RFID columns or attendance table. The Qt RFID controls therefore report that
migration is pending and do not create, read, or write a pointage table.

## Administrator account

For an existing database that does not yet have the account metadata columns,
run these two scripts in SQL*Plus as `SKYSENSE`, in order:

1. `04_prepare_account_columns.sql` (non-destructive: adds only missing account
   columns and preserves all existing rows)
2. `05_create_admin_account.sql`

The second script creates the administrator only when no `ROLE = 'ADMIN'`
account exists. It never overwrites an existing administrator. The resulting
login is `admin@skysense.com` with the project password `skysense123`; the
password is stored as a salted hash, never as plain text.
