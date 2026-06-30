# Roadmap

## Phase 0: Harness 和目录规范

状态：完成

目标：

- 建立 `AGENTS.md` 渐进式 AI 工作规则。
- 建立项目状态、路线图和变更记录。
- 建立端侧、服务器、客户端和部署任务文件。

## Phase 1: 构建系统和配置模板

状态：进行中

目标：

- 建立顶层构建方式。
- 定义端侧、服务器和客户端的配置模板。
- 定义部署包生成规则。

已完成：

- CMake 顶层构建骨架。
- 三端配置模板。
- 部署配置和脚本占位。
- SQLite 初始 schema。

## Phase 2: 边缘端采集与推流

状态：未开始

目标：

- V4L2 采集。
- H.264 编码。
- RTSP/RTP 推流。

## Phase 3: AI 服务器视频接入与推理

状态：未开始

目标：

- FFmpeg 拉流。
- 软件解码或 NVDEC 扩展。
- TensorRT YOLOv8 推理。
- Inference Worker Pool。

## Phase 4: 跟踪、报警和 WebSocket

状态：未开始

目标：

- ByteTrack 跟踪。
- ROI 报警规则。
- WebSocket 结果推送。

## Phase 5: Qt 客户端

状态：未开始

目标：

- RTSP 视频播放。
- 检测框叠加。
- 报警管理。
- SQLite 历史查询。

## Phase 6: 集成、部署和测试

状态：未开始

目标：

- 端侧、服务器和客户端联调。
- 部署脚本。
- 性能测试和稳定性测试。
