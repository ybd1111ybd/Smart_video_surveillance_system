# Project State

## Current Phase

Phase 5: 跟踪、报警和 WebSocket。

## Completed

- 已创建源码模块目录：`edge/`、`server/`、`client/`。
- 已创建部署目录：`deploy/edge_imx6ull/`、`deploy/ai_server/`、`deploy/qt_client/`。
- 已统一目录规范：源码目录只放 `edge/`、`server/`、`client/`，模型、日志和报警截图统一归入 `deploy/ai_server/`，根目录 `models/` 和 `snapshots/` 不再作为正式目录。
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
- 已定义 YOLOv8n 输入预处理边界：BGR24 `VideoFrame` 到 `1x3x640x640` RGB/CHW/normalized float tensor。
- 已输出 letterbox 元数据：scale、pad_x、pad_y，用于后续检测框坐标反变换。
- 已在本机 RTSP 仿真源下验证 YOLO 预处理输出成功：`tensor=1x3x640x640`、`elements=1228800`、`scale=0.5`、`pad_x=0`、`pad_y=140`。
- 已规范 AI Server 模型部署目录：`pytorch/`、`onnx/`、`engine/`。
- 已将现成 `yolov8n.pt` 放入 `deploy/ai_server/models/pytorch/yolov8n.pt`。
- 已生成并归档 YOLOv8n ONNX：`deploy/ai_server/models/onnx/yolov8n.onnx`。
- 已使用 TensorRT 8.6.1 `trtexec --fp16` 构建并归档 FP16 Engine：`deploy/ai_server/models/engine/yolov8n_fp16.engine`。
- 已新增 TensorRT detector C++ 接口骨架：`detection.h`、`tensorrt_detector.h`、`tensorrt_detector.cpp`。
- 已将主流程接到 `YoloTensorRTDetector::loadEngine()` 和 `infer()` 边界，默认构建先检查 engine 文件并返回空检测结果。
- 已修复 `ENABLE_TENSORRT=ON` 时的 CUDA runtime include/library 查找，支持 `/usr/local/cuda*/targets/x86_64-linux/` 布局。
- 已验证主机 `ENABLE_TENSORRT=ON` 构建通过；主机 TensorRT 11 仅用于编译检查，不用于加载 TensorRT 8.6.1 engine。
- 已验证 TensorRT 8.6.1 Docker 环境下 `ENABLE_TENSORRT=ON` 构建通过。
- 已在 TensorRT 8.6.1 Docker 环境下运行 `ai_server`，验证 `yolov8n_fp16.engine` 加载、RTSP 单帧消费、YOLO 预处理和 detector 接口调用成功。
- 已实现 TensorRT engine I/O tensor 信息打印、CUDA input/output buffer 分配、CUDA stream、enqueue 推理调用和输出拷回 CPU 的初始路径。
- 已验证本机默认构建和主机 `ENABLE_TENSORRT=ON` 编译路径通过；TensorRT 8.6.1 Docker runtime 需用户本地运行命令验证。
- 已实现 YOLOv8 `[1,84,8400]` 输出后处理：COCO 80 类解析、置信度过滤、letterbox 坐标反变换、类别内 NMS 和检测框日志输出。
- 已验证本机默认构建和主机 `ENABLE_TENSORRT=ON` 编译路径通过；TensorRT 8.6.1 Docker 检测结果需用户本地运行命令验证。
- 已新增检测结果可视化快照输出：`SnapshotWriter` 将 BGR24 帧和检测框保存为 JPEG 到 `deploy/ai_server/snapshots/`。
- 已在 CMake 中接入 OpenCV `core`、`imgcodecs`、`imgproc` 组件，并验证本机默认构建和主机 `ENABLE_TENSORRT=ON` 编译路径通过。
- 已将 YOLOv8 后处理阈值参数化，默认置信度阈值调整为 `0.45`，类别内 NMS 阈值调整为 `0.35`，运行时可通过命令行覆盖。
- 已进入 Phase 5，新增 `DetectionPublisher`，按 WebSocket v1.0 detection 协议构建 JSON 消息并以 stdout mock publish 方式接入 AI Server 主流程。
- 已验证本机默认构建和主机 `ENABLE_TENSORRT=ON` 编译路径通过。
- 已新增基于 Boost.Beast 的真实 WebSocket server，默认监听 `ws://0.0.0.0:9000`，支持客户端连接管理和 detection JSON 广播。
- 已将 `DetectionPublisher` 从 stdout mock publish 升级为优先广播到真实 WebSocket server，并保留日志输出。
- 已验证本机默认构建和主机 `ENABLE_TENSORRT=ON` 编译路径通过。
- 已更新 AI Server Dockerfile，加入 `libboost-dev` 以支持容器内编译 Boost.Beast WebSocket server。
- 已新增 AI Server RTSP/TensorRT/WebSocket 运行手册：`deploy/ai_server/RUNBOOK.md`，便于复制 Docker、推流和 WebSocket 验证命令。
- 已在 Docker Desktop 环境完成 RTSP 仿真源、TensorRT 8 AI Server 和宿主机 WebSocket 客户端端到端验证，宿主机成功接收 detection JSON。
- 已将 Docker Desktop 运行方式固化为 `-p 9000:9000` 暴露 WebSocket，容器内使用 `host.docker.internal:8554` 访问 RTSP 源。
- 已记录端侧硬件目标：i.MX6ULL + OV5640 摄像头。
- 已新增 MOT17 真实行人视频验证准备脚本：`deploy/ai_server/scripts/prepare_mot17_clip.sh`，用于将本地解压的 MOT17 序列转换为短 MP4 测试视频。
- 已在 `deploy/ai_server/RUNBOOK.md` 中补充 MOT17 MP4 转换和 RTSP 推流验证流程；MOT17 数据和生成视频作为本地运行产物，不提交 Git。
- 已新增 Qt 客户端 WebSocket 接收边界探针 `qt_client_ws_probe`，可连接 AI Server WebSocket 并打印 detection JSON 摘要；`BUILD_CLIENT=ON` 构建已通过。
- 已新增 Qt 客户端 detection 协议解析结构：`DetectionMessage`、`DetectedObject`、`BoundingBox`、`FrameInfo`，并将 `qt_client_ws_probe` 接入结构化解析；已新增 `qt_client_detection_parser_probe` 做本地样例解析验证。
- 已新增 Qt 客户端 RTSP 播放前置探针 `qt_client_rtsp_probe`，用于通过 FFmpeg 打开 RTSP 并解码指定数量的视频帧，后续供 Qt 视频播放和叠框 UI 复用。
- 已新增 Qt 客户端检测框叠加前置模块 `client/overlay/overlay_mapper.*`，支持按视频显示区域 letterbox 映射 detection bbox 到客户端视口坐标，并裁剪越界检测框。
- 已新增 Qt 客户端叠框验证探针 `qt_client_overlay_probe`，验证 1280x720 检测框到等比例视口和 1024x768 letterbox 视口的坐标映射。
- 已将 `deploy/qt_client/scripts/start.sh` 扩展为 `websocket`、`rtsp`、`overlay` 三种 probe 启动模式。
- 已新增 Qt5 Widgets 最小 UI 探针 `qt_client_ui_probe` 和 `VideoOverlayWidget`，可在窗口中绘制视频显示区域和样例检测框，并支持 `--self-test` 离屏渲染验证。
- 已将 `qt_client_ui_probe` 的样例视频区域从纯黑占位改为低亮度测试图案占位，便于区分 UI 绘制正常和真实 RTSP 帧尚未接入。
- 已新增 Qt 客户端可复用 RTSP 帧读取边界 `RtspFrameReader`，将 RTSP/H.264 解码帧转换为 RGB24，供命令行 probe 和 Qt UI 复用。
- 已将 `qt_client_ui_probe` 接入 `--rtsp <url>` 模式，可把 RTSP 解码帧转换为 `QImage` 并显示到 `VideoOverlayWidget`；当前本机验证时 `127.0.0.1:8554` 未启动，live RTSP 需先启动仿真源。
- 已新增 Qt 客户端后台 WebSocket detection 接收边界 `DetectionWebSocketClient`，可在 UI probe 中通过 `--ws <url>` 接收 detection JSON，并把最新检测结果映射为实时 overlay。
- 已将 `qt_client_ui_probe` 接入 `--ws ws://127.0.0.1:9000` 模式，支持同时使用 `--rtsp` 显示视频和 `--ws` 更新检测框；当前工具沙箱下 live WebSocket 连接测试受限，需在宿主机终端验证。
- 已新增 Qt 客户端视频线程 `VideoFrameWorker`，通过 `QThread` 在后台读取 RTSP 并向 UI 主线程发送 `QImage`，避免 RTSP 解码阻塞 UI 绘制。
- 已将 `deploy/qt_client/scripts/start.sh` 继续扩展为 `websocket`、`rtsp`、`overlay`、`ui` 四种 probe 启动模式。

## Not Started

- 尚未实现端侧、服务器和客户端完整真实启动脚本逻辑。
- 尚未实现 COCO GT 框可视化对比、ByteTrack 跟踪和报警规则。
- 尚未实现 Qt UI 连接状态栏、WebSocket 自动重连和 RTSP 自动重连。

## Constraints

- 不使用 WebSocket 传输实时视频帧。
- 端侧部署目标是 i.MX6ULL Embedded Linux。
- 当前 i.MX6ULL 板卡暂不可用，端侧真实采集和推流测试暂缓。
- AI Server 优先使用 Docker 容器进行可复用开发环境验证。
- AI 服务器部署目标是 Ubuntu + NVIDIA GPU + CUDA + TensorRT。
- Qt 客户端不执行 AI 推理。
- 部署产物必须放入 `deploy/` 对应子目录，不与源码模块混放。

## Next Recommended Step

进入 Phase 6 Qt 客户端工程化：增强 WebSocket/RTSP 重连和状态显示；报警规则继续暂缓，端侧 i.MX6ULL + OV5640 开发等待板卡可用后推进。
