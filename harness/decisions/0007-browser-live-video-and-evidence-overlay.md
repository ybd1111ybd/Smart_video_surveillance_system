# ADR 0007: Browser Live Video and Evidence Overlay

## Status

Accepted as the target operator experience. Browser implementation is complete;
simultaneous board streaming and high-resolution capture remain a hardware task.

## Decision

The `behavior_guard` dashboard has two visual paths:

1. The board publishes the validated H.264/RTSP `/live` stream to MediaMTX.
   MediaMTX exposes its WebRTC player at `http://<host>:8889/live`, embedded in
   the dashboard. RTSP bytes are never sent through WebSocket.
2. An alarm detail loads its protected JPEG through the image-job API, loads the
   latest structured job result, and draws `smoking`/`phone_call` bounding boxes
   on a browser Canvas using original-image coordinates.

## Camera Ownership Constraint

The current board runtime treats `/dev/video1` as single-owner. Existing
realtime and high-resolution snapshot processes cannot safely run together.
Hardware integration must choose one of these implementations:

- preferred: one V4L2 capture owner fans frames to H.264 streaming and periodic
  JPEG evidence branches;
- fallback: briefly stop realtime streaming for a high-resolution snapshot and
  resume it, accepting a visible video interruption;
- low-resolution option: extract evidence frames from the RTSP stream on the
  server, avoiding camera contention at the cost of image detail.

The browser implementation does not hide this board-side limitation.
