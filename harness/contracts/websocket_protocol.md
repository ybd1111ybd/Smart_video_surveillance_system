# Contract: WebSocket Protocol

## Purpose

AI server pushes detection results, alarm events, heartbeat, and camera status to the Qt client through WebSocket/JSON.

## Transport Rules

- WebSocket never carries real-time video frames.
- Video is transported by RTSP/H.264.
- WebSocket endpoint default: `ws://<ai_server_host>:9000`.
- Text frames use UTF-8 JSON.
- Binary frames are not used in the current design.
- All timestamps use local time string format: `YYYY-MM-DD HH:mm:ss.SSS`.
- All bounding boxes use source frame pixel coordinates.

## Message Envelope

Every message must use this common envelope:

```json
{
  "version": "1.0",
  "type": "detection",
  "camera_id": 1,
  "timestamp": "2026-06-30 10:00:00.000",
  "sequence": 1024,
  "payload": {}
}
```

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `version` | string | yes | Protocol version, current value is `1.0` |
| `type` | string | yes | Message type |
| `camera_id` | integer | yes | Camera ID configured in server and client configs |
| `timestamp` | string | yes | Server-side event timestamp |
| `sequence` | integer | yes | Monotonic sequence per camera stream |
| `payload` | object | yes | Type-specific message body |

## Message Types

| Type | Direction | Description |
| --- | --- | --- |
| `detection` | AI server to Qt client | Detection and tracking results for one frame |
| `alarm` | AI server to Qt client | Alarm event notification |
| `heartbeat` | AI server to Qt client | Runtime heartbeat and performance status |
| `camera_status` | AI server to Qt client | Camera stream status changes |
| `error` | AI server to Qt client | Recoverable protocol or runtime error |

## Detection Message

Current implementation status: AI Server builds this JSON and broadcasts it through the Boost.Beast WebSocket server on port `9000`.

```json
{
  "version": "1.0",
  "type": "detection",
  "camera_id": 1,
  "timestamp": "2026-06-30 10:00:00.125",
  "sequence": 1024,
  "payload": {
    "frame": {
      "width": 1280,
      "height": 720,
      "pts_ms": 1719712800125
    },
    "objects": [
      {
        "track_id": 3,
        "class_id": 0,
        "class_name": "person",
        "confidence": 0.92,
        "bbox": {
          "x": 120,
          "y": 80,
          "w": 60,
          "h": 150
        }
      }
    ]
  }
}
```

Detection payload fields:

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `frame.width` | integer | yes | Source frame width |
| `frame.height` | integer | yes | Source frame height |
| `frame.pts_ms` | integer | no | Frame timestamp in milliseconds |
| `objects` | array | yes | Detection or tracking objects |
| `objects[].track_id` | integer | no | Tracking ID, omitted or `-1` if tracking is unavailable |
| `objects[].class_id` | integer | yes | Model class ID |
| `objects[].class_name` | string | yes | Model class name |
| `objects[].confidence` | number | yes | Detection confidence in `[0, 1]` |
| `objects[].bbox` | object | yes | Bounding box in source frame pixels |

Supported default class names:

```text
person
car
bicycle
motorcycle
helmet
```

## Alarm Message

```json
{
  "version": "1.0",
  "type": "alarm",
  "camera_id": 1,
  "timestamp": "2026-06-30 10:00:05.320",
  "sequence": 1025,
  "payload": {
    "alarm_id": 1001,
    "alarm_type": "intrusion",
    "alarm_level": "high",
    "track_id": 3,
    "class_name": "person",
    "confidence": 0.92,
    "bbox": {
      "x": 120,
      "y": 80,
      "w": 60,
      "h": 150
    },
    "roi_name": "front_gate_forbidden_area",
    "image_path": "deploy/ai_server/snapshots/camera_1/1001.jpg",
    "status": "unhandled"
  }
}
```

Alarm payload fields:

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `alarm_id` | integer | yes | Alarm record ID |
| `alarm_type` | string | yes | Alarm rule type |
| `alarm_level` | string | yes | `low`, `medium`, `high`, or `critical` |
| `track_id` | integer | no | Related track ID |
| `class_name` | string | no | Related object class |
| `confidence` | number | no | Related object confidence |
| `bbox` | object | no | Related object bounding box |
| `roi_name` | string | no | Related ROI name |
| `image_path` | string | no | Snapshot path relative to AI server deploy root |
| `status` | string | yes | `unhandled`, `processing`, `handled`, or `ignored` |

Supported alarm types:

```text
intrusion
loitering
people_count
no_helmet
vehicle
```

## Heartbeat Message

```json
{
  "version": "1.0",
  "type": "heartbeat",
  "camera_id": 1,
  "timestamp": "2026-06-30 10:00:10.000",
  "sequence": 1026,
  "payload": {
    "stream_status": "online",
    "inference_status": "running",
    "decode_fps": 25.0,
    "inference_fps": 24.5,
    "queue_size": 2,
    "gpu_enabled": true
  }
}
```

Heartbeat is sent every 3 seconds by default.

## Camera Status Message

```json
{
  "version": "1.0",
  "type": "camera_status",
  "camera_id": 1,
  "timestamp": "2026-06-30 10:00:12.000",
  "sequence": 1027,
  "payload": {
    "status": "reconnecting",
    "rtsp_url": "rtsp://192.168.1.20:8554/live",
    "reason": "read_timeout"
  }
}
```

Supported camera statuses:

```text
online
offline
reconnecting
disabled
error
```

## Error Message

```json
{
  "version": "1.0",
  "type": "error",
  "camera_id": 1,
  "timestamp": "2026-06-30 10:00:15.000",
  "sequence": 1028,
  "payload": {
    "code": "INFERENCE_TIMEOUT",
    "message": "Inference worker timeout",
    "recoverable": true
  }
}
```

## Client Handling Rules

- Qt client matches messages by `camera_id`.
- Qt client overlays detection boxes on the RTSP video window with the same `camera_id`.
- If exact timestamp alignment is unavailable, Qt client may use the latest detection result for near-real-time overlay.
- Qt client must ignore unknown fields.
- Qt client must ignore unsupported message types and may log them.
- Qt client must not assume every detection message has an alarm.

## Compatibility Rules

- New optional fields may be added without changing `version`.
- Removing or renaming required fields requires a protocol version change.
- Unknown fields must be ignored by receivers.
- Required fields must not be null.
