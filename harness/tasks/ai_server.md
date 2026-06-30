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

- RTSP 仿真源接入。
- FFmpeg 拉流和解封装。
- H.264 软件解码。
- 帧队列。
- 解码帧输出到后续推理接口。
