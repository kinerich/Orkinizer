# Orkinizer

Orkinizer is a calm, local-first desktop life organizer built with **C++20**, **Qt 6 Widgets**, and **SQLite**. It brings together the things that are easy to lose track of: longer-term goals, concrete plans for the days ahead, reusable action checklists, Markdown learning notes, progress check-ins, and reminders.

Everything is stored locally in one SQLite database. Nothing leaves your computer unless you export a backup.

## Features

- **Today** — a focused dashboard with overdue, today's, and upcoming plans, open steps for today's plans, due reminders, and later-today reminders.
- **Goals** — outcome tracking with statuses, target dates, plans, action checklists, linked notes, dated progress updates, and a lightweight progress analysis (completion bars, latest check-in, next step).
- **Plans** — concrete actions with optional date/time, status workflow, linked goal, and action checklists.
- **Library** — Markdown notes with live preview, searching, tagging, and goal links; plus reusable checklist templates with tags, duplication, and copy-to-goal/plan workflows.
- **Reminders** — one-time and recurring (daily / weekly / monthly) reminders with explicit timezone support, linking to goals, plans, or action checklist items; due-now, upcoming, and history views; Done / Dismiss / Snooze actions.
- **Settings & Backup** — notification service status, test notification, database location, JSON export, and full-replace JSON import with automatic pre-import safety backup.
- **Analytics** — a dedicated page summarizing goals, plans, checklist steps, notes, and reminders.
- **Assistant** — a friendly chatbot widget for commands such as making a study session or showing today's tasks.
- **Local-first data** — versioned SQLite schema (`PRAGMA user_version`), foreign keys with cascades, WAL journaling, and strict backup validation.

## Screenshots

Visual QA screenshots are stored under `docs/screenshots/`:

| File | Page / dialog |
| --- | --- |
| `docs/screenshots/01-today.png` | Today dashboard with due reminder and plan steps |
| `docs/screenshots/02-goals.png` | Goal list |
| `docs/screenshots/03-goal-detail.png` | Goal detail with progress analysis and checklists |
| `docs/screenshots/04-goal-detail-lower.png` | Goal detail scrolled to plans and checklists |
| `docs/screenshots/05-plans.png` | Plan list |
| `docs/screenshots/06-plan-detail.png` | Plan detail |
| `docs/screenshots/07-library-notes.png` | Library notes tab |
| `docs/screenshots/08-library-templates.png` | Library templates tab |
| `docs/screenshots/09-reminders.png` | Reminders due, upcoming, and history |
| `docs/screenshots/10-settings.png` | Settings |
| `docs/screenshots/11-reminder-dialog.png` | Reminder create dialog |

## Building

### Requirements

- CMake 3.21+
- A C++20 compiler (tested with GCC 16.2)
- Qt 6.5+ with the `Core`, `Widgets`, `Sql`, `Svg`, `Test` modules, plus the `QSQLITE` SQL driver. On Linux, `Qt6::DBus` is also required. Development was verified against Qt 6.11.3.
- `make` (or another CMake generator such as Ninja)

### Configure and build

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DORKINIZER_BUILD_TESTS=ON
cmake --build build -j
```

If Qt is installed in a non-standard prefix:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/path/to/qt
```

Run the app:

```bash
./build/orkinizer
```

Optional flags:

- `--db <path>` — use a specific database file (also available via the `ORKINIZER_DB_PATH` environment variable).
- `--help`, `--version`.

### Running tests

```bash
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
```

On a headless machine with a non-system Qt, also set `QT_PLUGIN_PATH` (so the `QSQLITE` and `offscreen` plugins are found) and `LD_LIBRARY_PATH` (Qt libraries), as appropriate.

## Architecture

```text
src/
  domain/     Pure domain types, validation, reminder schedule math, backup snapshot model
  data/       SQLite database/migrations, mappers, repositories, SQL helpers
  services/   Goal, plan, checklist, library, reminder, today, backup services
  platform/   Clock abstraction, notification port, Linux DBus notifier, reminder scheduler
  ui/         Theme, icons, formatting, reusable widgets, dialogs, pages, main window
  app/        Application entry point
tests/
  test_backend.cpp   Domain, persistence, services, scheduler, backup tests
  test_ui.cpp        Widget/dialog/page integration tests (Qt Test, offscreen)
docs/
  reviews/    Formal code-review records (CR-1 backend, CR-2 UI/integration)
  screenshots/ Visual QA screenshots
docs/final_report.yaml contains the machine-readable final delivery report.
```

Design notes:

- **Layered core.** `orkinizer_core` depends only on Qt Core/Sql (and DBus on Linux); UI code lives in `orkinizer_ui` and is thin over services.
- **Service boundary.** Validation, cleanup, timestamps, and cross-entity rules live in services so UI and backup paths behave consistently.
- **Reminder time model.** Each reminder stores its original local anchor date/time and IANA timezone plus the next UTC fire instant. Recurrence is always computed from the original local wall-clock anchor, so daily/weekly/monthly reminders keep their local time across DST changes.
- **Reminder firing.** The scheduler marks reminders `fired` in the database *before* sending a desktop notification, so a notification failure never loses a reminder. Missed reminders (due while the app was closed) move to `fired` at the next launch and are summarized in-app.
- **Import safety.** Import validates the entire document and checks every referenced ID before replacing anything, inside a transaction. A pre-import backup is written first.

## Behavior Notes and Limitations

- **Reminders only notify while Orkinizer is running.** There is no background daemon. Anything that came due while the app was closed is surfaced in the in-app due banner, the Today page, and the Reminders page at the next launch.
- **Import replaces, it does not merge.** This is intentional for predictability; an automatic `pre-import-*.json` safety backup is written into the `backups` folder next to the database before replacement.
- **Desktop notifications on Linux** use the freedesktop `org.freedesktop.Notifications` DBus service when available; otherwise the app falls back to in-app due banners.
- **Verified platform.** Automated tests and manual QA were run on Linux (Fedora 44, Qt 6.11.3). The code uses cross-platform Qt APIs and has platform guards for DBus, but Windows and macOS builds were not executed in this environment.
- **Fonts and icons.** Inter is bundled (SIL OFL 1.1); icons are original SVGs bundled via Qt resources.

## Backup Format

Exports are pretty-printed UTF-8 JSON with `"format": "orkinizer.backup"` and `"version": 1`. The document includes goals, plans, checklists (including tags), checklist items, notes (including tags), progress entries, and reminders. All IDs are UUIDs; all timestamps are ISO-8601 UTC ending in `Z`.

Unsupported format versions, malformed JSON, invalid records, duplicate IDs, or references to missing records are rejected without changing existing data.

## Third-Party Notices

See [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).
