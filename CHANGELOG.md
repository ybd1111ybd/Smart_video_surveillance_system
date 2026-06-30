# Changelog

## 2026-06-30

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
