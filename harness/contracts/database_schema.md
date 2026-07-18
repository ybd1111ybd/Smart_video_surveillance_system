# Contract: Database Schema

## Versioning

SQLite schema versions are registered in `schema_migrations` and applied at
`image_job_server` startup by `SqliteSchemaMigrator` in one transaction.
Human-readable SQL mirrors live in `database/migrations/`.

| Version | Name | Tables |
| --- | --- | --- |
| 1 | `behavior_guard_analysis_jobs` | `analysis_jobs` |
| 2 | `behavior_observations_and_alarms` | `behavior_observations`, `behavior_alarms` |
| 3 | `devices_and_alarm_events` | `devices`, `alarm_events` |

If an old `analysis_jobs` table accepts `face_access` or `compliance_audit`, it
is renamed to `analysis_jobs_legacy_dual_profile`. Rows are preserved but are
not mixed into the active product tables. If that archive already exists, the
migrator stops and requires manual review instead of overwriting data.

## Active Tables

### `analysis_jobs`

Authoritative JPEG task record. `(device_id, request_id)` is unique, `profile`
must be `behavior_guard`, and `trigger` is `periodic` or `manual`. Status moves
through `queued`, `running`, then `completed` or `failed`.

### `behavior_observations`

Normalized model/mock candidates by job, device, camera, type, confidence,
original-image bbox and capture time. Types are `smoking` and `phone_call`.

### `behavior_alarms`

One row per confirmed behavior episode. It stores active/acknowledged/recovered
state, first/latest evidence job, occurrence count, maximum confidence and
operator acknowledgement fields.

### `devices`

One row per authenticated edge device. Every accepted or idempotently retried
upload updates its latest camera, last-seen time and online state.

### `alarm_events`

Append-only lifecycle records for `started`, `acknowledged`, and `recovered`.
They reference the alarm and, when applicable, the evidence job.

Deleting an alarm cascades only to `alarm_events`. Analysis jobs, normalized
observations and JPEG files are intentionally retained for audit and later
retention-policy cleanup.

## Integrity Rules

- Foreign keys are enabled for every repository connection.
- Confidence is constrained to `[0, 1]`; bbox width/height cannot be negative.
- Behavior and status values are constrained in SQLite, not only in HTTP code.
- Migration, device registration, detections and event history are covered by
  `ai_server_schema_migration_probe` and `ai_server_behavior_probe`.
