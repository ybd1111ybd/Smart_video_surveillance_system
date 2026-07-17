# ADR 0004: Board-Local Qt Preview With Remote AI Analysis

## Status

Accepted for the `face_access` product profile. The `compliance_audit` profile
defined by ADR 0005 is headless. The unified capture fan-out and ARM Qt
deployment are not implemented yet.

## Context

The target Qt UI runs on the display attached to the i.MX6ULL board. The
previous generic client design assumed that Qt ran on a separate Windows or
Ubuntu host and therefore decoded the same low-resolution RTSP/H.264 stream
that was sent across the network.

Using that network path for a board-local preview adds an unnecessary H.264
encode/decode round trip and limits the display to the validated remote stream
baseline of 320x240 at 15 fps. Opening `/dev/video1` independently from Qt and
the streamer is also unsafe because the current CSI/V4L2 path is treated as a
single-owner camera resource.

## Decision

1. The production Qt UI is deployed on the i.MX6ULL board display.
2. A single edge capture owner reads `/dev/video1` and fans each captured frame
   out to local-preview and remote-analysis branches.
3. The local-preview branch converts YUYV to a Qt-compatible image and renders
   it directly. It does not encode, publish, pull, or decode RTSP.
4. The remote-analysis branch scales frames to the board's sustainable encode
   profile, encodes H.264, and publishes RTSP to the AI server through
   MediaMTX.
5. The AI server performs decode, TensorRT inference, tracking, and alarm
   evaluation. It returns detection, alarm, heartbeat, and status messages over
   WebSocket/JSON; real-time video is never sent over WebSocket.
6. Qt uses a dual-view layout: the left pane always shows the latest local
   frame, while the right pane shows the cached frame matched to an AI result
   with detection boxes.
7. Qt maps returned boxes from analysis-frame dimensions onto the matched
   local-preview frame. It matches by `pts_ms` first; frame sequence is only a
   fallback when both paths share the same sequence domain.
8. High-resolution photo recognition is an optional mutually exclusive mode:
   pause the real-time camera path, capture a 2592x1944 JPEG, upload it to the
   AI server through a future still-image API, display returned results, and
   then resume real-time capture. The still-image API is not defined by this
   decision.
9. Host-side Qt RTSP playback remains a development and regression path, not
   the production board-local preview path.

## Target Flow

```mermaid
flowchart TD
    CAM[OV5640 camera<br/>/dev/video1] --> CAP[Single V4L2 capture owner]

    CAP --> PREVIEW[YUYV local-preview frame]
    PREVIEW --> CONVERT[YUYV to RGB/QImage]
    CONVERT --> LEFT[Qt left pane<br/>latest live frame]
    CONVERT --> CACHE[Recent frame cache<br/>1-3 seconds]

    CAP --> SCALE[Scale to remote-analysis profile<br/>validated baseline: 320x240 at 15 fps]
    SCALE --> ENC[libx264 H.264 encode]
    ENC --> RTSP[RTSP publish]
    RTSP --> MTX[MediaMTX]
    MTX --> DECODE[AI server FFmpeg decode]
    DECODE --> TRT[YOLOv8 TensorRT inference]
    TRT --> TRACK[Tracking and alarm rules]
    TRACK --> WS[WebSocket/JSON results]
    WS --> MATCH[Match by PTS<br/>sequence only in shared domain]
    CACHE --> MATCH
    MATCH --> RIGHT[Qt right pane<br/>matched frame + boxes]

    CAP -. mutually exclusive mode .-> PHOTO[2592x1944 JPEG snapshot]
    PHOTO -. future still-image API .-> PHOTOAI[AI server photo inference]
    PHOTOAI -. result JSON .-> RIGHT

    LEFT --> DISPLAY[Dual-view board UI, alarms,<br/>photo result and history]
    RIGHT --> DISPLAY
```

## Consequences

- Local display quality is no longer constrained by the 320x240 RTSP stream.
- The camera must be captured once and shared internally; the current separate
  snapshot/realtime scripts cannot provide simultaneous local preview and
  streaming without refactoring.
- The edge process must account for YUYV conversion, display copies, scaling,
  and software H.264 encoding within i.MX6ULL CPU and memory limits.
- Qt must be cross-compiled for ARMv7 and validated against the board's actual
  display backend (`linuxfb`, X11, or another QPA plugin).
- Detection coordinates are based on the remote analysis frame and therefore
  must be mapped to the local preview dimensions before drawing.
- The UI keeps a bounded frame cache. The host implementation uses three
  seconds or 90 frames; the target values must be measured on the 512 MB board.
- The existing host RTSP probes remain useful for transport regression tests.
