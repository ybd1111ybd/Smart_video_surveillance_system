# Project State

## Current Phase

Phase 2: 服务端 RTSP 仿真接入与解码。

## Completed

- 已创建源码模块目录：`edge/`、`server/`、`client/`。
- 已创建部署目录：`deploy/edge_imx6ull/`、`deploy/ai_server/`、`deploy/qt_client/`。
- 已编写完整架构方案：`ARCHITECTURE.md`。
- 已明确视频流通过 RTSP 传输，检测结果和报警事件通过 WebSocket 传输。
- 已明确 i.MX6ULL 只做采集、编码、推流，不做 AI 推理。
- 已明确 PC AI 服务器负责解码、TensorRT 推理、ByteTrack 跟踪和报警判断。
- 已明确 Qt 客户端负责 RTSP 播放、检测框叠加、报警管理和历史查询。
- 已创建英文版 `agent.md` 和 `AGENTS.md`，入口规则控制在 50 行以内，采用渐进式披露。
- 已将 AI Harness 文档目录统一为 `harness/`。
- 已创建 CMake 顶层构建骨架和三端子目录占位。
- 已创建 i.MX6ULL 交叉编译工具链模板。
- 已创建端侧、AI 服务器、Qt 客户端配置模板。
- 已创建部署配置模板和启动/停止脚本占位。
- 已创建 SQLite 初始 schema：`database/schema.sql`。
- 已定义 WebSocket v1.0 协议契约：检测、报警、心跳、摄像头状态和错误消息。
- 已调整路线：由于 i.MX6ULL 暂不在手，优先推进服务端 RTSP 仿真接入与解码，端侧采集推流后移到板卡可用后。
- 已创建 AI 服务器 Phase 2 模块骨架：common、config、stream、decoder、app。
- 已创建 `ai_server` 可执行目标占位，输出到 `deploy/ai_server/bin/`。
- 已验证 `nvcr.io/nvidia/tensorrt:23.06-py3` 容器挂载项目后可构建 AI Server 骨架。
- 已新增 `.gitignore` 忽略构建目录和运行产物。
- 已新增并成功构建项目专用 AI Server Docker 镜像 `svss-ai-server-dev:latest`。
- 已验证容器内 FFmpeg、OpenCV、SQLite、yaml-cpp 依赖可用，并成功构建运行 `ai_server` 骨架。
- 已在 CMake 中接入 FFmpeg 依赖：`libavformat`、`libavcodec`、`libavutil`。
- 已实现 `FFmpegDecoder::open()` 打开 RTSP URL、读取流信息、识别视频流、初始化解码器并输出 codec/width/height。
- 已验证主机环境可构建 `ai_server` 目标。
- 已实现 `FFmpegDecoder::readFrame()` 读取 `AVPacket` 并解码输出 `AVFrame` 元数据。
- 已将 `ai_server` 改为连续读取指定数量的视频帧，默认 30 帧。
- 已在本机 MediaMTX + FFmpeg 仿真 RTSP 流下验证 `ai_server` 连续解码 30 帧成功，测试流为 H.264/yuv420p/1280x720/25fps。
- 已接入 `libswscale`，将解码后的 AVFrame 转换为 BGR24，并写入 `VideoFrame::data`。
- 已在本机 RTSP 仿真源下验证 BGR24 输出成功：`1280x720` 每帧 `2764800` 字节。
- 已实现 `StreamWorker` 解码线程，将 RTSP 拉流、解码、BGR24 转换从主线程移入独立生产者线程。
- 已将 `BlockingQueue<VideoFrame>` 作为有界帧队列接入主流程，队列满时丢弃旧帧，主线程从队列消费帧。
- 已在本机 RTSP 仿真源下验证 `StreamWorker -> BlockingQueue -> Consumer` 连续消费 30 帧成功。

## Not Started

- 尚未实现端侧、服务器和客户端真实启动脚本逻辑。

## Constraints

- 不使用 WebSocket 传输实时视频帧。
- 端侧部署目标是 i.MX6ULL Embedded Linux。
- 当前 i.MX6ULL 板卡暂不可用，端侧真实采集和推流测试暂缓。
- AI Server 优先使用 Docker 容器进行可复用开发环境验证。
- AI 服务器部署目标是 Ubuntu + NVIDIA GPU + CUDA + TensorRT。
- Qt 客户端不执行 AI 推理。
- 部署产物必须放入 `deploy/` 对应子目录，不与源码模块混放。

## Next Recommended Step

进入 TensorRT 前置准备：定义 YOLO 输入预处理边界，或开始 Phase 3 TensorRT YOLOv8n FP16 推理骨架。
