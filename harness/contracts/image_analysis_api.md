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

- `GET /api/v1/analysis/jobs/{job_id}` returns job metadata and result in `data`.
- `GET /api/v1/analysis/jobs/{job_id}/image` returns protected JPEG bytes.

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

## Devices

`GET /api/v1/devices` returns `data.items[]` with device ID, display name,
location, status, latest camera, last-seen timestamp and observation count.

## Frontend Contract

`client/web/api_contract.js` validates the envelope, alarm pagination, detail
detections/events and WebSocket v1 messages. `api_contract_probe.js` runs the
same parser in Node during host verification.
