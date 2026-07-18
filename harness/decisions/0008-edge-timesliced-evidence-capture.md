# ADR 0008: Time-Sliced Realtime And High-Resolution Evidence Capture

## Status

Retained as the optional high-resolution/offline-queue fallback. It is no
longer the default after ADR 0009 because the measured 6-7 second capture cycle
interrupts the browser live stream.

## Context

The OV5640 capture node `/dev/video1` is a single-owner resource. The current
board image has no exposed H.264 hardware encoder, and the validated software
encoder can sustain 320x240 at 15 fps but cannot sustain 640x480 at 30 fps.
Smoking and phone-call evidence needs more detail than the live preview stream.

Capturing 1280x720 continuously and scaling one branch for H.264 would require
additional board CPU and memory bandwidth that has not been validated. Opening
the camera independently from the realtime and snapshot processes is unsafe.

## Decision

Use time-division camera ownership:

1. The normal state publishes 320x240 at 15 fps H.264 to MediaMTX.
2. At each configured evidence interval, the capture scheduler records whether
   the realtime SysV service is running and stops the entire service, including
   its supervisor and FFmpeg child.
3. After the camera lock is released, the scheduler captures one 1280x720 YUYV
   frame, converts it to JPEG, and atomically enqueues it for authenticated
   upload.
4. The scheduler restores realtime only when it was active before the capture.
5. Capture failure must not suppress realtime restoration. Upload failure does
   not discard the queued JPEG.

## Consequences

- `/dev/video1` always has at most one owner.
- The browser live stream is interrupted briefly during evidence capture.
- AI analysis and stored evidence use 1280x720 JPEG rather than the 320x240
  preview stream.
- Capture interval and skipped warm-up frames control the trade-off between
  detection frequency and visible stream interruption.
- A future PxP-backed single-owner fan-out may remove the interruption after
  board performance validation, but it is not required for this product.
