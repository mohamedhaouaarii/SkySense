# SkySense: leave requests and decision emails

This version extends the supplied `skysense_staff (2).zip`. The interface and email templates are in English. Existing staff records, accounts, modules, historic absences and payroll settings are retained.

## Employee: request and track leave

1. Sign in with an existing active account linked to a staff record.
2. Open the profile menu at the top right, then **My leave / Leave requests**.
3. Click **Request leave**. Select the start and end dates, enter a reason, and click **Submit request**.
4. The request is saved in Oracle as **Pending**. Only this employee's own requests are visible in their personal view. Click **Refresh** to check the decision.
5. After the administrator decides, the request becomes **Approved** or **Rejected**, with the administrator's note. A matching email is submitted to the address displayed in the request.

Existing department account roles are retained. A manager can request personal leave from the profile menu even without access to the Staff module. An administrator can submit a request on behalf of an employee who has no login. An account is still created by the administrator through Staff > Access; this version does not enable public registration.

## Administrator: review and notify

1. Open Staff and click the envelope button, or use the profile menu > **My leave / Leave requests**.
2. Filter the list to **Pending**, select a request and read its dates and reason.
3. Click **Approve** or **Refuse**.
4. For approval, optionally add a note and select **Paid leave (no salary deduction)** if applicable. Approval checks staff activity, employment dates, existing leave, and scheduled service/maintenance conflicts.
5. Refusal requires a reason. It is included in the refusal email.
6. Click **Approve & notify** or **Refuse & notify**. The decision is saved first; the app then sends the appropriate email.

Decisions are final in this workflow. A second click or another administrator window cannot decide the same request twice. A refused request can be replaced by a new request for the same dates.

## Configure real email delivery

In the administrator's **Leave requests & Emails** window, click **Email settings** and enter the SMTP details supplied by your mail provider:

| Field | Value |
| --- | --- |
| SMTP server | Your provider's SMTP hostname |
| Port and Security | Provider-specified port with STARTTLS or implicit TLS |
| Sender email | Real mailbox authorised by the provider to send mail |
| Username | SMTP login supplied by the provider |
| App password | SMTP password or app password supported by the provider |

The transport supports authenticated SMTP with TLS and AUTH LOGIN. Providers requiring a different authentication method need an appropriate SMTP account or an additional adapter. Certificate verification is enabled.

The app password is kept in memory for the current administrator session only. Re-enter it after signing out or restarting the application. Other settings and both email templates persist. Enter secrets in the application, not in source code or this guide.

Before requesting leave, ensure the staff record contains a real, correct email address. The request records that address as its notification recipient and shows it to the employee and administrator.

If the decision was made before SMTP was configured, select the request and click **Send / retry email** after saving the settings. A failed email does not cancel or lose the leave decision.

| Email state | Meaning and action |
| --- | --- |
| NotReady | Request has no decision yet; no email is sent. |
| Pending | Decision saved; notification awaits sending/configuration. |
| Sending | SMTP submission is in progress. |
| Sent | The SMTP server accepted the message; mailbox delivery/spam placement is not guaranteed. |
| Failed | Submission failed before acceptance; correct settings and retry. |
| Unknown | Connection was interrupted after message submission; check the provider before retrying. |

**Review delivery** lets the administrator record a checked delivery result for an Unknown message, or a Sending entry stuck for more than five minutes. This avoids silently sending duplicate messages. There is no background email service when the desktop application is closed.

## Availability, statistics and payroll

- Pending and Rejected requests do not count as leave or reduce salary.
- Approved requests appear in availability checks and in the existing payroll/statistics/PDF calculations.
- Paid approved leave counts as leave but does not produce an absence deduction.
- Unpaid approved leave uses the existing configured deduction rule.
- Days are calendar days, including both endpoints. Payroll counts only days already reached in its calculation period; a future approved holiday is not yet leave taken.
- Historic absence records are kept and continue to be counted. Their existing classification is retained.
- Add/Edit Staff retains existing saved absence dates. New leave is requested through the leave workflow or **Availability > Manage availability > Request leave**.

## Oracle installation

This archive's existing ODBC connection uses DSN/user `SKYSENSE` and selects the integrated schema `SKYSENSE_MERIEM_STAFF`. This migration follows that existing configuration.

The additive migration is `database/13_staff_leave_requests.sql`. It adds `STAFF_LEAVE_REQUEST`, indexes and `STAFF_LEAVE_REQUEST_SEQ`, and grants the app user access. It does not reset staff/accounts or rewrite their passwords. It can be rerun without duplicating the table or resetting the sequence.

On the development PC, the migration has already been applied. For another equivalent Oracle XE installation, from the extracted project directory run:

```bat
sqlplus / as sysdba @database/apply_staff_leave_requests.sql
```

The wrapper selects `XEPDB1` and the existing integrated schema. It requires Oracle administrative access and the original project schema to exist. It is an upgrade script, not a fresh-database installer. Do not run the unrelated reset/import scripts to install this feature.

## Build and open

Extract the complete archive before opening `SkySense.pro` in Qt Creator. Keep all source folders, especially `fenetre`, `commun`, `staff`, `database` and `assets`. Select the Qt 6.7.3 MinGW 64-bit kit, run qmake and build in a new build directory. Do not reuse a build folder pointing at an older extraction.

The local development copy also contains a compiled application at `build-leave/release/SkySense.exe`. Oracle ODBC and the existing DSN are still required. The source ZIP intentionally excludes build directories and local Qt Creator settings.

## Implementation and tests

- `staff/staffleave.cpp`: Oracle requests, ownership checks, administrator decisions, email delivery tracking.
- `staff/staffleaveui.cpp`: request form, administrator queue, English previews and SMTP settings in both themes.
- `staff/staffmail.cpp`: existing TLS SMTP transport, now with approval and refusal templates.
- `staff/planningpersonnel.cpp` and `staff/staffpayroll.cpp`: approved-request integration.
- `tests/leave.pro`: Oracle workflow, permissions, payroll/planning, UI, local SMTP acceptance/failure/retry/uncertain delivery tests. Temporary records are rolled back.
- `tests/integration.cpp`: existing Staff CRUD, accounts, modules and navigation regression checks.

The SMTP tests use a loopback-only mail server and never contact real recipients. Production builds do not contain the plaintext local-test transport mode. Actual mailbox reception requires your real SMTP settings and a real employee recipient.
