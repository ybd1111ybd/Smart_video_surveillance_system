# ADR 0009: Continuous Stream With Server-Side Evidence Sampling

## Status

Accepted with the measured 320x240@15 H.264 profile as the default. The attempted
640x480 software H.264 profile was rejected after live validation. ADR 0008
remains available as a high-resolution evidence fallback.

## Context

The ADR 0008 time-sliced path stops the board RTSP publisher, captures one
1280x720 JPEG, and restarts streaming. Board measurements show each cycle takes
about 6-7 seconds, which creates an unacceptable interruption in the browser
live view.

The OV5640 driver exposes native 640x480 at 15 or 30 fps. The i.MX6ULL image has
no usable H.264 hardware encoder. The initial `libx264` 640x480@30 benchmark ran
at only 0.426x. A later 640x480@8 configuration still delivered only about 56
frames in 15 seconds (roughly 3.7 fps) to an RTSP reader and accumulated severe
latency. Reducing the requested output rate does not make this VGA software
H.264 path suitable for live monitoring.

## Decision

1. The board remains the single owner of `/dev/video1` and continuously captures
   YUYV 320x240 at 15 fps.
2. FFmpeg publishes the measured real-time-safe 320x240 at 15 fps, 400 kb/s,
   GOP 15 H.264 stream to MediaMTX.
3. The browser reads the same MediaMTX path through WebRTC without scheduled
   publisher interruption.
4. An AI-server sampler opens the RTSP path as an independent reader every five
   seconds, decodes one 320x240 JPEG, and submits it to the existing authenticated
   `analysis_jobs` API on localhost.
5. The server sampler uses the existing behavior pipeline, SQLite persistence,
   alarm lifecycle, and browser capture list. It never opens the board camera.
6. ADR 0008, the board uploader, durable queue, and 1280x720 time-sliced capture
   remain packaged as an explicit fallback. When that fallback is enabled, the
   server sampler must be disabled to avoid duplicate jobs.

## Flow

```text
OV5640 /dev/video1 (single owner)
  -> YUYV 320x240@15 capture
  -> libx264 400 kb/s -> RTSP /live -> MediaMTX
                                      +-> WebRTC -> browser live view
                                      +-> server sampler every 5 seconds
                                            -> 320x240 JPEG
                                            -> analysis_jobs
                                            -> model/rules/SQLite/alarms
```

## Consequences

- The live view no longer has periodic 6-7 second capture gaps.
- Evidence resolution decreases from 1280x720 fallback snapshots to the
  320x240 stream frame.
- Smooth VGA live video requires moving compression off the i.MX6ULL. A future
  candidate is board-side 640x480 MJPEG plus host-side H.264 transcoding; it
  must pass board encoder and MediaMTX codec validation before adoption.
- If the board-to-server RTSP link is unavailable, both live video and new
  evidence sampling stop. The retained ADR 0008 uploader is the option when
  durable disconnected evidence is more important than uninterrupted preview.
- The server sampler reconnects for each evidence frame. This is simple and
  isolates failures, but creates one short RTSP reader session per interval.
