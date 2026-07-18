# ATK-IMX6U Edge Runbook

This runbook validates the deploy package against the OV5640 board. Commands
marked **WSL** run at the `ybd@ybd` prompt. Commands marked **board** run at the
`root@ATK-IMX6U` prompt.

## Default ADR 0009 Runtime

The production default no longer pauses the publisher for evidence capture.
The board continuously publishes the measured 320x240@15, 400 kb/s H.264
profile. The AI server samples `/live` every five seconds. A live 640x480@8
trial delivered only about 3.7 fps and severe accumulated latency, so it is not
a supported profile on the current software-only board image.

After copying the rebuilt deploy package to `/opt/smart_video/edge`, configure
and restart on the **board**:

```sh
cp /opt/smart_video/edge/config/edge-realtime.env.example \
  /opt/smart_video/edge/config/edge-realtime.env
sed -i 's#^EDGE_RTSP_URL=.*#EDGE_RTSP_URL=rtsp://169.254.238.47:8554/live#' \
  /opt/smart_video/edge/config/edge-realtime.env
/etc/init.d/smart-video-edge-capture stop 2>/dev/null || true
/etc/init.d/smart-video-edge-realtime restart
tail -n 30 /opt/smart_video/edge/logs/edge-supervisor.log
```

Expected publisher text is `Publishing 320x240@15 H.264`. Verify that browser
latency remains bounded while the browser and server sampler read concurrently.
Smooth 640x480 requires a separate board-MJPEG/host-H.264 transcoding design;
do not raise the current `libx264` profile back to VGA.

The time-sliced sections below are retained as the ADR 0008 high-resolution and
offline-queue fallback. Do not run `smart-video-edge-capture` while the AI
server RTSP sampler is enabled, or duplicate analysis jobs will be generated.

## Build The Deploy Package

Run host-only probes on **WSL**:

```bash
cmake -S . -B build/edge -DBUILD_EDGE=ON
cmake --build build/edge
build/edge/edge/bin/edge_upload_queue_probe
```

Host uploader binaries remain under `build/edge/edge/bin/` and must not be
copied to the ARM board. Build the actual board executable with the official
ATK/NXP Poky SDK:

```bash
cmake -S . -B build/edge-poky \
  -DBUILD_EDGE=ON \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/imx6ull-poky-sdk.cmake
cmake --build build/edge-poky -j2
file deploy/edge_imx6ull/bin/edge_image_uploader
```

The final output must report ARM ELF32, EABI5, hard-float, dynamically linked,
with interpreter `/lib/ld-linux-armhf.so.3`. The default SDK root is
`/opt/fsl-imx-x11/4.1.15-2.1.0`.

The build packages these files under `deploy/edge_imx6ull/bin/`:

- `edge_capture_snapshot`
- `edge_stream_realtime`
- `edge_realtime_supervisor`
- `edge_image_uploader` (only after ARM cross-build)
- `edge_capture_and_enqueue`
- `edge_upload_daemon`
- `edge_upload_supervisor`
- `edge_behavior_capture_scheduler`
- `edge_wifi_manager`
- `camera_lock.sh`

## WiFi Production Transport

WiFi is the ADR 0010 production link. Keep Ethernet or serial connected during
the first setup. The package contains `bin/edge_wifi_manager`,
`bin/edge_wifi_supervisor`,
`config/edge-wifi.env.example`, and `init.d/smart-video-edge-wifi`.

On the **board**, create the local secret file without committing it:

```sh
cp /opt/smart_video/edge/config/edge-wifi.env.example \
  /opt/smart_video/edge/config/edge-wifi.env
chmod 600 /opt/smart_video/edge/config/edge-wifi.env
vi /opt/smart_video/edge/config/edge-wifi.env
```

Set `EDGE_WIFI_SSID`, `EDGE_WIFI_PASSPHRASE`, and set
`EDGE_WIFI_CHECK_HOST` to the Windows WLAN IPv4 address. Then install and test:

```sh
cp /opt/smart_video/edge/init.d/smart-video-edge-wifi /etc/init.d/
chmod +x /opt/smart_video/edge/bin/edge_wifi_manager \
  /opt/smart_video/edge/bin/edge_wifi_supervisor \
  /etc/init.d/smart-video-edge-wifi
/etc/init.d/smart-video-edge-wifi start
/etc/init.d/smart-video-edge-wifi status
update-rc.d smart-video-edge-wifi defaults 18
find /etc/rc?.d -name '*smart-video-edge-wifi' -ls
```

Do not treat the init script's presence as boot registration. Before reboot,
verify runlevels 2-5 contain `S18smart-video-edge-wifi`; realtime is registered
at `S20` and otherwise starts without a WLAN transport.

The manager writes `/var/lib/connman/svss-wifi.config` with mode 600, restarts
ConnMan when recovery is required, enables WiFi, waits for DHCP, and checks the
Windows host. The persistent supervisor retries link loss but does not restart
WiFi when only the Windows host is offline. Repeated SysV starts are idempotent,
and the stop action leaves WiFi enabled by default.

Inspect persistent recovery with:

```sh
/etc/init.d/smart-video-edge-wifi status
tail -n 50 /opt/smart_video/edge/logs/edge-wifi-supervisor.log
```

Update `/opt/smart_video/edge/config/edge-realtime.env` so `EDGE_RTSP_URL`
targets the Windows WLAN address, for example:

```sh
EDGE_RTSP_URL=rtsp://192.168.1.100:8554/live
```

Do not use the WSL `eth1` address as the wireless RTSP destination. On Windows,
Docker must publish TCP 8554 and the administrator firewall rule must allow the
board WiFi address. Prefer a router DHCP reservation for the board instead of
committing a site-specific static IP.

## Validate The Offline Upload Queue

Start `image_job_server` on **WSL** as described in
`deploy/ai_server/RUNBOOK.md`, listening on `0.0.0.0:8080`. If Windows Firewall
blocks the direct Ethernet link, add an inbound TCP 8080 rule scoped to the
board address, following the same restrictions used for RTSP port 8554.

On **board**, install local upload configuration:

```bash
cd /opt/smart_video/edge
cp config/edge-upload.env.example config/edge-upload.env
chmod 600 config/edge-upload.env
```

Edit `edge-upload.env`: set `EDGE_UPLOAD_ENDPOINT` to the WSL Ethernet address
and set `EDGE_DEVICE_TOKEN` to the same secret used by `image_job_server`.

Capture and atomically enqueue one JPEG:

```bash
cd /opt/smart_video/edge
scripts/start.sh snapshot-enqueue --width 1280 --height 720 --skip-frames 15
find /var/lib/smart_video/upload_queue/pending -maxdepth 2 -type f -ls
```

For a one-shot drain, export `EDGE_DEVICE_TOKEN`, then run:

```bash
scripts/start.sh upload-drain \
  --queue-dir /var/lib/smart_video/upload_queue \
  --endpoint http://<host-edge-ip>:8080/api/v1/analysis/jobs
```

Exit code `10` means a retryable failure was persisted; it does not mean the
JPEG was lost. HTTP 200/202 removes the pending directory. Permanent 4xx
responses move the job to `failed/` for operator inspection. Pending plus
failed jobs share the configured count and byte limits; new captures are
rejected when full.

Install and start the continuous uploader on **board**:

```bash
cp init.d/smart-video-edge-uploader /etc/init.d/
chmod +x /etc/init.d/smart-video-edge-uploader
/etc/init.d/smart-video-edge-uploader start
/etc/init.d/smart-video-edge-uploader status
tail -n 30 logs/edge-uploader.log
```

Recovery test:

1. Stop `image_job_server` on WSL.
2. Run `scripts/start.sh snapshot-enqueue` twice on the board.
3. Confirm two pending job directories remain across uploader restart.
4. Restart `image_job_server` with the same database and token.
5. Confirm `pending/` becomes empty and each request creates one server job.

Register startup only after this recovery test passes:

```bash
update-rc.d smart-video-edge-uploader defaults
```

## Start The Upstream RTSP Server

Run on **WSL**:

```bash
docker rm -f svss-mediamtx 2>/dev/null || true
docker run -d --name svss-mediamtx \
  -p 8554:8554 \
  -p 8889:8889 \
  -p 8189:8189/udp \
  bluenviron/mediamtx:latest
```

If WSL reports that `docker-credential-desktop.exe` is not found, add the
Docker Desktop helper directory to the current shell first:

```bash
export PATH="$PATH:/mnt/c/Program Files/Docker/Docker/resources/bin"
```

Find the WSL/Windows Ethernet address that is directly connected to the board:

```bash
ip -4 -br addr show eth1
```

Use the reported address as `<host-edge-ip>`. The current link-local address is
not a deployment default and can change after reconnecting the cable.

Docker port publication does not bypass Windows Firewall. In an elevated
**Windows PowerShell**, allow only the current board address to reach RTSP:

```powershell
New-NetFirewallRule `
  -DisplayName "SVSS MediaMTX RTSP" `
  -Direction Inbound `
  -Action Allow `
  -Protocol TCP `
  -LocalPort 8554 `
  -RemoteAddress 169.254.219.210 `
  -Profile Any
```

Update the scoped remote address when the board link-local address changes.

## Copy The Deploy Package

Run on **WSL**:

```bash
ssh -o HostKeyAlgorithms=+ssh-rsa root@169.254.219.210 \
  'mkdir -p /tmp/smart_video_edge/logs /tmp/smart_video_edge/snapshots'

scp -O -o HostKeyAlgorithms=+ssh-rsa -r \
  deploy/edge_imx6ull/bin \
  deploy/edge_imx6ull/config \
  deploy/edge_imx6ull/scripts \
  deploy/edge_imx6ull/init.d \
  deploy/edge_imx6ull/systemd \
  root@169.254.219.210:/tmp/smart_video_edge/
```

The `169.254.219.210` board address is also link-local and can change.

## Validate Snapshot Mode

Run on **board**:

```bash
cd /tmp/smart_video_edge
scripts/start.sh snapshot --output /tmp/edge-snapshot.jpg
file /tmp/edge-snapshot.jpg
```

Snapshot and realtime modes use the same camera lock and cannot run together.
Production periodic capture coordinates them by stopping realtime before the
snapshot and restoring it afterward; it never opens `/dev/video1` twice.

## Validate Time-Sliced Evidence Capture

Install the realtime, uploader, and capture service files on **board** after
copying the latest deploy package to `/opt/smart_video/edge`:

```bash
cp /opt/smart_video/edge/init.d/smart-video-edge-realtime /etc/init.d/
cp /opt/smart_video/edge/init.d/smart-video-edge-uploader /etc/init.d/
cp /opt/smart_video/edge/init.d/smart-video-edge-capture /etc/init.d/
chmod +x /etc/init.d/smart-video-edge-*
```

The default `edge-upload.env.example` uses 1280x720 evidence frames and pauses
the realtime SysV service around each capture. Copy it to `edge-upload.env`, set
the real HTTP endpoint/token, and keep `edge-realtime.env` configured with the
MediaMTX RTSP URL.

Start realtime and run exactly one coordinated capture first:

```bash
/etc/init.d/smart-video-edge-realtime start
cd /opt/smart_video/edge
bin/edge_behavior_capture_scheduler --once --interval 30

/etc/init.d/smart-video-edge-realtime status
find /var/lib/smart_video/upload_queue/pending -maxdepth 2 -type f -ls
tail -n 40 logs/edge-supervisor.log
```

Expected order is:

```text
realtime service running
  -> stop supervisor and FFmpeg
  -> camera lock released
  -> capture 1280x720 JPEG and enqueue it
  -> restart realtime service
```

The browser live video briefly disconnects while the camera changes resolution.
MediaMTX keeps running and accepts the board publisher again after capture. The
current embedded WebRTC player may require the dashboard's reconnect action if
its existing reader session does not recover automatically. If capture fails,
the scheduler still attempts to restore the previous realtime state. If
realtime was stopped before the cycle, the scheduler leaves it stopped.

After the one-shot check passes, start the continuous services:

```bash
/etc/init.d/smart-video-edge-uploader start
/etc/init.d/smart-video-edge-capture start
/etc/init.d/smart-video-edge-capture status
tail -n 40 /opt/smart_video/edge/logs/edge-capture-scheduler.log
```

Choose the production interval after measuring the interruption on the board.
The template remains at 5 seconds for behavior sampling, but a 15-30 second
interval gives a less disruptive live preview during early validation.

Register boot order only after the one-shot and outage-recovery checks pass:

```bash
update-rc.d smart-video-edge-realtime defaults 20
update-rc.d smart-video-edge-uploader defaults 21
update-rc.d smart-video-edge-capture defaults 22
```

## Publish RTSP For 60 Seconds

Run on **board**, replacing `<host-edge-ip>`:

```bash
cd /tmp/smart_video_edge
scripts/start.sh realtime \
  --rtsp-url rtsp://<host-edge-ip>:8554/live \
  --duration 60
```

The validated software baseline is H.264 Constrained Baseline, 320x240 at
15 fps, approximately 400 kb/s, GOP 15, and no B-frames.

While the board command is running, open a second **WSL** terminal and pull 150
frames:

```bash
deploy/qt_client/scripts/start.sh rtsp rtsp://127.0.0.1:8554/live 150
```

Expected results:

- MediaMTX accepts the publisher on `/live`.
- The board reports approximately 15 fps and a speed near `1.0x`.
- The Qt RTSP probe decodes 150 frames without an RTSP or H.264 error.
- The board removes `logs/edge_realtime.pid` and releases `logs/camera.lock`
  after the 60-second run.

Validated result: the Qt probe consumed 150 consecutive 320x240 RGB24 frames,
230400 bytes per frame, while MediaMTX reported one H.264 publisher and one TCP
reader on `/live`.

## Run Until Stopped

Start on **board** without `--duration`:

```bash
cd /tmp/smart_video_edge
scripts/start.sh realtime --rtsp-url rtsp://<host-edge-ip>:8554/live
```

From a second **board** shell, stop it gracefully:

```bash
cd /tmp/smart_video_edge
scripts/stop.sh
```

If MediaMTX becomes unavailable, the realtime wrapper keeps the camera lock and
retries after two seconds. Stop the wrapper with `scripts/stop.sh` even while it
is waiting to reconnect.

Validated recovery result: after MediaMTX stopped and restarted, the existing
edge wrapper restored `/live`, the Qt probe decoded 60 frames, and `stop.sh`
removed both the realtime PID file and camera lock.

## Validate The Realtime SysV Watchdog

Install the staged package on **board**:

```bash
mkdir -p /opt/smart_video/edge
cp -R /tmp/smart_video_edge/. /opt/smart_video/edge/
cp /opt/smart_video/edge/config/edge-realtime.env.example \
  /opt/smart_video/edge/config/edge-realtime.env
cp /opt/smart_video/edge/init.d/smart-video-edge-realtime \
  /etc/init.d/
chmod +x /etc/init.d/smart-video-edge-realtime
```

The example environment contains the current WSL link-local RTSP address.
Update `edge-realtime.env` whenever the address changes.

Start and inspect the service on **board**:

```bash
/etc/init.d/smart-video-edge-realtime start
/etc/init.d/smart-video-edge-realtime status
tail -n 30 /opt/smart_video/edge/logs/edge-supervisor.log
```

Test process-level restart by killing only the realtime wrapper, leaving the
supervisor alive:

```bash
OLD_PID="$(cat /opt/smart_video/edge/logs/edge_realtime.pid)"
kill -KILL "$OLD_PID"
sleep 5
NEW_PID="$(cat /opt/smart_video/edge/logs/edge_realtime.pid)"
printf 'old_pid=%s new_pid=%s\n' "$OLD_PID" "$NEW_PID"
```

The service must remain running with a nonzero `NEW_PID` different from
`OLD_PID`. The restarted wrapper terminates the orphaned FFmpeg process and
recovers the stale wrapper PID file and camera lock left by the forced
`SIGKILL`.

Stop and verify cleanup:

```bash
/etc/init.d/smart-video-edge-realtime stop
test ! -e /opt/smart_video/edge/logs/edge_realtime.pid && echo "PID cleaned"
test ! -e /opt/smart_video/edge/logs/edge_realtime.pid.ffmpeg && echo "FFmpeg PID cleaned"
test ! -e /opt/smart_video/edge/logs/camera.lock && echo "Camera lock cleaned"
```

After manual validation, register boot-time startup on **board**:

```bash
update-rc.d smart-video-edge-realtime defaults
```

The current ATK Yocto image uses SysVinit and has no `systemctl`. The systemd
unit in the deploy package is an optional template for other target images and
must not be copied into `/etc/systemd/system` on this board.

The board also contains a limited BusyBox `start-stop-daemon` under `/sbin`.
The init script deliberately uses `/usr/sbin/start-stop-daemon`, whose
`--status`, `--chdir`, and PID-file lifecycle options were verified on the
target image.

## Troubleshooting

`404 Not Found` from the Qt probe means MediaMTX is reachable but no publisher
is currently online at `/live`. Start the board publisher before the probe.

`RTP packets are too big ... remuxing them into smaller ones` is informational;
MediaMTX repacketizes the stream and readers can continue normally.

MediaMTX container logs are available only from **WSL**:

```bash
docker logs --tail 50 svss-mediamtx
```

## Clean Runtime Captures

Run on **board**:

```bash
rm -f /tmp/edge-snapshot.jpg /tmp/ov5640*.jpg /tmp/ov5640*.bmp \
  /tmp/ov5640*.png /tmp/ov5640*.yuyv /tmp/ov5640*.h264
```
