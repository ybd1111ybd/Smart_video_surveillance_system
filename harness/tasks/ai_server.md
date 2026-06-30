# Task: AI Server

## Scope

AI 服务器负责 RTSP 拉流、解码、TensorRT 推理、目标跟踪、报警判断和 WebSocket 结果推送。

当前 i.MX6ULL 板卡暂不可用时，AI 服务器开发优先使用本地视频文件、USB 摄像头或 RTSP 测试源模拟端侧视频流。

## Read When Needed

- `harness/contracts/websocket_protocol.md`
- `harness/contracts/database_schema.md`
- `harness/context/build_context.md`
- `harness/context/run_context.md`
- `ARCHITECTURE.md` 中“AI 推理服务器架构设计”“TensorRT 推理设计”“架构优化方案”的相关章节。

## Directories

- Source: `server/`
- Deploy: `deploy/ai_server/`

## Boundaries

- 不负责 Qt UI 展示。
- 不把实时视频帧通过 WebSocket 发送给客户端。
- 模型部署文件放入 `deploy/ai_server/models/`。

## Expected Outputs

- 服务器可执行程序放入 `deploy/ai_server/bin/`。
- 服务器配置放入 `deploy/ai_server/config/`。
- ONNX 和 TensorRT Engine 放入 `deploy/ai_server/models/`。
- 运行日志放入 `deploy/ai_server/logs/`。
- 报警截图放入 `deploy/ai_server/snapshots/`。

## Current Priority

Phase 2 优先实现：

### Phase 2A: RTSP simulation source

- 使用本地视频文件、USB 摄像头或第三方 RTSP 测试流模拟 i.MX6ULL。
- 默认目标 URL：`rtsp://127.0.0.1:8554/live`。
- 仿真工具可以使用 MediaMTX、FFmpeg 或其他 RTSP server。

### Phase 2B: Server module skeleton

- `server/common/`: shared frame types and queues.
- `server/config/`: server configuration structs and parser boundary.
- `server/stream/`: RTSP source description and stream manager boundary.
- `server/decoder/`: FFmpeg decoder boundary.
- `server/app/`: AI server executable entry.

Status: done.

### Phase 2C: FFmpeg open stream

- 打开 RTSP URL。
- 读取 AVPacket。
- 识别视频流。
- 处理断流和打开失败。

Status: done. RTSP URL opening, stream discovery, codec context initialization, packet reading, and frame metadata decoding are implemented.

### Phase 2D: Decode frame

- H.264 软件解码到视频帧。
- 输出帧宽、高、时间戳和像素格式。
- 后续再转换到 OpenCV Mat 或统一 Frame Buffer。

Status: done. AVFrame metadata output is implemented, 30-frame RTSP decode validation passed locally, and BGR24 `VideoFrame::data` byte-size validation passed.

### Phase 2E: Frame queue

- 解码线程写入有界队列。
- 队列满时丢弃旧帧。
- 后续推理线程从队列读取最新帧。

Status: done. `StreamWorker` decode thread and bounded `BlockingQueue<VideoFrame>` are implemented, build successfully, and passed local 30-frame RTSP producer/consumer validation.
