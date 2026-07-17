# Contract: Behavior Guard WebSocket Protocol

## Transport

Default endpoint: `ws://<ai_server_host>:9000`. WebSocket carries structured
notifications only. RTSP/H.264 and JPEG bytes never use this channel. REST and
SQLite remain authoritative when a client misses events.

## Event Envelope

```json
{
  "version": "1.0",
  "event_id": "alarm-17-started",
  "event_type": "alarm.started",
  "occurred_at": "2026-07-17 10:00:00.000",
  "data": {}
}
```

Required fields are `version`, `event_id`, `event_type`, `occurred_at`, and a
JSON object `data`.

## Behavior Result

`event_type: behavior.result` is emitted after each completed analysis job.

```json
{
  "version": "1.0",
  "event_id": "job-42-result",
  "event_type": "behavior.result",
  "occurred_at": "2026-07-17 10:00:00.000",
  "data": {
    "request_id": "device-01-capture-42",
    "job_id": 42,
    "device_id": "device-01",
    "camera_id": 1,
    "captured_at": "2026-07-17 10:00:00.000",
    "image_url": "/api/v1/analysis/jobs/42/image",
    "behaviors": [
      {"type": "phone_call", "confidence": 0.88, "bbox": [96, 20, 84, 126]}
    ],
    "mock": false
  }
}
```

## Alarm Lifecycle

`alarm.started` and `alarm.recovered` are emitted after their SQLite transaction
commits. `data` contains `alarm_id`, `behavior_type`, `device_id`, and
`camera_id`. Ongoing hits update SQLite without broadcasting every observation.

The current HTTP acknowledgement returns the updated alarm immediately and is
stored in `alarm_events`; a separate `alarm.acknowledged` broadcast is not yet
part of v1.

## Client Rules

- Reject unknown protocol versions instead of guessing field meanings.
- Refresh REST state after `behavior.result` or `alarm.*` events.
- Play the audible notification only for `alarm.started`.
- Reconnect with delay and recover missed history through REST.
- The `behavior_guard` event endpoint requires the same token as REST. Native
  clients send `Authorization: Bearer <token>` during the upgrade. The browser
  dashboard uses `/events?access_token=<percent-encoded-token>` because the
  browser WebSocket API cannot set an Authorization header. Production must use
  TLS so the query credential is encrypted in transit.
- The historical RTSP/detection development server can omit the server token
  and remains unauthenticated for local probes.
