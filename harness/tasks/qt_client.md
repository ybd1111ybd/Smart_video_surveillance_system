# Task: Qt Client

## Scope

Qt 客户端不属于 ADR 0006 `behavior_guard` 生产产品。此目录只保留已完成的 RTSP、WebSocket、叠框和双栏 UI 历史开发探针；生产界面位于 `client/web/`。

## Read When Needed

- `harness/contracts/websocket_protocol.md`
- `harness/contracts/database_schema.md`
- `harness/context/run_context.md`
- `ARCHITECTURE.md` 中“Qt 客户端架构设计”的相关章节。

## Directories

- Source: `client/`
- Deploy: `deploy/qt_client/`

## Boundaries

- 不执行 YOLO 或 TensorRT 推理。
- 不使用 WebSocket 接收视频帧。
- 板载本地预览不回拉自身 RTSP；从统一端侧采集模块接收本地帧。
- 不独立打开 `/dev/video1` 与推流进程竞争，摄像头必须由单一采集模块持有并分发。
- 不直接修改服务器模型文件。
- 不在板卡保存人脸 embedding 注册库；只显示服务器返回的最小必要结果。

## Expected Outputs

- 客户端可执行程序放入 `deploy/qt_client/bin/`。
- 客户端配置放入 `deploy/qt_client/config/`。
- 本地 SQLite 数据库放入 `deploy/qt_client/database/`。
- 客户端日志放入 `deploy/qt_client/logs/`。

## Phase 6A: WebSocket receive boundary

- Build a minimal client-side WebSocket receiver before the full Qt UI.
- Connect to `ws://127.0.0.1:9000`.
- Receive detection JSON text frames.
- Print message type, camera ID, sequence, frame size, timestamp, and object count.
- Parse detection JSON into client-side protocol structs before UI work.
- Keep this target separate from RTSP playback and overlay work.

Status: in progress. `qt_client_ws_probe` is implemented as a console probe under `client/net/`, outputs to `deploy/qt_client/bin/`, and builds successfully with `BUILD_CLIENT=ON`. Detection JSON parsing is factored into `client/protocol/detection_message.*` and covered by `qt_client_detection_parser_probe`. Runtime WebSocket connection validation should be run from the host environment where Docker port `9000` is accessible.

## Phase 6B: RTSP playback boundary

- Build a minimal client-side RTSP probe before the full Qt video widget.
- Open `rtsp://127.0.0.1:8554/live` through FFmpeg.
- Decode a configurable number of video frames.
- Print codec, frame size, pixel format, and PTS metadata.
- Keep this client video path separate from the AI server decoder implementation.

Status: in progress. `qt_client_rtsp_probe` is implemented under `client/video/`, outputs to `deploy/qt_client/bin/`, and should be validated against the MediaMTX RTSP simulation source from the host environment.

## Phase 6C: Overlay mapping boundary

- Build a UI-independent overlay mapper before the full Qt drawing widget.
- Use the parsed detection frame size and bbox coordinates as input.
- Compute the displayed video rectangle inside a client viewport while preserving aspect ratio.
- Clip boxes to the source frame bounds before mapping to viewport coordinates.
- Keep this separate from alarm rules and Qt painting.

Status: in progress. `client/overlay/overlay_mapper.*` maps detection bbox values into client viewport coordinates, and `qt_client_overlay_probe` validates exact-fit and letterbox viewport cases. The deploy start script supports `overlay` mode for this probe.

## Phase 6D: Minimal Qt UI boundary

- Build a minimal Qt Widgets target after the console probes.
- Render a video display region that preserves the source frame aspect ratio.
- Draw mapped overlay boxes and labels on top of the video region.
- Support a headless self-test path for CI or terminal-only validation.
- Keep real RTSP frame rendering and live WebSocket updates as the next step.

Status: in progress. `qt_client_ui_probe` is implemented with `VideoOverlayWidget`, draws sample overlay boxes from parsed detection JSON, renders a low-brightness placeholder test pattern until real RTSP frames are wired in, and supports `--self-test` offscreen rendering validation. The deploy start script supports `ui` mode.

## Phase 6E: RTSP frame display boundary

- Refactor the client RTSP decode path into a reusable reader.
- Convert decoded RTSP frames to RGB24 for Qt display.
- Let the minimal Qt UI display RTSP frames as `QImage` content.
- Keep this first pass simple; move blocking RTSP reads to a dedicated video thread next.

Status: in progress. `RtspFrameReader` is implemented under `client/video/`, `qt_client_rtsp_probe` uses it, and `qt_client_ui_probe --rtsp <url>` displays decoded frames in `VideoOverlayWidget`. Live validation requires an active RTSP source such as `rtsp://127.0.0.1:8554/live`.

## Phase 6F: WebSocket overlay update boundary

- Receive detection JSON in the Qt UI without using WebSocket for video.
- Parse messages through the existing client protocol parser.
- Update `VideoOverlayWidget` overlays from the latest detection message.
- Keep the first pass simple; add reconnect/backoff and visible status later.

Status: in progress. `DetectionWebSocketClient` receives detection JSON on a background thread, and `qt_client_ui_probe --ws <url>` updates overlays from the latest parsed detection message. Use it together with `--rtsp <url>` for live video plus live overlay.

## Phase 6G: Video thread boundary

- Move RTSP frame reads out of the UI thread.
- Deliver decoded frames to `VideoOverlayWidget` through Qt queued signals.
- Keep UI painting responsive while RTSP reads block or fluctuate.
- Add reconnect/backoff and visible status in a later pass.

Status: in progress. `VideoFrameWorker` runs on `QThread`, reads frames through `RtspFrameReader`, and emits `QImage` frames to the UI thread for `VideoOverlayWidget`.

## Phase 6H: Dual-view and frame alignment boundary

- Left pane displays the latest source frame without detection overlays.
- Right pane displays the cached frame matched to a detection and draws boxes.
- Keep a bounded recent-frame cache and match by `pts_ms` first.
- Treat frame sequence as a fallback only when source and detection paths share
  the same sequence domain.
- Map 320x240 analysis coordinates to the actual local display frame and then
  into the right viewport.

Status: implemented for the host path. The UI uses a horizontal `QSplitter`, a
three-second/90-frame cache, PTS-first matching, and video/AI/cache status. The
frame-alignment and offscreen dual-view probes pass.

## Phase 6I: Video source abstraction

- Keep the UI independent from RTSP or V4L2 acquisition details.
- Use `HostRtspFrameSource` for no-board development and transport regression.
- Use `BoardLocalFrameSource` only after the unified V4L2 capture owner exists.

Status: interface and host RTSP implementation are complete.
`BoardLocalFrameSource` intentionally returns an unsupported error in the host
build; board V4L2 capture, ARMv7 packaging, and QPA integration remain pending.
