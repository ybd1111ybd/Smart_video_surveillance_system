# ADR 0002: Edge Dual-Mode Capture

## Status

Accepted

## Context

The ATK-IMX6U board has no exposed H.264 hardware encoder. The validated
`libx264` path cannot encode 640x480 at 30 fps in real time, while 320x240 at
15 fps is stable. The OV5640 can capture one 2592x1944 YUYV frame and FFmpeg
can convert it to a JPEG on the board. The primary product requirement is
periodic high-resolution observation rather than continuous high-resolution
monitoring.

## Decision

The edge uses two mutually exclusive camera modes:

1. The primary mode captures a 2592x1944 YUYV frame, converts it to JPEG, and
   later uploads it using a retryable file-transfer boundary.
2. The optional real-time mode uses 320x240 at 15 fps, `libx264` ultrafast and
   zerolatency, approximately 400 kb/s, GOP 15, and no B-frames.
3. A high-resolution snapshot must stop or pause real-time capture before
   changing `/dev/video1`, then restore real-time mode after the snapshot.
4. Images are transferred as files through HTTP/SFTP or a similar file
   transport. WebSocket remains JSON-only and does not carry image bytes.
5. Scheduling and upload stay disabled until retention, destination, and
   authentication settings are defined.

## Consequences

- The core workflow preserves the OV5640 five-megapixel image detail without
  requiring an H.264 hardware encoder.
- Optional live monitoring remains available at reduced resolution.
- Snapshot latency is measured in seconds and briefly interrupts live mode.
- An atomic directory lock coordinates camera ownership between snapshot and
  realtime processes and recovers locks left by exited owners.
- Snapshot retention and upload failure handling must be completed before a
  periodic timer is enabled.

## Implementation Status

- Snapshot capture is validated on the ATK-IMX6U at 2592x1944.
- Realtime publishing, graceful stop, and reconnect behavior are implemented
  and locally validated.
- On-board MediaMTX publish/pull is validated for 60 seconds with 150 frames
  decoded by the Qt RTSP probe.
- MediaMTX disconnect/recovery is validated: the edge wrapper restored the
  publisher automatically, Qt decoded 60 frames afterward, and graceful stop
  removed the PID file and camera lock.
- ADR 0008 now defines the production coordination policy: periodically stop
  the full realtime service, capture and enqueue 1280x720 evidence, and restore
  realtime only when it was previously active.
