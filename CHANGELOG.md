# Changelog

## 2026-07-19

- Validated unattended board reboot recovery with the final WiFi supervisor deployment: SysV WiFi and realtime ordering, WLAN association, RTSP publishing, browser video, and server-side evidence sampling returned without manual intervention.
- Diagnosed a post-recovery video outage as a host network change rather than a board failure: the board recovered on `10.132.143.0/24` while Windows/WSL moved to `192.168.0.0/24`, leaving the configured RTSP host unreachable; returning both endpoints to the same WLAN restored publishing.
- Added persistent `edge_wifi_supervisor` recovery, an idempotent SysV WiFi service, protected handling of server-only outages, configurable check/retry intervals, deployment packaging, and a passing disconnect-recovery probe.
- Recorded the first WiFi reboot failure: the init script was installed but lacked `update-rc.d` runlevel links, so `S20` realtime started without the intended `S18` WiFi dependency; registering WiFi and restoring the link allowed RTSP video to recover.

## 2026-07-18

- Changed dashboard static responses to `no-store, max-age=0` and added a handler probe proving `/` and cache-busted query URLs serve the same index, restoring `http://127.0.0.1:8080/` as the canonical browser entry.
- Added a Chinese interview-style WiFi troubleshooting record covering RTL8188EU interface state, ConnMan registration, 2.4 GHz compatibility, wired-priority AutoConnect suppression, delayed service discovery, DHCP validation, SSH self-disruption, and the final recovery state machine.
- Validated the board USB_HOST2 RTL8188EU adapter through association with `REDMIK80` and DHCP address `10.132.143.105/24`; changed the WiFi manager to raise `wlan0` before restarting ConnMan, retry service discovery after restart, and explicitly connect the target because wired bootstrap suppresses WiFi auto-connect.
- Added ADR 0010 and a ConnMan-based board WiFi manager with protected provisioning, DHCP auto-connect, server reachability checks, SysV boot integration, unified lifecycle hooks, deployment templates, and a passing hardware-free probe.
- Rejected the live 640x480@8 software H.264 profile after it delivered only about 3.7 fps and accumulated severe latency; restored the validated 320x240@15 profile while keeping uninterrupted server-side RTSP evidence sampling.
- Added ADR 0009 and changed the default evidence path to continuous native 640x480 board streaming with 8 fps H.264 output and five-second AI-server RTSP frame sampling; retained ADR 0008 time-sliced 1280x720 capture as an explicit fallback.
- Added the managed `rtsp_frame_sampler`, multipart probe, server PID/log lifecycle integration, and unified-system defaults that disable interruption-causing board capture.
- Added authenticated single-capture deletion and safe bulk capture cleanup to the dashboard and analysis-job API; terminal jobs, cascaded observations, and JPEG files are removed while in-flight jobs and alarm evidence remain protected.

## 2026-07-17

- Added authenticated analysis-job pagination and a responsive latest-captures dashboard section with protected thumbnails, full-image dialog, processing state, and clean/detected result labels.
- Added ADR 0008 and a time-sliced edge capture coordinator that pauses the complete realtime service, captures and queues 1280x720 evidence, then restores the prior stream state even when capture fails; added a passing host state-machine probe and deployment runbook.
- Added authenticated single/all alarm deletion, dashboard destructive-action confirmations, and safe alarm recreation when an active in-memory behavior outlives a deleted row.
- Added explicit localhost WebRTC ICE advertisement to the MediaMTX Docker runbook for reliable browser playback through published port 8189/UDP.
- Validated live OV5640 video from the ATK board through H.264/RTSP, MediaMTX WebRTC, and the production browser dashboard.
- Added `deploy/system.sh` with start, stop, restart, status, Docker credential-helper discovery, MediaMTX readiness checks, and SSH-managed board lifecycle; complete SysV installs now start realtime, uploader, and time-sliced capture together with a realtime-only fallback.
- Renamed dashboard authentication UI to access password and ignored local server/edge secret environment files.
- Validated the official Poky uploader on ATK hardware with a real 1280x720 JPEG, persistent offline queueing, same-request recovery to HTTP 202/job 1, SQLite persistence, and browser evidence display.
- Fixed dashboard hidden-state CSS and made authenticated evidence-image loading event-driven with visible decode/HTTP errors.
- Changed the production dashboard to auto-select the first alarm, keep acknowledgement in the detail header, and version static assets to prevent stale browser code.
- Changed the image-job HTTP listener to handle connections concurrently with bounded I/O timeouts, preventing browser preconnect sockets from blocking the dashboard and health API.
- Required the existing behavior-server Bearer token during WebSocket upgrade, added browser token propagation and a socket-free authentication probe.
- Added transactional SQLite schema registration with `schema_migrations` versions 1-3 and preserved superseded dual-profile jobs in a legacy archive table.
- Added `devices` registration and append-only `alarm_events` for started, acknowledged, and recovered lifecycle changes.
- Changed all JSON REST responses to the v1 `version/code/message/data` envelope; alarm lists now include pagination and alarm details include database-backed detections and event history.
- Changed behavior WebSocket messages to the v1 `version/event_id/event_type/occurred_at/data` envelope.
- Added a browser/Node shared API contract parser and probe; the production dashboard now consumes normalized database API responses directly.
- Added schema migration, database lifecycle, HTTP contract, frontend contract, and edge/server compatibility verification.

## 2026-07-16

- Added ADR 0007, MediaMTX WebRTC live monitoring in the browser, configurable player URL, and original-image Canvas overlays for smoking/phone-call evidence.
- Added a dependency-free dashboard demo mode and `preview.html` entry for reviewing the finished UI without a running server or board.
- Added ADR 0006 and consolidated the product into the headless `behavior_guard` smoking/phone-call alarm system; ADR 0005 dual-product profiles are superseded.
- Added deterministic behavior mock output, temporal confirmation/recovery rules, and SQLite observation/alarm lifecycle persistence.
- Added dashboard summary, alarm/device REST queries, acknowledgement, protected evidence retrieval, and WebSocket behavior broadcasts.
- Implemented and packaged the browser dashboard with filters, details, acknowledgement notes, live refresh, reconnect, and audible notification.
- Added the periodic edge capture scheduler with configurable interval, one-shot mode, and host dry-run; actual camera/service validation remains a board task.
- Replaced AI Server start/stop placeholders with PID-managed runtime scripts, added environment templates and a SysV periodic-capture service template.
- Added startup recovery for interrupted image jobs with persisted JPEGs; incomplete jobs without images fail explicitly.
- Unified upload validation, database schema, probes, and product configuration on `behavior_guard`.
- Verified server/edge builds and behavior, HTTP, multipart, queue, shell, and JavaScript probes.

## 2026-07-14

- Installed and validated the official ATK/NXP i.MX6ULL Poky SDK 4.1.15-2.1.0 with GCC 5.3, Cortex-A7/NEON hard-float flags, matching target sysroot, and Qt 5.12.9 qmake.
- Added `cmake/toolchains/imx6ull-poky-sdk.cmake` with absolute SDK compiler, sysroot, architecture flags, binutils, and package search boundaries.
- Rebuilt `edge_image_uploader` with the factory-image SDK and verified ARM ELF32/EABI5 hard-float ABI, `/lib/ld-linux-armhf.so.3`, `GLIBC_2.4`, and `GLIBCXX_3.4.21` requirements.
- Replaced the prior generic static ARM artifact with the smaller official-SDK dynamic deployment artifact; board execution and offline recovery validation remain pending.

## 2026-07-11

- Implemented the shared edge JPEG uploader without curl/libcurl, including raw HTTP multipart, Bearer authentication, connection/I/O timeouts, job-ID response parsing, and retryable/permanent failure classification.
- Added an atomic disk-backed upload queue with duplicate request suppression, shared pending/failed count and byte limits, persisted exponential backoff, success cleanup, and permanent-failure quarantine.
- Added capture-and-enqueue and continuous upload wrappers, an `edge-upload.env` template, `snapshot-enqueue/upload-enqueue/upload-drain/upload-run` launcher modes, and a SysV uploader service template.
- Added host queue recovery and edge/server compatibility probes; verified retry-then-recovery behavior, stable request IDs, multipart compatibility, and response parsing without opening a sandboxed socket.
- Prevented host x86 edge binaries from entering the ARM deploy directory; only cross-compiling emits `edge_image_uploader` into `deploy/edge_imx6ull/bin`. ARM build and board recovery validation remain pending because the current environment lacks `arm-linux-gnueabihf-g++`.
- Implemented the shared still-image job server foundation with SQLite `analysis_jobs`, database-enforced `(device_id, request_id)` idempotency, JPEG persistence, and queued/running/completed/failed state transitions.
- Added `image_job_server` with Bearer-authenticated multipart creation, job query, protected image retrieval, 8 MiB upload limits, JPEG magic/decode/dimension validation, and structured HTTP errors.
- Added a single background mock worker for both profiles: face access safely denies unknown users and compliance audit returns compliant, with every result marked `mock: true`.
- Added repository and in-process HTTP handler probes covering authentication, valid/invalid JPEGs, duplicate retry reuse, asynchronous result completion, query, and image retrieval; live socket validation remains a host runbook step because the execution sandbox denied local listening.
- Added ADR 0005 defining two product profiles on one shared platform: board-Qt face access and headless periodic compliance audit with a browser dashboard.
- Added the still-image analysis API contract with authenticated multipart JPEG jobs, idempotent `request_id`, REST recovery, and profile-specific structured result events.
- Extended the WebSocket contract with `capture_request`, `access_result`, and `violation_result`; image bytes remain on HTTP.
- Added planned `face_access` and `compliance_audit` product configuration templates under `configs/products/`.
- Scoped ADR 0004 board-local Qt to face access and documented that periodic still images support visible static violations, not temporal behavior claims.
- Recorded face-access safety gaps: the validated 5 MP capture is too slow for access interaction, and real door control requires liveness, protected enrollment, TLS, audit, and fail-safe relay behavior.
- Reserved `client/web/` for compliance dashboard source and `deploy/ai_server/web/` for its built static assets.
- Added `docs/dual_product_implementation_plan.md` with shared architecture, per-profile module plans, face-access and compliance flows, M0-M7 delivery order, host/board split, test matrix, risks, and definitions of done.
- Added a lightweight ByteTrack-style two-stage association boundary that assigns stable track IDs, plus a synthetic tracking probe covering ID continuity.
- Added a minimal normalized ROI intrusion rule with enter suppression, missed-detection grace, exit/re-entry handling, and WebSocket alarm JSON publication.
- Separated WebSocket envelope sequence from optional detection `payload.frame.sequence`; Qt alignment now uses PTS first and sequence only in a shared sequence domain.
- Reworked the Qt UI probe into a dual-pane layout: latest live frame on the left, matched cached frame with AI boxes on the right, and video/AI/cache status along the bottom.
- Added a bounded three-second/90-frame cache, PTS-first frame matcher, analysis-to-display coordinate mapping, and a passing frame-alignment probe.
- Added `VideoFrameSource`, implemented the host RTSP source, and established an explicit unimplemented board-local V4L2 source boundary for the next hardware session.
- Validated server/client builds, tracking/alarm JSON, protocol parsing, overlay mapping, frame alignment, Qt offscreen dual-view rendering, and safe UI shutdown when RTSP open fails.
- Recorded the no-board development result and the P0-P4 evening hardware validation sequence in the integration task and ADR 0004.
- Added the Qt deploy `alignment` start mode for the frame-cache and coordinate-mapping regression probe.
- Added ADR 0004 selecting board-local Qt preview: one V4L2 capture owner fans frames out to direct local display and low-resolution H.264/RTSP remote analysis, while WebSocket carries only AI results back to the board UI.
- Validated the complete ATK-IMX6U realtime path for 60 seconds: OV5640 YUYV capture, `libx264` H.264 encode, RTSP publish to MediaMTX, and Qt client pull/decode.
- Confirmed the Qt RTSP probe consumed 150 consecutive 320x240 RGB24 frames at 230400 bytes per frame with increasing PTS values.
- Confirmed the edge wrapper removed its realtime PID file and camera lock after the finite run.
- Documented Docker Desktop credential-helper PATH recovery and a Windows Firewall TCP 8554 rule scoped to the board address; MediaMTX automatically repacketized oversized RTP payloads without interrupting the stream.
- Validated realtime recovery across a MediaMTX outage: after the server stopped and restarted, the existing edge wrapper automatically restored the H.264 publisher and the Qt probe decoded 60 frames.
- Validated `scripts/stop.sh` against the recovered indefinite stream; it terminated the realtime wrapper gracefully and removed both the PID file and camera lock.
- Added `smart-video-edge-realtime.service` with environment-file configuration, graceful `ExecStop`, `Restart=on-failure`, and restart suppression for configuration exit code 2.
- Added an edge realtime environment example and board runbook steps for systemd start/status, forced main-process failure, automatic restart, stop, and cleanup validation.
- Confirmed the ATK Yocto image uses SysVinit runlevel 5 with `start-stop-daemon` and `update-rc.d`, and does not provide systemd or `systemctl`.
- Added ADR 0003 selecting SysVinit supervision as the primary ATK deployment mechanism while retaining the systemd unit only as an optional template for other images.
- Added `edge_realtime_supervisor` and `/etc/init.d/smart-video-edge-realtime`; locally validated bounded abnormal-exit restarts, configuration-error suppression, TERM shutdown, Shell syntax, and CMake packaging.
- Fixed the ATK SysV service to call `/usr/sbin/start-stop-daemon` explicitly, avoiding the limited BusyBox implementation selected from `/sbin` by the init-script PATH.
- Added FFmpeg child PID tracking and stale-child termination so the SysV supervisor can recover camera ownership after the realtime wrapper is forcibly killed.
- Validated the SysV service on the ATK target, including explicit `/usr/sbin/start-stop-daemon` use, init start/status, graceful stop, and runtime-file cleanup.
- Validated forced-wrapper recovery on hardware: the supervisor remained alive, restarted wrapper PID 1448 as 1467, terminated stale FFmpeg PID 1459, and published again with FFmpeg PID 1492.
- Registered SysV runlevel links with `update-rc.d` and confirmed the edge service automatically started and resumed RTSP publishing after a board reboot.
- Expanded the resume project review with fixed-IP, SysV startup, watchdog, stale FFmpeg recovery, RTSP recovery, and Qt decoding explanations plus resume-ready bullet points.

## 2026-07-10

- Resumed Phase 4 after connecting the ATK-IMX6U board to the WSL2 host over direct Ethernet and verifying lossless ICMP plus SSH access.
- Recorded the board runtime baseline: Linux 4.1.15/ARMv7, approximately 512 MB RAM, `/dev/video1` as the `mx6s-csi` capture node, `/dev/video0` as the PxP processing node, and available V4L2/FFmpeg/GStreamer tools.
- Enumerated OV5640 V4L2 capabilities: `RGB565`, `JPEG`, and `YUYV`, including 640x480 at 15/30 fps and driver-reported resolutions up to 2592x1944 at 15 fps.
- Recorded that the first JPEG request returned a 614400-byte raw frame with an empty reported pixel format; compressed JPEG output remains unverified and the actual two-byte pixel layout must be identified.
- Validated one OV5640 YUYV 640x480 raw capture at the expected 614400-byte frame size and converted it on-board with FFmpeg 3.0 into a 640x480x24 BMP.
- Inspected the captured frame on the host: layout is intact, but the image is severely dark (mean RGB approximately 6.6/7.4/10.8 and about 85% of pixels below value 16), requiring a well-lit auto-exposure retest.
- Repeated OV5640 capture in a well-lit scene after skipping 60 frames; verified correct scene structure and color with no tearing or YUYV byte-order issue, confirming the earlier dark result was environmental.
- Recorded board FFmpeg 3.0 `libx264` availability as a candidate for the next H.264 real-time performance test.
- Benchmarked OV5640 YUYV 640x480@30 fps through `libx264` ultrafast/zerolatency: 10 seconds of output took 24.592 seconds (`0.426x`), with 221 duplicate frames out of 300, proving this software configuration is not real-time capable.
- Confirmed the current board image exposes no H.264 hardware encoder path: no VPU device node and no GStreamer V4L2/i.MX VPU H.264 encoder element.
- Validated the software fallback at 320x240@15 fps with frame duplication disabled: 150 frames encoded at 15 fps and `1.02x`, about 417 kb/s, with no duplicates or drops and approximately 55% average single-core CPU time.
- Added ADR 0002 selecting mutually exclusive edge modes: default 2592x1944 JPEG snapshots and optional 320x240@15 fps H.264 real-time video.
- Added the parameterized `edge_capture_snapshot` shell tool with raw-frame validation, FFmpeg JPEG conversion, temporary-file cleanup, and atomic output publication.
- Updated edge source/deploy configuration, CMake packaging, snapshot launcher, output directory rules, and oneshot systemd service for the default snapshot mode.
- Verified snapshot shell syntax, CMake packaging, direct dry-run, and deploy-launcher dry-run; the expected 2592x1944 YUYV raw frame size is 10077696 bytes.
- Validated `edge_capture_snapshot` on the ATK-IMX6U at 2592x1944: it produced a 1523217-byte baseline JPEG in 6.130 seconds; high-resolution capture ran at about 4-7 fps despite requesting 15 fps.
- Inspected the 2592x1944 JPEG on the host: frame structure is correct with no tearing or cropping, while the indoor sample remains noisy, slightly blue-purple, and soft, so effective detail requires a well-lit focus-chart retest.
- Added an atomic camera ownership lock shared by snapshot and realtime modes, including PID/mode metadata, live-owner rejection, and stale-lock recovery.
- Added `edge_stream_realtime` for the validated 320x240@15 fps `libx264` baseline with explicit RTSP URL, TCP/UDP selection, finite-duration runs, PID/signal cleanup, and configurable reconnect retries.
- Extended edge CMake packaging and deploy start/stop scripts with realtime mode, and removed the invalid `rtsp://0.0.0.0:8554/live` publish default from edge configs.
- Verified realtime argument handling, normal cleanup, bounded retry behavior, camera-lock contention, PID-based graceful stop, CMake packaging, and deploy dry-runs.
- Added `deploy/edge_imx6ull/RUNBOOK.md` with explicit WSL/board commands for package copy, MediaMTX startup, 60-second RTSP publication, Qt probe pull validation, graceful stop, and cleanup.
- Updated edge task, runtime context, project state, and roadmap to replace the former board-unavailable constraint with the active OV5640 hardware validation queue.

## 2026-07-02

- Added `docs/resume_project_overview.md` as a resume-oriented project recap covering architecture, end-to-end flow, current effects, resume bullet examples, interview focus areas, and known follow-up work.
- Verified RTSP simulation, TensorRT 8 AI Server inference, WebSocket broadcast, and host Python WebSocket client reception end to end under Docker Desktop.
- Updated `deploy/ai_server/RUNBOOK.md` to use Docker Desktop-compatible networking: `-p 9000:9000` for WebSocket and `host.docker.internal:8554` for RTSP access from containers.
- Recorded the edge hardware target as i.MX6ULL with OV5640 camera in runtime and task documentation.
- Added `deploy/ai_server/scripts/prepare_mot17_clip.sh` and runbook steps for preparing a short MOT17 pedestrian MP4 to validate real YOLO COCO detections through RTSP.
- Added `qt_client_ws_probe`, a minimal client-side WebSocket receiver that connects to AI Server and prints detection JSON summaries; verified the `BUILD_CLIENT=ON` build path.
- Added client-side detection protocol structs and parser, wired `qt_client_ws_probe` to parse detection JSON before printing summaries, and added `qt_client_detection_parser_probe` for local parser validation.
- Added `qt_client_rtsp_probe`, a client-side FFmpeg RTSP decode probe for validating Qt client video input before UI playback work.
- Added `client/overlay/overlay_mapper.*` and `qt_client_overlay_probe` to map detection bounding boxes into client viewport coordinates, including letterbox placement and frame-bound clipping.
- Extended `deploy/qt_client/scripts/start.sh` with `websocket`, `rtsp`, and `overlay` probe modes.
- Added `qt_client_ui_probe`, a Qt5 Widgets minimal UI probe with `VideoOverlayWidget`, sample overlay rendering, and an offscreen `--self-test` path.
- Changed the `qt_client_ui_probe` placeholder video area from solid black to a low-brightness test pattern so sample UI rendering is visually distinguishable before real RTSP frames are wired in.
- Extended `deploy/qt_client/scripts/start.sh` with the `ui` probe mode.
- Added reusable client `RtspFrameReader` to decode RTSP/H.264 frames into RGB24 for both `qt_client_rtsp_probe` and Qt UI use.
- Added `qt_client_ui_probe --rtsp <url>` to display decoded RTSP frames as `QImage` content inside `VideoOverlayWidget`; live validation requires an active RTSP source.
- Added `DetectionWebSocketClient`, a background client-side WebSocket detection receiver for parsed detection JSON.
- Added `qt_client_ui_probe --ws <url>` to update `VideoOverlayWidget` overlays from live WebSocket detection messages while RTSP video remains on the RTSP path.
- Added `VideoFrameWorker`, a Qt `QThread` worker that reads RTSP frames in the background and sends `QImage` frames to the UI thread.

## 2026-06-30

- Added `deploy/ai_server/RUNBOOK.md` with copyable commands for MediaMTX, synthetic RTSP publishing, TensorRT 8 Docker AI server runtime, and WebSocket client validation.
- Updated the documented repository layout to separate source modules, deployment packages, engineering context, and AI harness memory.
- Standardized model artifacts and alarm snapshots under `deploy/ai_server/`; root-level `models/` and `snapshots/` are deprecated and ignored.
- Updated README, architecture, WebSocket alarm example, project state, and ignore rules to match the current directory policy.
- Implemented initial TensorRT runtime execution path: engine I/O tensor logging, CUDA input/output buffers, CUDA stream, enqueue call, and output copy back to CPU.
- Verified host default build and host `ENABLE_TENSORRT=ON` compile path after TensorRT runtime execution changes.
- Implemented YOLOv8 output postprocessing for `[1,84,8400]`: COCO 80-class decoding, confidence filtering, letterbox coordinate remapping, class-wise NMS, and detection log output.
- Verified host default build and host `ENABLE_TENSORRT=ON` compile path after YOLOv8 postprocessing changes.
- Added `SnapshotWriter` to draw detection boxes and labels on BGR24 frames and save JPEG snapshots under `deploy/ai_server/snapshots/`.
- Added OpenCV `core`, `imgcodecs`, and `imgproc` linkage to the AI server target and verified host build paths.
- Made YOLOv8 postprocess confidence and NMS thresholds configurable from the command line, with stricter defaults `conf=0.45` and `nms=0.35`.
- Added `DetectionPublisher` to build WebSocket v1.0 detection JSON from frame metadata and detections.
- Wired detection JSON into the AI server main flow through stdout mock publish as the first Phase 5 WebSocket boundary.
- Added Boost.Beast WebSocket server listening on `ws://0.0.0.0:9000` and wired detection JSON broadcasting to connected clients.
- Added `libboost-dev` to the AI server Docker image for Boost.Beast/Asio headers.
- Added FFmpeg dependency probing to `server/CMakeLists.txt`.
- Implemented `FFmpegDecoder::open()` for RTSP URL open, stream discovery, codec initialization, and video metadata output.
- Updated AI server entry to accept an RTSP URL argument for Phase 2 validation.
- Implemented AVPacket reading and AVFrame metadata decoding in `FFmpegDecoder::readFrame()`.
- Updated AI server entry to decode a configurable number of frames, defaulting to 30.
- Verified local MediaMTX + FFmpeg RTSP simulation with 30 decoded H.264/yuv420p/1280x720 frames.
- Added `libswscale` conversion from decoded AVFrame to BGR24 `VideoFrame::data`.
- Updated AI server frame logs to include decoded frame byte size.
- Verified BGR24 frame output: `1280x720` frames produce `2764800` bytes.
- Added `StreamWorker` decode thread for RTSP frame production.
- Wired bounded `BlockingQueue<VideoFrame>` into the AI server main flow for producer/consumer validation.
- Verified `StreamWorker -> BlockingQueue -> Consumer` with 30 consumed RTSP frames.
- Added YOLOv8n input preprocessing boundary from BGR24 `VideoFrame` to `1x3x640x640` RGB/CHW/normalized float tensor.
- Added letterbox metadata output for later detection box coordinate remapping.
- Verified YOLO preprocessing output with `1228800` tensor elements and expected `1280x720 -> 640x640` letterbox metadata.
- Added AI server model artifact layout: `pytorch/`, `onnx/`, and `engine/`.
- Placed `yolov8n.pt` under `deploy/ai_server/models/pytorch/` and ignored model binaries in Git.
- Generated `deploy/ai_server/models/onnx/yolov8n.onnx`.
- Built `deploy/ai_server/models/engine/yolov8n_fp16.engine` with TensorRT 8.6.1 FP16 `trtexec`.
- Added TensorRT detector C++ interface skeleton and wired it into the AI server main flow.
- Added detection result structure for downstream tracking, alarms, and WebSocket output.
- Fixed TensorRT-enabled CMake configuration by adding CUDA runtime include/library discovery.
- Verified host `ENABLE_TENSORRT=ON` compile path; runtime engine validation remains pinned to TensorRT 8.6.1 Docker.
- Verified TensorRT 8.6.1 Docker `ENABLE_TENSORRT=ON` build path.
- Verified TensorRT 8.6.1 Docker runtime path: `ai_server` loads `yolov8n_fp16.engine`, consumes one RTSP frame, preprocesses it, and calls detector interface.
- Added `ffmpeg` CLI to the project AI server Docker image for later RTSP simulation.
- Added project AI server Docker image based on `nvcr.io/nvidia/tensorrt:23.06-py3`.
- Added `.dockerignore` and `docker/ai_server/docker-compose.yml`.
- Built and verified `svss-ai-server-dev:latest` with FFmpeg, OpenCV, SQLite, yaml-cpp, and TensorRT dependencies.
- Verified AI server scaffold build inside `nvcr.io/nvidia/tensorrt:23.06-py3` with project directory mounted.
- Added `.gitignore` for build and runtime deploy outputs.
- Added Docker context documentation for AI server development.
- Added AI server Phase 2 scaffold: common frame types, frame queue, RTSP source boundary, FFmpeg decoder boundary, and `ai_server` target.
- Added project `README.md`.
- Adjusted roadmap: Phase 2 is now AI server RTSP simulation ingest and decode; TensorRT is Phase 3; i.MX6ULL edge capture/streaming is deferred to Phase 4 when board access is available.
- Defined WebSocket protocol v1.0 for detection, alarm, heartbeat, camera status, and error messages.
- Added `.gitkeep` placeholders for empty source, model, deploy, and snapshot directories before first push.
- 创建 Phase 1 工程骨架：CMake 顶层、三端 CMake 占位、i.MX6ULL 工具链模板。
- 创建配置模板：`configs/edge.yaml`、`configs/server.yaml`、`configs/client.yaml`。
- 创建部署配置和脚本占位：`deploy/*/config/`、`deploy/*/scripts/`。
- 创建 SQLite 初始 schema：`database/schema.sql`。
- 在 `agent.md` 和 `AGENTS.md` 中加入 Harness 加载确认输出规则。
- 将 `docs/` 重命名为 `harness/`，并同步更新所有 Harness 路径引用。
- 将 `AGENTS.md` 改为英文精简版，控制在 50 行以内。
- 新增兼容入口 `agent.md`，用于默认读取小写 agent 文件的 AI 工具。
- 创建 `AGENTS.md`，定义 AI 渐进式披露工作规则。
- 创建 `PROJECT_STATE.md`，记录项目长期状态。
- 创建 `ROADMAP.md`，记录阶段路线图。
- 创建 Harness 文档目录：`harness/tasks/`、`harness/contracts/`、`harness/context/`、`harness/decisions/`。
