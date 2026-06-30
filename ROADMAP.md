# Roadmap

## Phase 0: Harness 和目录规范

状态：完成

目标：

- 建立 `AGENTS.md` 渐进式 AI 工作规则。
- 建立项目状态、路线图和变更记录。
- 建立端侧、服务器、客户端和部署任务文件。

## Phase 1: 构建系统和配置模板

状态：完成

目标：

- 建立顶层构建方式。
- 定义端侧、服务器和客户端的配置模板。
- 定义部署包生成规则。

已完成：

- CMake 顶层构建骨架。
- 三端配置模板。
- 部署配置和脚本占位。
- SQLite 初始 schema。

## Phase 2: 服务端 RTSP 仿真接入与解码

状态：进行中

目标：

- 使用本地视频文件、USB 摄像头或 RTSP 测试源模拟 i.MX6ULL 推流。
- AI 服务器完成 RTSP 拉流。
- FFmpeg 解封装和 H.264 解码。
- 解码帧进入帧队列。
- 输出可供后续 TensorRT 推理使用的图像帧。

已完成：

- AI Server 模块骨架。
- FFmpeg 依赖接入 CMake。
- RTSP URL 打开、视频流识别和解码器初始化。
- AVPacket 读取和 AVFrame 解码元数据输出。
- 本机 MediaMTX + FFmpeg 仿真 RTSP 流下连续解码 30 帧验证通过。
- AVFrame 通过 `libswscale` 转换为 BGR24 `VideoFrame`。
- BGR24 `VideoFrame::data` 字节数验证通过，`1280x720` 每帧 `2764800` 字节。
- `StreamWorker` 解码线程和有界 `BlockingQueue<VideoFrame>` 已接入主流程。
- `StreamWorker -> BlockingQueue -> Consumer` 连续消费 30 帧验证通过。

下一步：

- 定义 YOLO 输入预处理边界，准备进入 Phase 3 TensorRT 推理。

## Phase 3: TensorRT 推理

状态：未开始

目标：

- TensorRT YOLOv8 推理。
- Inference Worker Pool。
- Detection Result 输出。
- 后处理和 NMS。

## Phase 4: i.MX6ULL 端侧采集与推流

状态：等待板卡

目标：

- V4L2 采集。
- H.264 编码。
- RTSP/RTP 推流。
- 端侧看门狗和重连。

## Phase 5: 跟踪、报警和 WebSocket

状态：未开始

目标：

- ByteTrack 跟踪。
- ROI 报警规则。
- WebSocket 结果推送。

## Phase 6: Qt 客户端

状态：未开始

目标：

- RTSP 视频播放。
- 检测框叠加。
- 报警管理。
- SQLite 历史查询。

## Phase 7: 集成、部署和测试

状态：未开始

目标：

- 端侧、服务器和客户端联调。
- 部署脚本。
- 性能测试和稳定性测试。
