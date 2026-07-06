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
- YOLOv8n 输入预处理边界已实现：BGR24 到 `1x3x640x640` RGB/CHW/normalized float tensor。
- YOLO 输入预处理输出验证通过：`elements=1228800`、`scale=0.5`、`pad_y=140`。

下一步：

- 进入 Phase 3 TensorRT 推理骨架。

## Phase 3: TensorRT 推理

状态：进行中

目标：

- TensorRT YOLOv8 推理。
- Inference Worker Pool。
- Detection Result 输出。
- 后处理和 NMS。

已完成：

- 模型目录规范：`deploy/ai_server/models/pytorch/`、`onnx/`、`engine/`。
- 已准备 PyTorch 权重：`deploy/ai_server/models/pytorch/yolov8n.pt`。
- 已生成 ONNX：`deploy/ai_server/models/onnx/yolov8n.onnx`。
- 已构建 TensorRT FP16 Engine：`deploy/ai_server/models/engine/yolov8n_fp16.engine`。
- 已实现 TensorRT detector C++ 接口骨架，并接入主流程。
- TensorRT 8.6.1 Docker 环境下 `ENABLE_TENSORRT=ON` 构建通过。
- TensorRT 8.6.1 Docker 环境下 `ai_server` 运行验证通过：engine 加载、RTSP 单帧消费、预处理和 detector 接口调用成功。
- 已实现 TensorRT engine I/O tensor 信息打印、CUDA buffer 分配、CUDA stream、enqueue 推理和输出拷回 CPU 的初始路径。
- 本机默认构建和主机 `ENABLE_TENSORRT=ON` 编译检查通过。
- 已实现 YOLOv8 `[1,84,8400]` 输出后处理、COCO 80 类解析、坐标反变换和类别内 NMS。
- 已新增检测框 JPEG 快照输出，保存到 `deploy/ai_server/snapshots/`。
- 已接入 OpenCV `core`、`imgcodecs`、`imgproc` 并验证本机构建通过。
- 已将 YOLOv8 后处理置信度和 NMS 阈值参数化，默认值调整为 `conf=0.45`、`nms=0.35`。

下一步：

- 使用更严格阈值重新验证 COCO 图片检测效果。
- 增加 COCO GT 框可视化，便于和 TensorRT 检测框对比。

## Phase 4: i.MX6ULL 端侧采集与推流

状态：等待板卡

目标：

- V4L2 采集。
- H.264 编码。
- RTSP/RTP 推流。
- 端侧看门狗和重连。

## Phase 5: 跟踪、报警和 WebSocket

状态：进行中

目标：

- ByteTrack 跟踪。
- ROI 报警规则。
- WebSocket 结果推送。

已完成：

- 新增 `DetectionPublisher`，按 WebSocket v1.0 detection 协议构建检测结果 JSON。
- 已将 detection JSON 以 stdout mock publish 方式接入 AI Server 主流程。
- 已新增基于 Boost.Beast 的真实 WebSocket server，默认监听 `ws://0.0.0.0:9000`。
- `DetectionPublisher` 已接入 WebSocket server 广播路径。
- 已更新 AI Server Dockerfile，加入 `libboost-dev`。
- 本机默认构建和主机 `ENABLE_TENSORRT=ON` 编译检查通过。

下一步：

- 重建 AI Server Docker 镜像。
- 使用 WebSocket 客户端验证 detection JSON 端到端接收。
- 增加最小报警规则。

## Phase 6: Qt 客户端

状态：进行中

目标：

- RTSP 视频播放。
- 检测框叠加。
- 报警管理。
- SQLite 历史查询。

已完成：

- WebSocket detection JSON 接收 probe。
- Detection JSON 结构化解析和本地样例解析 probe。
- RTSP 解码前置 probe。
- 检测框 overlay 坐标映射前置模块和验证 probe。
- Qt5 Widgets 最小 UI probe，可绘制视频显示区域和样例检测框，并支持离屏自测。
- Qt UI 已接入 `--rtsp <url>` 模式，可显示 RTSP 解码后的真实视频帧。
- Qt UI 已接入 `--ws <url>` 模式，可从 WebSocket detection JSON 实时更新检测框。
- Qt UI 已将 RTSP 拉帧移入 `QThread` 视频线程，避免阻塞 UI 主线程。

下一步：

- 增强 WebSocket/RTSP 重连和状态显示。

## Phase 7: 集成、部署和测试

状态：未开始

目标：

- 端侧、服务器和客户端联调。
- 部署脚本。
- 性能测试和稳定性测试。
