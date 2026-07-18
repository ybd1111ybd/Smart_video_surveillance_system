# Contract: Behavior Guard HTTP API

## JSON Envelope

Every JSON endpoint returns this stable v1 envelope. JPEG endpoints remain
binary `image/jpeg` responses.

```json
{
  "version": "1.0",
  "code": "OK",
  "message": "success",
  "data": {}
}
```

Errors preserve the HTTP status and return `data: null`:

```json
{
  "version": "1.0",
  "code": "invalid_query",
  "message": "alarm filters are invalid",
  "data": null
}
```

## Authentication

All `/api/v1/*` requests require `Authorization: Bearer <token>`. `/health` and
static dashboard files are public in the development server.

## Create Analysis Job

`POST /api/v1/analysis/jobs` with `multipart/form-data`:

| Field | Value |
| --- | --- |
| `image` | JPEG, at most 8 MiB and 8192x8192 |
| `request_id` | Device-generated stable retry ID |
| `device_id` | Safe device identifier |
| `camera_id` | Positive integer |
| `profile` | `behavior_guard` |
| `captured_at` | Capture timestamp |
| `trigger` | `periodic` or `manual` |

`(device_id, request_id)` is unique. First submission returns `202`; a retry
returns `200` with the same `data.job_id`. Both update the `devices` row.

## Job Endpoints

- `GET /api/v1/analysis/jobs?limit=8&offset=0` returns the newest uploaded
  captures and analysis states for the dashboard.
- `GET /api/v1/analysis/jobs/{job_id}` returns job metadata and result in `data`.
- `GET /api/v1/analysis/jobs/{job_id}/image` returns protected JPEG bytes.
- `DELETE /api/v1/analysis/jobs/{job_id}` deletes one terminal capture, its
  database job/observations, and its stored JPEG.
- `DELETE /api/v1/analysis/jobs` deletes all terminal captures that are not
  retained as alarm evidence.

The job list response is paginated and includes an authenticated image URL:

```json
{
  "items": [
    {
      "request_id": "behavior-camera-01-uuid",
      "job_id": 80,
      "device_id": "behavior-camera-01",
      "camera_id": 1,
      "profile": "behavior_guard",
      "status": "completed",
      "captured_at": "2026-07-17 15:23:53.000",
      "trigger": "periodic",
      "image_url": "/api/v1/analysis/jobs/80/image",
      "result": {"behaviors": [], "mock": true},
      "error_message": null
    }
  ],
  "pagination": {"limit": 8, "offset": 0, "count": 1, "total": 80}
}
```

`limit` must be between 1 and 100 and `offset` must be non-negative. Image
bytes remain outside JSON and require the same Bearer token.

Capture deletion never removes `queued` or `running` jobs. A job referenced by
`behavior_alarms.first_job_id`, `behavior_alarms.latest_job_id`, or
`alarm_events.job_id` returns `409 job_in_use` for single deletion. Bulk cleanup
keeps those jobs and returns:

```json
{"deleted": 24, "protected": 2, "file_cleanup_failed": 0}
```

After the related alarm is deleted, its former evidence job becomes eligible
for capture cleanup. Database rows are committed before best-effort JPEG file
removal, and `file_cleanup_failed` exposes any orphan-file cleanup failures.

Model results use `behaviors[]` with bbox `[x, y, width, height]` in original
uploaded JPEG pixels. Model adapters must reverse preprocessing before storing.

## Dashboard Summary

`GET /api/v1/dashboard/summary` data:

```json
{
  "total": 12,
  "open": 3,
  "active": 2,
  "acknowledged": 1,
  "recovered": 9,
  "smoking": 8,
  "phone_call": 4,
  "devices": 2
}
```

## Alarm List

`GET /api/v1/alarms?type=&status=&limit=50&offset=0`

```json
{
  "items": [
    {
      "id": 17,
      "device_id": "device-01",
      "camera_id": 1,
      "behavior_type": "smoking",
      "status": "active",
      "started_at": "2026-07-17 10:00:00.000",
      "last_seen_at": "2026-07-17 10:00:05.000",
      "max_confidence": 0.91,
      "first_job_id": 41,
      "latest_job_id": 42,
      "occurrence_count": 2,
      "image_url": "/api/v1/analysis/jobs/42/image"
    }
  ],
  "pagination": {"limit": 50, "offset": 0, "count": 1, "total": 1}
}
```

## Alarm Detail And Acknowledgement

`GET /api/v1/alarms/{alarm_id}` adds database-backed detections and lifecycle:

```json
{
  "id": 17,
  "device_id": "device-01",
  "camera_id": 1,
  "behavior_type": "smoking",
  "status": "active",
  "latest_job_id": 42,
  "image_url": "/api/v1/analysis/jobs/42/image",
  "detections": [
    {"type": "smoking", "confidence": 0.91, "bbox": [12, 18, 90, 120]}
  ],
  "events": [
    {"id": 30, "event_type": "started", "occurred_at": "2026-07-17 10:00:00.000", "job_id": 42, "note": ""}
  ]
}
```

`POST /api/v1/alarms/{alarm_id}/acknowledge` accepts JSON
`{"note":"operator note"}`. Notes are limited to 500 characters. Only an
active alarm can be acknowledged; the update also appends an `alarm_events` row.

## Alarm Deletion

- `DELETE /api/v1/alarms/{alarm_id}` deletes one alarm and its cascaded
  lifecycle events. A missing alarm returns `404 alarm_not_found`.
- `DELETE /api/v1/alarms` deletes all alarms and their lifecycle events.

Both return `data.deleted`. Analysis jobs, behavior observations and JPEG
evidence remain available for audit and are handled by a separate retention
policy. If an active in-memory behavior continues after deletion, the next hit
creates a fresh alarm instead of leaving the dashboard silent.

## Devices

`GET /api/v1/devices` returns `data.items[]` with device ID, display name,
location, status, latest camera, last-seen timestamp and observation count.

## Frontend Contract

`client/web/api_contract.js` validates the envelope, alarm and capture-job
pagination, detail detections/events and WebSocket v1 messages.
`api_contract_probe.js` runs the same parser in Node during host verification.
