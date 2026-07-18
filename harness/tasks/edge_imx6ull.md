# Task: Edge i.MX6ULL

## Scope

端侧默认负责 `behavior_guard` 320x240@15 连续 H.264 发布和设备守护，不执行 AI 推理，也不部署生产 Qt。周期照片由 AI 服务器从 RTSP 取帧；端侧分时抓拍、认证上传和离线队列作为回退保留。

目标端侧设备为 ATK-IMX6U（i.MX6ULL），摄像头为 OV5640。板卡已可用，当前正在验证真实采集、编码和推流链路。

## Read When Needed

- `ARCHITECTURE.md` 中“边缘端架构设计”和“部署架构”的相关章节。
- `harness/context/build_context.md`
- `harness/context/run_context.md`

## Directories

- Source: `edge/`
- Deploy: `deploy/edge_imx6ull/`

## Boundaries

- 不依赖 CUDA、TensorRT、OpenCV DNN。
- 不保存报警数据库。
- 不通过 WebSocket 发送检测结果。
- JPEG 通过 HTTP multipart 上传，不放入 WebSocket。
- 唯一上传 profile 为 `behavior_guard`。

## Expected Outputs

- 端侧可执行程序放入 `deploy/edge_imx6ull/bin/`。
- 端侧配置放入 `deploy/edge_imx6ull/config/`。
- 启停脚本放入 `deploy/edge_imx6ull/scripts/`。
- systemd 服务放入 `deploy/edge_imx6ull/systemd/`。

## Current Hardware Status

- Board OS: Linux 4.1.15, ARMv7, approximately 512 MB RAM.
- Capture node: `/dev/video1` (`mx6s-csi`).
- Processing node: `/dev/video0` (`PxP`).
- Capture formats: `RGB565`, `JPEG`, and `YUYV`; 640x480 supports 15/30 fps.
- JPEG caveat: the first 640x480 request produced a 614400-byte raw frame and an empty returned pixel format, so compressed JPEG output is not validated.
- Available tools: `v4l2-ctl`, FFmpeg, and GStreamer 1.0.
- Validated capture: YUYV 640x480, 614400 bytes per frame; FFmpeg 3.0 converts the raw frame to a 640x480x24 BMP.
- Visual result: a well-lit capture after skipping 60 frames has correct layout and color with no tearing or YUYV byte-order issue; the first dark image was caused by the environment.
- Software encoder: board FFmpeg 3.0 is built with `libx264`.
- Encoding result: `libx264` ultrafast/zerolatency at 640x480@30 fps runs at only `0.426x` (about 13 output fps, 221 duplicate frames out of 300) and is not real-time capable.
- Hardware encoder inventory: no `/dev/mxc_vpu` or `/dev/vpu`, and no GStreamer `v4l2h264enc`, `imxvpuenc_h264`, or `vpuenc_h264`; the current image exposes no H.264 hardware encoder path.
- Validated software baseline: YUYV 320x240@15 fps to `libx264` ultrafast/zerolatency, Constrained Baseline, about 400 kb/s, GOP 15, no B-frames; 150 frames ran at 15 fps and `1.02x` with no duplicates or drops.
- Current default design: the board continuously publishes the validated 320x240@15, 400 kb/s H.264 profile and the server samples evidence from RTSP. A 640x480@8 trial delivered only about 3.7 fps with severe latency and is rejected. Manual 2592x1944 and time-sliced 1280x720 capture remain fallback modes.
- Snapshot implementation: `edge/scripts/capture_snapshot.sh` validates parameters and raw size, converts YUYV with FFmpeg, cleans temporary files, and atomically publishes the JPEG.
- Local validation: shell syntax, CMake packaging, direct dry-run, and deploy-launcher dry-run pass; expected 2592x1944 YUYV size is 10077696 bytes.
- Board validation: one 2592x1944 capture produced a 1523217-byte baseline JPEG in 6.130 seconds; high-resolution capture ran at about 4-7 fps despite the 15 fps request.
- Host inspection: the 2592x1944 frame has no tearing, row corruption, or cropping, but the indoor sample is noisy, slightly blue-purple, and soft; useful 5MP detail still needs a well-lit text-chart and focus test.
- Camera coordination: snapshot and realtime modes share an atomic directory lock with owner PID/mode metadata and stale-lock recovery.
- Realtime implementation: `edge_stream_realtime` defaults to the measured 320x240@15, 400 kb/s H.264 profile with explicit RTSP URL, PID cleanup, signal handling and reconnect retries. VGA H.264 is not viable on the current software-only board image.
- Deploy integration: `start.sh realtime` and `stop.sh` are packaged; the RTSP URL has no unsafe default and must come from `--rtsp-url` or `EDGE_RTSP_URL`.
- Local validation: syntax, argument rejection, normal cleanup, bounded retries, lock contention, PID stop, CMake packaging, and deploy dry-runs pass.
- End-to-end validation: the board published H.264 to MediaMTX for 60 seconds; the Qt RTSP probe consumed 150 consecutive 320x240 RGB24 frames (230400 bytes each), and runtime PID/lock cleanup passed.
- Recovery validation: stopping and restarting MediaMTX caused the existing wrapper to restore the H.264 publisher automatically; the Qt probe then decoded 60 frames, and `stop.sh` cleaned the PID file and camera lock.
- Init system: the ATK Yocto image uses SysVinit runlevel 5 with `start-stop-daemon` and `update-rc.d`; it has no systemd.
- SysV implementation: `edge_realtime_supervisor` restarts abnormal wrapper exits but not configuration exit code 2, and `/etc/init.d/smart-video-edge-realtime` manages the supervisor PID and lifecycle.
- Host link: WSL2 direct Ethernet and SSH verified; current link-local addresses are dynamic and are not deployment defaults.
- Shared uploader: host implementation provides raw HTTP multipart without runtime curl/libcurl, Bearer token, persistent bounded queue, exponential retry, permanent-failure isolation, and `enqueue/drain/run` commands.
- Capture integration: `edge_capture_and_enqueue` captures a JPEG, preserves one request ID in queue metadata, and removes only the temporary staging copy after atomic enqueue.
- Upload supervision: `edge_upload_daemon` and `smart-video-edge-uploader` provide continuous SysV-managed drain using root-owned `edge-upload.env`.
- Cross-build status: the official ATK/NXP Poky 4.1.15-2.1.0 SDK uploader runs on the board with the expected ARMv7 hard-float loader and libraries.
- Upload validation: a real 1280x720 capture produced a 78,284-byte JPEG, entered the persistent queue, survived server unavailability, then uploaded with the same request ID as HTTP 202/job 1 and cleared pending state.
- Dashboard validation: the real board JPEG reached SQLite and the browser evidence view; mock smoking output supplied the temporary classification and bbox until the user model is integrated.
- Browser video validation: the board realtime profile published OV5640 H.264 to MediaMTX `/live`, and the production dashboard displayed it through WebRTC with localhost ICE advertisement.
- Periodic scheduler: `edge_behavior_capture_scheduler` supports configurable interval, one-shot operation, host dry-run, and ADR 0008 time slicing. It records realtime state, stops the complete SysV realtime service, waits for the camera lock, captures/enqueues 1280x720 evidence, and restores realtime even after capture failure. The state-machine probe passes; board interruption timing, SysV installation, reboot, multi-job outage and long-run validation remain pending.
- Default evidence path: AI-server `rtsp_frame_sampler` reads `/live` every five seconds and submits a 320x240 JPEG without opening `/dev/video1` or stopping the publisher. ADR 0008 must only be enabled together with disabling this sampler.
- WiFi deployment: `edge_wifi_manager` handles protected ConnMan provisioning, interface bring-up, delayed service discovery, explicit association, DHCP and host checks. `edge_wifi_supervisor` persists after boot, retries when the interface loses IPv4, preserves WiFi during server-only outages and makes repeated SysV starts safe over wireless SSH. USB_HOST2 RTL8188EU association, disconnect recovery, DHCP lease `10.132.143.105/24` and unattended reboot-to-RTSP recovery are validated.

## Hardware Validation Queue

- On-board SysV start/pull, wrapper SIGKILL restart, stop, stale-state recovery, and `update-rc.d` registration validation.
- Deploy the restored 320x240 realtime script/config under `/opt`, keep the capture SysV service stopped, and validate browser and sampler as concurrent readers. Evaluate 640x480 MJPEG plus host H.264 transcoding separately.
- WiFi reboot auto-connect, Windows reachability, RTSP and hotspot disconnect/reconnect recovery are complete. Run long-duration throughput/loss soak testing and prefer a DHCP reservation for stable addressing.
