# Project State

## Current Phase

Phase 1: 构建系统和配置模板。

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

## Not Started

- 尚未编写业务代码。
- 尚未实现构建目标源码。
- 尚未实现端侧、服务器和客户端真实启动脚本逻辑。

## Constraints

- 不使用 WebSocket 传输实时视频帧。
- 端侧部署目标是 i.MX6ULL Embedded Linux。
- 当前 i.MX6ULL 板卡暂不可用，端侧真实采集和推流测试暂缓。
- AI 服务器部署目标是 Ubuntu + NVIDIA GPU + CUDA + TensorRT。
- Qt 客户端不执行 AI 推理。
- 部署产物必须放入 `deploy/` 对应子目录，不与源码模块混放。

## Next Recommended Step

进入服务端 RTSP 仿真接入与解码阶段。
