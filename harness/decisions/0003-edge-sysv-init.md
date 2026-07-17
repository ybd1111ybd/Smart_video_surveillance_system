# ADR 0003: ATK-IMX6U Uses SysVinit Supervision

## Status

Accepted

## Context

The target ATK-IMX6U Yocto image does not contain systemd or `systemctl`.
PID 1 uses `/etc/inittab`, the default runlevel is 5, services are managed by
`/etc/init.d` and `/etc/rc*.d`, and both `start-stop-daemon` and `update-rc.d`
are available. Creating `/etc/systemd/system` would not provide service
management on this image.

The realtime RTSP wrapper already recovers FFmpeg/MediaMTX failures, but a
separate process-level supervisor is needed when the wrapper itself exits
abnormally.

## Decision

1. SysVinit is the primary service mechanism for the ATK-IMX6U target image.
2. `edge_realtime_supervisor` launches the realtime wrapper, restarts it after
   abnormal exits, and does not restart configuration failures (exit code 2).
3. `/etc/init.d/smart-video-edge-realtime` manages the supervisor with
   `start-stop-daemon` and a PID file under `/var/run`.
4. `update-rc.d` registers runlevel links after manual validation succeeds.
5. The systemd unit remains an optional template for other Embedded Linux
   images, but it is not installed on the current ATK Yocto image.

## Consequences

- Wrapper-level RTSP reconnect and supervisor-level process restart remain
  separate and independently testable.
- A forced wrapper crash can leave stale runtime files; the existing PID and
  camera-lock recovery paths clean them when the supervisor restarts it.
- Boot registration must use SysV runlevel links and cannot be tested with
  `systemctl` or `journalctl` on this board.
- Supervisor logs are written to
  `/opt/smart_video/edge/logs/edge-supervisor.log`.
