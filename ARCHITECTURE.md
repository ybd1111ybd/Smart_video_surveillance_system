# 基于 i.MX6ULL 与 TensorRT 的智能视频监控系统架构方案

## 1. 项目文件夹架构

当前项目目录分为源码模块区、部署包区、工程环境区和 AI Harness 记忆区：`edge/`、`server/`、`client/` 保存各端源码；`deploy/` 按实际运行环境拆分端侧、服务器和客户端部署产物；`docker/`、`cmake/`、`configs/`、`database/` 保存工程构建和配置资源；`harness/` 保存 AI 渐进式工作规则、任务文件、接口契约和长期上下文。模型文件和报警截图属于 AI 服务器部署产物，统一放在 `deploy/ai_server/` 下，不在项目根目录单独维护 `models/` 或 `snapshots/`。

```text
Smart_video_surveillance_system/
├── CMakeLists.txt
├── README.md
├── ARCHITECTURE.md
├── AGENTS.md
├── agent.md
├── PROJECT_STATE.md
├── ROADMAP.md
├── CHANGELOG.md
├── edge/
│   ├── capture/
│   ├── encoder/
│   ├── streamer/
│   └── watchdog/
├── server/
│   ├── stream/
│   ├── decoder/
│   ├── inference/
│   ├── tracker/
│   ├── alarm/
│   ├── websocket/
│   └── config/
├── client/
│   ├── ui/
│   ├── video/
│   ├── overlay/
│   ├── alarm/
│   └── database/
├── deploy/
│   ├── edge_imx6ull/
│   │   ├── bin/
│   │   ├── config/
│   │   ├── scripts/
│   │   ├── systemd/
│   │   └── logs/
│   ├── ai_server/
│   │   ├── bin/
│   │   ├── config/
│   │   ├── scripts/
│   │   ├── models/
│   │   │   ├── pytorch/
│   │   │   ├── onnx/
│   │   │   └── engine/
│   │   ├── logs/
│   │   └── snapshots/
│   └── qt_client/
│       ├── bin/
│       ├── config/
│       ├── scripts/
│       ├── logs/
│       └── database/
├── docker/
│   └── ai_server/
├── cmake/
│   └── toolchains/
├── configs/
├── database/
├── build/
└── harness/
    ├── tasks/
    ├── contracts/
    ├── context/
    └── decisions/
```

目录说明：

| 目录 | 说明 |
| --- | --- |
| `edge/` | i.MX6ULL 边缘端程序目录，负责采集、编码、推流和看门狗 |
| `edge/capture/` | V4L2 摄像头采集模块 |
| `edge/encoder/` | H.264 视频编码模块 |
| `edge/streamer/` | RTSP/RTP 推流模块 |
| `edge/watchdog/` | 边缘端进程守护和异常恢复模块 |
| `server/` | PC AI 推理服务器目录 |
| `server/stream/` | RTSP 拉流和视频流管理模块 |
| `server/decoder/` | FFmpeg 软件解码和 NVDEC 硬件解码扩展模块 |
| `server/inference/` | TensorRT、YOLOv8、Inference Worker Pool 推理模块 |
| `server/tracker/` | ByteTrack 多目标跟踪模块 |
| `server/alarm/` | ROI 规则、入侵报警、滞留报警和人数统计模块 |
| `server/websocket/` | WebSocket 检测结果和报警事件推送模块 |
| `server/config/` | AI 服务器配置解析和运行参数管理模块 |
| `client/` | Qt 监控客户端目录 |
| `client/ui/` | Qt 界面窗口、控件和页面管理模块 |
| `client/video/` | RTSP 视频播放和视频帧刷新模块 |
| `client/overlay/` | 检测框、跟踪 ID、轨迹和报警标记绘制模块 |
| `client/alarm/` | 报警列表、报警详情、报警处理和历史查询模块 |
| `client/database/` | SQLite 本地存储访问模块 |
| `deploy/` | 按运行环境划分的部署包目录 |
| `deploy/edge_imx6ull/` | i.MX6ULL 端侧部署包，放置端侧可执行文件、配置、启动脚本、systemd 服务和日志 |
| `deploy/edge_imx6ull/bin/` | i.MX6ULL 端侧可执行程序 |
| `deploy/edge_imx6ull/config/` | i.MX6ULL 端侧运行配置，例如摄像头、编码和推流参数 |
| `deploy/edge_imx6ull/scripts/` | 端侧启动、停止、升级和诊断脚本 |
| `deploy/edge_imx6ull/systemd/` | 端侧 systemd 服务文件 |
| `deploy/edge_imx6ull/logs/` | 端侧运行日志 |
| `deploy/ai_server/` | PC AI 推理服务器部署包，放置服务器可执行文件、模型、配置、脚本、日志和报警截图 |
| `deploy/ai_server/bin/` | AI 服务器可执行程序 |
| `deploy/ai_server/config/` | AI 服务器运行配置，例如 RTSP 源、推理参数、报警规则和 WebSocket 端口 |
| `deploy/ai_server/scripts/` | 服务器启动、停止、模型转换和性能测试脚本 |
| `deploy/ai_server/models/pytorch/` | 服务器部署用 PyTorch 权重，仅用于模型转换和归档 |
| `deploy/ai_server/models/onnx/` | 服务器部署用 ONNX 模型 |
| `deploy/ai_server/models/engine/` | 服务器部署用 TensorRT Engine |
| `deploy/ai_server/logs/` | AI 服务器运行日志 |
| `deploy/ai_server/snapshots/` | AI 服务器报警截图输出目录 |
| `deploy/qt_client/` | Qt 客户端部署包，放置客户端可执行文件、配置、本地数据库和日志 |
| `client/web/` | `behavior_guard` 浏览器前端源码 |
| `deploy/ai_server/web/` | AI Server 随包发布的 Web 静态构建产物 |
| `deploy/qt_client/bin/` | Qt 客户端可执行程序 |
| `deploy/qt_client/config/` | Qt 客户端配置，例如服务器地址、RTSP 地址和界面参数 |
| `deploy/qt_client/scripts/` | 客户端启动和打包脚本 |
| `deploy/qt_client/logs/` | Qt 客户端运行日志 |
| `deploy/qt_client/database/` | Qt 客户端本地 SQLite 数据库 |
| `docker/ai_server/` | AI Server 开发容器 Dockerfile 和 Compose 配置 |
| `cmake/toolchains/` | 交叉编译工具链模板，例如 i.MX6ULL Linux 工具链 |
| `configs/` | 系统级 YAML/JSON 配置文件目录 |
| `database/` | SQLite 数据库文件和建表脚本目录 |
| `build/` | 本地和容器构建输出目录，不提交到 Git |
| `harness/` | AI Harness 目录，保存渐进式任务、接口契约、上下文和架构决策 |

## 2. 文档说明

本文档用于描述“基于 i.MX6ULL 与 TensorRT 的智能视频监控系统”的整体架构、模块划分、数据流、关键接口、部署方式和实施计划。

系统采用边缘端采集与本地显示、中心端智能分析的架构。i.MX6ULL 通过单一采集模块完成视频采集、本地 Qt 预览、编码和推流；PC AI 推理服务器负责视频解码、目标检测、目标跟踪和报警规则判断；板载 Qt 通过本地帧显示实时视频，通过 WebSocket 获取检测结果和报警信息，并完成目标框叠加、报警管理和历史记录查询。主机 Qt 的 RTSP 播放能力用于开发与回归测试。

## 3. 项目背景与目标

### 3.1 项目背景

传统视频监控系统主要完成视频采集、存储和人工查看，缺少实时智能分析能力。随着深度学习目标检测模型的发展，监控系统可以在视频流中自动识别人、车、头盔等目标，并根据业务规则触发报警。

由于 i.MX6ULL 属于低功耗嵌入式处理器，端侧算力有限，不适合直接运行 YOLO 等深度学习模型。因此本系统采用“边缘端轻量采集 + 中心端 GPU 推理”的协同方案，在保证实时性的同时降低边缘端硬件复杂度。

### 3.2 建设目标

系统建设目标如下：

1. 实现 i.MX6ULL 对 USB 摄像头或网络摄像头的视频采集。
2. 实现边缘端 H.264 编码和 RTSP/RTP 视频推流。
3. 实现 PC 服务器对多路 RTSP 视频流的接收、解码和帧转换。
4. 实现基于 YOLOv8 的目标检测能力。
5. 实现基于 TensorRT 的模型部署和 FP16 推理加速。
6. 实现人员、车辆、非机动车、摩托车、头盔等目标识别。
7. 实现基于 ByteTrack 的多目标跟踪。
8. 实现人员入侵、人员滞留、人数统计等报警规则。
9. 实现视频流与检测结果分离传输，视频通过 RTSP 播放，检测结果通过 WebSocket 回传。
10. 实现 Qt 客户端视频显示、目标框叠加、报警展示和历史报警查询。
11. 实现 SQLite 报警数据本地存储。

## 4. 系统总体架构

### 4.1 系统组成

系统由以下部分组成：

| 组成部分 | 主要职责 |
| --- | --- |
| 摄像头 | 采集现场视频画面 |
| i.MX6ULL 边缘采集终端 | 视频采集、编码、推流、心跳检测 |
| PC AI 推理服务器 | 拉流、解码、推理、跟踪、报警判断、结果分发 |
| 板载 Qt 监控客户端 | 本地摄像头预览、检测框绘制、报警展示、历史查询 |
| SQLite 数据库 | 存储报警记录和报警截图索引 |

### 4.2 逻辑架构

```text
+------------------+
| USB Camera / IPC |
+--------+---------+
         |
         v
+------------------+       RTSP/H.264       +----------------------+
| i.MX6ULL Edge    | ---------------------> | AI Inference Server |
| Single Capture   |                        | FFmpeg + TensorRT   |
+--------+---------+                        +----------+-----------+
         | Local raw frame                             |
         v                                             | WebSocket JSON
+------------------+                                   |
| Board Qt Monitor | <---------------------------------+
| Preview + Overlay|       Detection + Alarm Results
+--------+---------+
         |
         v
+----------------------+
| SQLite Alarm Storage |
+----------------------+
```

### 4.3 分层架构

系统按职责划分为五层：

| 层级 | 说明 | 关键技术 |
| --- | --- | --- |
| 设备采集层 | 摄像头图像采集 | V4L2、USB Camera、IP Camera |
| 视频传输层 | 视频编码、封装和网络传输 | H.264、RTSP、RTP |
| 视频处理层 | 拉流、解封装、解码和图像转换 | FFmpeg、OpenCV |
| 智能分析层 | 目标检测、推理加速、目标跟踪、报警判断 | YOLOv8、TensorRT、CUDA、ByteTrack |
| 应用展示层 | 视频展示、目标框绘制、报警管理 | Qt、WebSocket、SQLite |

### 4.4 视频流与结果流分离

系统采用视频流和结构化结果分离的通信方式。

| 数据类型 | 传输方式 | 说明 |
| --- | --- | --- |
| 板载本地预览 | 进程内原始帧 | 单一 V4L2 采集模块把 YUYV/RGB 帧直接送往板载 Qt，不经过 RTSP 编解码 |
| 远程分析视频 | RTSP/H.264 | i.MX6ULL 将缩放后的低分辨率视频发布给 AI 服务器；主机 Qt 拉流仅作为测试路径 |
| 检测结果 | WebSocket/JSON | AI 服务器推送目标框、类别、置信度、跟踪 ID |
| 报警事件 | WebSocket/JSON | AI 服务器推送报警类型、报警等级、截图路径、处理状态 |
| 历史数据 | SQLite | Qt 客户端保存和查询报警记录 |

该设计避免使用 WebSocket 传输大体量视频帧，降低通信压力，同时便于客户端将视频画面与检测框按 `camera_id` 和时间戳进行叠加显示。

## 5. 总体数据流

### 5.1 视频数据流

```text
Camera
  |
  v
V4L2 Capture
  |
  v
Raw Frame: YUYV / NV12 / MJPEG
  |
  +------> Local Convert -> Board Qt Preview
  |
  +------> Scale -> H.264 Encode -> RTSP/RTP -> AI Server RTSP Pull
```

### 5.2 AI 分析数据流

```text
AI Server RTSP Pull
  |
  v
FFmpeg Demux
  |
  v
Software Decode / NVDEC Hardware Decode
  |
  v
CPU Mat / GPU Frame
  |
  v
Inference Worker Pool
  |
  v
TensorRT YOLO Inference
  |
  v
Detection Results
```

### 5.3 检测结果流

```text
Detection Results
  |
  v
NMS Postprocess
  |
  v
ByteTrack Tracking
  |
  v
Alarm Rule Engine
  |
  v
Result JSON
  |
  v
WebSocket Server
  |
  v
Qt Client
  |
  v
Video Overlay + Alarm UI
```

### 5.4 报警数据流

```text
Track Result
  |
  v
ROI Rule Check
  |
  v
Alarm Event
  |
  +------> Snapshot Save
  |
  +------> SQLite Insert
  |
  +------> WebSocket Notify
  |
  v
Qt Alarm Table
```

### 5.5 板载 Qt 本地预览与远程分析数据流

目标部署中 Qt 运行在 i.MX6ULL 连接的显示器上。摄像头必须由一个采集模块持有，
同一批帧在端侧分为本地预览和远程分析两路，不能由 Qt 与推流进程分别竞争
`/dev/video1`。

```mermaid
flowchart TD
    CAM[OV5640 /dev/video1] --> CAP[Single V4L2 capture owner]
    CAP --> LOCAL[YUYV local preview]
    LOCAL --> RGB[YUYV to RGB/QImage]
    RGB --> LEFT[Qt left pane: latest frame]
    RGB --> CACHE[Bounded recent-frame cache]

    CAP --> SCALE[Scale to analysis profile]
    SCALE --> H264[H.264 encode]
    H264 --> RTSP[RTSP / MediaMTX]
    RTSP --> AI[FFmpeg decode + TensorRT + tracking + alarm]
    AI --> WS[WebSocket/JSON results]
    WS --> MATCH[PTS-first frame alignment]
    CACHE --> MATCH
    MATCH --> RIGHT[Qt right pane: matched frame + boxes]

    CAP -. mutually exclusive .-> PHOTO[2592x1944 JPEG snapshot]
    PHOTO -. future still-image API .-> AI
    LEFT --> VIEW[Dual-view local UI + alarms + photo result]
    RIGHT --> VIEW
```

完整决策、约束和后果见 `harness/decisions/0004-board-local-qt-preview.md`。

### 5.6 Behavior Guard 产品

生产产品统一为无 Qt 的抽烟/打电话行为告警系统：

```mermaid
flowchart LR
    CAM[OV5640 single-owner capture] --> STREAM[320x240 at 15 fps H.264 / RTSP]
    STREAM --> MTX[MediaMTX WebRTC]
    MTX --> WEB[Browser live monitor]
    MTX --> SAMPLE[AI server samples one frame every 5 seconds]
    SAMPLE --> JPEG[320x240 JPEG evidence]
    JPEG --> JOB[Authenticated image job]
    JOB --> MODEL[Smoking/phone-call model]
    MODEL --> RULE[Temporal confirmation]
    RULE --> STORE[SQLite alarm lifecycle]
    STORE --> API[REST + WebSocket]
    API --> WEB
```

板卡由单一进程持续采集 OV5640 320x240@15 视频并向 MediaMTX 发布，不再为周期
证据停止 publisher。AI 服务器每 5 秒作为独立 RTSP reader 解码一张 JPEG，提交现有
图片任务；服务器将多个单帧候选组成短时观测窗口，只有达到命中阈值才创建告警，连续
未命中后恢复。浏览器通过 WebRTC 查看同一路实时画面，通过受保护 HTTP 获取证据 JPEG，
并用 Canvas 绘制原图坐标检测框。板卡 1280x720 分时抓拍和持久上传队列按 ADR 0008
保留为高分辨率/断网回退，默认方案与取舍见 ADR 0009。

产品决策见 `harness/decisions/0006-single-behavior-guard-product.md` 和
`harness/decisions/0007-browser-live-video-and-evidence-overlay.md`、
`harness/decisions/0009-continuous-vga-stream-sampling.md`，图片任务接口见
`harness/contracts/image_analysis_api.md`。

## 6. 边缘端架构设计

### 6.1 边缘端定位

i.MX6ULL 边缘端不负责 AI 推理，主要完成稳定的视频采集和传输。这样可以降低端侧算力压力，也便于后续扩展多路摄像头和集中化模型管理。

### 6.2 边缘端模块划分

```text
+---------------------------+
| Camera Device             |
+-------------+-------------+
              |
              v
+---------------------------+
| V4L2 Capture Module       |
+-------------+-------------+
              |
              v
+---------------------------+
| Frame Buffer Queue        |
+-------------+-------------+
              |
              v
+---------------------------+
| H.264 Encode Module       |
+-------------+-------------+
              |
              v
+---------------------------+
| RTSP/RTP Streaming Module |
+-------------+-------------+
              |
              v
+---------------------------+
| Network Monitor Module    |
+---------------------------+
```

### 6.3 V4L2 视频采集模块

V4L2 模块负责摄像头初始化、参数配置和图像帧采集。

主要功能：

1. 打开视频设备，例如 `/dev/video0`。
2. 查询摄像头支持的像素格式、分辨率和帧率。
3. 设置图像格式，例如 YUYV、NV12 或 MJPEG。
4. 使用 `mmap` 方式申请采集缓冲区。
5. 启动视频流采集。
6. 从驱动缓冲区读取图像帧。
7. 将帧数据写入内部帧队列。
8. 采集异常时执行设备重启或重连。

推荐参数：

| 参数 | 推荐值 |
| --- | --- |
| 分辨率 | 640x480 / 1280x720 |
| 帧率 | 15 FPS / 25 FPS |
| 像素格式 | YUYV / MJPEG / NV12 |
| 缓冲方式 | mmap |
| 缓冲数量 | 4 到 8 个 |

### 6.4 H.264 编码模块

编码模块负责将原始图像压缩为 H.264 码流。

主要功能：

1. 图像格式转换，例如 YUYV 转 YUV420P。
2. H.264 视频编码。
3. 码率控制。
4. GOP 设置。
5. SPS/PPS 信息输出。
6. 编码失败恢复。

推荐参数：

| 参数 | 推荐值 |
| --- | --- |
| 编码格式 | H.264 |
| 分辨率 | 与采集分辨率一致 |
| GOP | 25 / 30 |
| 码率 | 1 Mbps 到 4 Mbps |
| 编码延迟 | 低延迟模式 |

### 6.5 RTSP/RTP 推流模块

推流模块负责将 H.264 码流封装为 RTP 包，并通过 RTSP 会话提供给 AI 服务器拉取。

主要功能：

1. 创建 RTSP 服务或连接上级 RTSP 服务。
2. RTP 打包 H.264 NALU。
3. 维护客户端会话。
4. 推流异常检测。
5. 网络断开后自动重连。
6. 周期性心跳上报。

### 6.6 边缘端进程设计

边缘端建议采用单进程多线程结构：

| 线程 | 职责 |
| --- | --- |
| CaptureThread | V4L2 采集摄像头图像 |
| EncodeThread | 执行 H.264 编码 |
| StreamThread | 执行 RTSP/RTP 推流 |
| HeartbeatThread | 上报设备状态和网络状态 |
| WatchdogThread | 检测模块异常并执行恢复 |

## 7. AI 推理服务器架构设计

### 7.1 AI 服务器定位

AI 推理服务器是系统核心，负责多路视频接入、解码、推理、跟踪、报警判断和结果分发。服务器部署在具备 NVIDIA GPU 的 PC 上，使用 TensorRT 加速 YOLOv8 推理。

### 7.2 服务器模块划分

```text
+---------------------------+
| Stream Manager            |
+-------------+-------------+
              |
              v
+---------------------------+
| FFmpeg Receiver + Decoder |
+-------------+-------------+
              |
              v
+---------------------------+
| Shared Frame Queue        |
+-------------+-------------+
              |
              v
+---------------------------+
| Inference Worker Pool     |
+-------------+-------------+
              |
              v
+---------------------------+
| Preprocess + TensorRT     |
+-------------+-------------+
              |
              v
+---------------------------+
| Postprocess + NMS         |
+-------------+-------------+
              |
              v
+---------------------------+
| ByteTrack Tracker         |
+-------------+-------------+
              |
              v
+---------------------------+
| Alarm Rule Engine         |
+-------------+-------------+
              |
              v
+---------------------------+
| WebSocket Result Server   |
+---------------------------+
```

### 7.3 视频接收模块

视频接收模块使用 FFmpeg 接入 RTSP 视频流。

处理流程：

```text
RTSP URL
  |
  v
avformat_open_input
  |
  v
avformat_find_stream_info
  |
  v
av_read_frame
  |
  v
AVPacket
```

主要功能：

1. 支持 RTSP URL 配置。
2. 支持 TCP/UDP 拉流方式。
3. 自动识别视频流索引。
4. 支持拉流超时配置。
5. 支持断流重连。
6. 支持多路视频流管理。

### 7.4 视频解码模块

解码模块负责将 H.264 `AVPacket` 解码为 `AVFrame`，再转换为 OpenCV 可处理的图像格式。基础实现采用 FFmpeg 软件解码，工程优化方案可引入 NVIDIA NVDEC 硬件解码，将解码任务从 CPU 转移到 GPU。

软件解码流程：

```text
AVPacket
  |
  v
avcodec_send_packet
  |
  v
avcodec_receive_frame
  |
  v
AVFrame
  |
  v
sws_scale
  |
  v
OpenCV Mat: BGR
```

NVDEC 硬件解码流程：

```text
AVPacket
  |
  v
FFmpeg CUVID / NVDEC
  |
  v
GPU Decoded Frame
  |
  v
GPU Preprocess / Download to CPU
  |
  v
TensorRT Input / OpenCV Mat
```

设计要点：

1. 默认使用 FFmpeg 软件解码。
2. 可扩展 NVIDIA NVDEC 硬件解码。
3. 解码线程与推理线程通过队列解耦。
4. 队列满时采用丢弃旧帧策略，优先保证实时性。
5. 解码异常时触发拉流重连。
6. 多路高清视频场景优先使用 NVDEC，降低 CPU 解码压力。

### 7.5 帧队列设计

帧队列用于解耦解码速度和推理速度。多路摄像头场景下，多个解码线程将图像帧写入共享推理队列，由推理工作线程池统一调度 TensorRT 推理任务。

推荐策略：

| 策略项 | 说明 |
| --- | --- |
| 队列类型 | 有界阻塞队列 |
| 队列大小 | 每路视频 3 到 8 帧 |
| 满队列策略 | 丢弃最旧帧 |
| 时间戳 | 使用采集时间或服务器接收时间 |
| 线程安全 | 使用 mutex + condition_variable |
| 调度策略 | 按时间戳和摄像头公平调度，避免单路视频长期占用推理资源 |

### 7.6 Inference Worker Pool 推理线程池

推理线程池用于提升多路视频并发处理能力。拉流、解码和推理不再串行绑定，解码线程只负责生产帧，推理工作线程负责从共享队列中取帧并执行预处理、TensorRT 推理和后处理。

工作流程：

```text
DecodeThread[1] ----+
DecodeThread[2] ----+--> Shared Frame Queue --> InferenceWorker[1]
DecodeThread[N] ----+                         --> InferenceWorker[2]
                                               --> InferenceWorker[M]
```

设计要点：

1. 每路视频独立拉流和解码。
2. 多路解码结果进入共享推理队列。
3. 推理线程数量根据 GPU 性能配置。
4. 每个推理线程使用独立 TensorRT Execution Context。
5. 支持按路数、帧率和队列长度动态降帧。
6. 支持 Batch Inference，将多路帧合并为批次执行推理。
7. 推理完成后按 `camera_id` 将结果送入对应的跟踪器。

推荐配置：

| 参数 | 推荐值 |
| --- | --- |
| inference_worker_count | 1 到 4 |
| shared_queue_size | 16 到 64 |
| batch_size | 1 到 8 |
| max_frame_delay_ms | 200 到 500 |
| overload_policy | drop_oldest |

### 7.7 图像预处理模块

预处理模块将解码后的图像转换为 YOLOv8 TensorRT Engine 所需输入。

主要步骤：

1. Letterbox 等比例缩放。
2. BGR 转 RGB。
3. 像素归一化到 `[0, 1]`。
4. HWC 转 CHW。
5. 使用 Pinned Memory 和 `cudaMemcpyAsync` 将输入复制到 GPU 显存。
6. 记录缩放比例和 padding，用于后处理还原坐标。
7. 在 NVDEC 场景下可将缩放、颜色转换和归一化迁移到 GPU，减少 CPU-GPU 数据拷贝。

推荐输入尺寸：

| 模型 | 输入尺寸 |
| --- | --- |
| YOLOv8n | 640x640 |
| YOLOv8s | 640x640 |
| 自定义安全帽模型 | 640x640 |

## 8. TensorRT 推理设计

### 8.1 模型转换流程

YOLOv8 模型部署流程如下：

```text
PyTorch .pt
  |
  v
Export ONNX
  |
  v
ONNX Simplify
  |
  v
Build TensorRT Engine
  |
  v
.engine Runtime
```

参考命令：

```bash
yolo export model=yolov8n.pt format=onnx opset=12 simplify=True
trtexec --onnx=yolov8n.onnx --saveEngine=yolov8n_fp16.engine --fp16
```

如果使用动态输入尺寸，可采用：

```bash
trtexec \
  --onnx=yolov8n.onnx \
  --saveEngine=yolov8n_dynamic_fp16.engine \
  --fp16 \
  --minShapes=images:1x3x320x320 \
  --optShapes=images:1x3x640x640 \
  --maxShapes=images:1x3x960x960
```

### 8.2 推理流程

```text
OpenCV Mat
  |
  v
Preprocess
  |
  v
Pinned Memory
  |
  v
cudaMemcpyAsync HostToDevice
  |
  v
CUDA Stream
  |
  v
context.enqueueV2 / enqueueV3
  |
  v
cudaMemcpyAsync DeviceToHost
  |
  v
Decode YOLO Output
  |
  v
NMS
  |
  v
DetectionResult List
```

Batch 推理流程：

```text
Frame[Camera 1]
Frame[Camera 2]
Frame[Camera N]
  |
  v
Batch Preprocess
  |
  v
TensorRT Batch Inference
  |
  v
Split by camera_id
  |
  v
Postprocess + Tracking
```

### 8.3 TensorRT 优化策略

系统采用以下优化策略：

1. FP16 半精度推理，降低显存占用并提升吞吐。
2. Layer Fusion，减少 Kernel 调用次数。
3. Kernel Auto Tuning，选择最优 CUDA Kernel。
4. CUDA Stream 异步执行，减少同步等待。
5. Pinned Memory 页锁定内存，加速 Host 到 Device 的数据传输。
6. `cudaMemcpyAsync` 异步拷贝，降低 CPU-GPU 同步等待。
7. GPU 显存复用，避免频繁申请和释放。
8. Batch 推理扩展，提高多路视频处理效率。
9. Dynamic Shape 支持不同分辨率输入。
10. 预处理 CUDA 化，减少 CPU 图像转换开销。
11. 后处理和 NMS 可迁移到 GPU，进一步降低端到端延迟。

### 8.4 GPU 视频分析流水线优化

基础方案采用 `FFmpeg 软件解码 -> OpenCV Mat -> TensorRT` 的处理链路，开发简单、调试方便，适合原型阶段。

多路高清视频场景建议升级为 NVIDIA 硬件解码方案：

```text
RTSP
  |
  v
FFmpeg Demux
  |
  v
NVDEC Hardware Decode
  |
  v
GPU Frame
  |
  v
CUDA Preprocess
  |
  v
TensorRT Inference
  |
  v
GPU/CPU Postprocess
  |
  v
ByteTrack
  |
  v
Alarm Engine
```

说明：

1. NVDEC 将 H.264/H.265 解码任务从 CPU 转移到 GPU，适合多路 720P/1080P 视频分析。
2. 若预处理、NMS 和跟踪仍在 CPU 执行，中间仍会产生 GPU 到 CPU 的数据拷贝。
3. 完整全 GPU 流水线需要将预处理、后处理和部分跟踪逻辑继续 GPU 化。
4. 工程落地时可分阶段实现：先使用软件解码保证功能，再引入 NVDEC 和 CUDA 预处理优化性能。

### 8.5 推理引擎封装

建议封装统一推理类：

```cpp
class YoloTensorRTDetector {
public:
    bool loadEngine(const std::string& enginePath);
    std::vector<DetectionResult> infer(const cv::Mat& frame);
    std::vector<DetectionResult> inferBatch(const std::vector<cv::Mat>& frames);
    void release();

private:
    bool preprocess(const cv::Mat& frame);
    bool preprocessBatch(const std::vector<cv::Mat>& frames);
    bool doInference();
    std::vector<DetectionResult> postprocess();
};
```

### 8.6 检测结果结构

```cpp
struct DetectionResult {
    int camera_id;
    int class_id;
    std::string class_name;
    float confidence;
    cv::Rect bbox;
    int64_t timestamp;
};
```

## 9. 目标检测与跟踪设计

### 9.1 检测类别

系统默认支持以下类别：

| 类别 | 英文标识 | 说明 |
| --- | --- | --- |
| 人员 | person | 人员入侵、滞留、人数统计 |
| 汽车 | car | 车辆检测 |
| 自行车 | bicycle | 非机动车检测 |
| 摩托车 | motorcycle | 摩托车检测 |
| 头盔 | helmet | 安全帽或骑行头盔检测 |

### 9.2 后处理流程

YOLO 输出需要经过后处理得到最终检测框。

处理步骤：

1. 解析模型输出 Tensor。
2. 根据置信度阈值过滤低分框。
3. 将模型输入坐标还原到原始图像坐标。
4. 按类别执行 NMS。
5. 输出检测结果列表。

推荐阈值：

| 参数 | 推荐值 |
| --- | --- |
| confidence_threshold | 0.25 到 0.5 |
| nms_threshold | 0.45 到 0.6 |
| max_detections | 100 |

### 9.3 ByteTrack 跟踪模块

ByteTrack 用于为连续帧中的目标分配稳定 ID。

主要功能：

1. 为检测目标分配 `track_id`。
2. 维护目标状态。
3. 处理目标短暂遮挡。
4. 记录目标轨迹。
5. 为人员滞留、区域统计提供时序基础。

### 9.4 跟踪结果结构

```cpp
struct TrackResult {
    int camera_id;
    int track_id;
    int class_id;
    std::string class_name;
    float confidence;
    cv::Rect bbox;
    std::vector<cv::Point> trajectory;
    int64_t first_seen_time;
    int64_t last_seen_time;
};
```

## 10. 报警管理设计

### 10.1 报警规则引擎

报警规则引擎基于检测结果、跟踪 ID、ROI 区域和时间阈值判断是否触发报警。

支持规则：

| 规则 | 触发条件 | 输出 |
| --- | --- | --- |
| 人员入侵 | person 进入禁区 ROI | intrusion alarm |
| 人员滞留 | person 在 ROI 内停留超过阈值 | loitering alarm |
| 人数统计 | ROI 内 person 数量变化 | people_count |
| 未戴头盔 | person 或 motorcycle 附近未检测到 helmet | no_helmet alarm |
| 车辆进入 | car 进入指定区域 | vehicle alarm |

### 10.2 ROI 区域配置

每路摄像头支持独立 ROI 配置。

ROI 数据结构：

```cpp
struct RoiRegion {
    int camera_id;
    std::string name;
    std::string rule_type;
    std::vector<cv::Point> polygon;
    int threshold_seconds;
    bool enabled;
};
```

ROI 判断方式：

1. 取目标框底部中心点或中心点作为判断点。
2. 判断该点是否位于多边形 ROI 内。
3. 对进入 ROI 的目标执行规则判断。

### 10.3 人员入侵报警

触发流程：

```text
TrackResult class == person
  |
  v
bbox center in forbidden ROI
  |
  v
check duplicate alarm suppression
  |
  v
create intrusion alarm
```

设计要点：

1. 同一目标在短时间内不重复报警。
2. 报警事件保存截图。
3. 报警事件推送到 Qt 客户端。

### 10.4 人员滞留报警

触发流程：

```text
TrackResult class == person
  |
  v
track_id remains in ROI
  |
  v
duration > threshold_seconds
  |
  v
create loitering alarm
```

设计要点：

1. 以 `track_id` 为单位统计停留时间。
2. 目标离开 ROI 后清除计时状态。
3. 可配置滞留阈值，例如 30 秒、60 秒、300 秒。

### 10.5 报警事件结构

```cpp
struct AlarmEvent {
    int id;
    int camera_id;
    std::string alarm_type;
    std::string alarm_level;
    int track_id;
    std::string alarm_time;
    std::string image_path;
    cv::Rect bbox;
    float confidence;
    std::string status;
};
```

### 10.6 报警抑制策略

为避免同一事件重复报警，需要设置抑制策略：

| 策略 | 说明 |
| --- | --- |
| 同目标抑制 | 同一个 `track_id` 在冷却时间内只报警一次 |
| 同区域抑制 | 同一 ROI 在冷却时间内限制报警频率 |
| 级别过滤 | 低置信度报警不入库或只展示 |
| 恢复触发 | 目标离开区域后再次进入才允许重新报警 |

## 11. WebSocket 通信设计

### 11.1 通信方式

AI 服务器作为 WebSocket Server，Qt 客户端作为 WebSocket Client。

WebSocket 只传输结构化结果和状态信息，不传输实时视频帧。生产板载 Qt 直接显示统一采集模块提供的本地帧；RTSP 视频发往 AI 服务器，主机 Qt 拉流仅用于测试。

WebSocket 通信内容包括：

1. 视频检测结果。
2. 跟踪 ID。
3. 报警事件。
4. 摄像头状态。
5. 心跳信息。

### 11.2 检测结果消息

```json
{
  "type": "detection",
  "camera_id": 1,
  "timestamp": "2026-06-26 14:30:00.125",
  "frame_width": 1280,
  "frame_height": 720,
  "objects": [
    {
      "track_id": 3,
      "class_id": 0,
      "class_name": "person",
      "confidence": 0.92,
      "bbox": {
        "x": 120,
        "y": 80,
        "w": 60,
        "h": 150
      }
    }
  ]
}
```

### 11.3 报警消息

```json
{
  "type": "alarm",
  "camera_id": 1,
  "timestamp": "2026-06-26 14:30:05.320",
  "alarm": {
    "id": 1001,
    "alarm_type": "intrusion",
    "alarm_level": "high",
    "track_id": 3,
    "image_path": "deploy/ai_server/snapshots/camera_1/1001.jpg",
    "status": "unhandled"
  }
}
```

### 11.4 心跳消息

```json
{
  "type": "heartbeat",
  "camera_id": 1,
  "timestamp": "2026-06-26 14:30:10.000",
  "stream_status": "online",
  "inference_status": "running",
  "fps": 25.0
}
```

## 12. Qt 客户端架构设计

### 12.1 客户端定位

Qt 客户端负责监控业务交互，不执行 AI 推理。生产客户端运行在 i.MX6ULL 板载显示器上，从统一端侧采集模块接收本地预览帧，通过 WebSocket 接收检测结果和报警信息，然后根据 `camera_id`、时间戳和画面尺寸完成目标框叠加、报警提醒和历史记录查询。它不为本地预览回拉自身 RTSP。

客户端视频来源支持以下方式：

| 方式 | 说明 | 适用场景 |
| --- | --- | --- |
| 板载本地帧 | 单一 V4L2 采集模块把本地帧直接交给 Qt | 生产部署，避免无意义的本机 RTSP 编解码 |
| 直接拉边缘端 RTSP | 主机 Qt 客户端连接 i.MX6ULL 或摄像头 RTSP 地址 | 开发、传输验证和回归测试 |
| 拉 AI 服务器转发 RTSP | 主机 Qt 客户端拉取服务器转发视频 | 可选的跨网段管理客户端 |

### 12.2 客户端模块划分

```text
+--------------------------+
| Main Window              |
+------------+-------------+
             |
             v
+--------------------------+
| Local Preview Provider   |
+------------+-------------+
             |
             v
+--------------------------+
| Detection Overlay Module |
+------------+-------------+
             |
             v
+--------------------------+
| Alarm UI Module          |
+------------+-------------+
             |
             v
+--------------------------+
| WebSocket Client Module  |
+------------+-------------+
             |
             v
+--------------------------+
| SQLite Storage Module    |
+--------------------------+
```

### 12.3 实时视频显示

显示模式：

1. 单画面。
2. 四画面。
3. 九画面。

设计要点：

1. 每个视频窗口绑定一个 `camera_id`。
2. 每个视频窗口维护对应的 RTSP 地址和 WebSocket 检测结果缓存。
3. 视频显示与 WebSocket 结果按时间戳或最新帧对齐。
4. 当时间戳无法严格对齐时，使用最新检测结果进行近实时叠加。
5. WebSocket 断开不影响 RTSP 视频播放，RTSP 断开不影响报警历史查询。
6. UI 主线程只负责绘制，不执行阻塞计算。
7. 支持全屏预览和窗口切换。

### 12.4 检测框绘制

检测框绘制内容：

1. 目标类别。
2. 置信度。
3. 跟踪 ID。
4. 报警状态。
5. 目标轨迹。

绘制样式建议：

| 类别 | 颜色 |
| --- | --- |
| person | 绿色 |
| car | 蓝色 |
| bicycle | 青色 |
| motorcycle | 黄色 |
| helmet | 紫色 |
| alarm | 红色 |

### 12.5 报警管理界面

报警管理界面包括：

1. 实时报警列表。
2. 报警详情查看。
3. 报警截图查看。
4. 报警状态处理。
5. 历史报警查询。
6. 按时间、摄像头、报警类型过滤。

### 12.6 客户端线程模型

| 线程 | 职责 |
| --- | --- |
| UI Thread | 界面显示和用户交互 |
| RTSP Video Thread | 拉取和解码客户端视频流 |
| Video Render Thread | 视频帧刷新和图像转换 |
| WebSocket Thread | 接收服务器检测与报警消息 |
| Database Thread | SQLite 读写 |
| Snapshot Load Thread | 异步加载报警截图 |

## 13. 数据库设计

系统使用 SQLite 保存报警数据、摄像头配置和 ROI 配置。

### 13.1 报警表

```sql
CREATE TABLE IF NOT EXISTS alarm_table (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    camera_id INTEGER NOT NULL,
    alarm_type TEXT NOT NULL,
    alarm_level TEXT NOT NULL,
    alarm_time TEXT NOT NULL,
    track_id INTEGER,
    class_name TEXT,
    confidence REAL,
    bbox_x INTEGER,
    bbox_y INTEGER,
    bbox_w INTEGER,
    bbox_h INTEGER,
    image_path TEXT,
    status TEXT DEFAULT 'unhandled',
    created_at TEXT DEFAULT CURRENT_TIMESTAMP
);
```

### 13.2 摄像头表

```sql
CREATE TABLE IF NOT EXISTS camera_table (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    camera_name TEXT NOT NULL,
    rtsp_url TEXT NOT NULL,
    location TEXT,
    enabled INTEGER DEFAULT 1,
    created_at TEXT DEFAULT CURRENT_TIMESTAMP,
    updated_at TEXT DEFAULT CURRENT_TIMESTAMP
);
```

### 13.3 ROI 配置表

```sql
CREATE TABLE IF NOT EXISTS roi_table (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    camera_id INTEGER NOT NULL,
    roi_name TEXT NOT NULL,
    rule_type TEXT NOT NULL,
    polygon_json TEXT NOT NULL,
    threshold_seconds INTEGER DEFAULT 0,
    enabled INTEGER DEFAULT 1,
    created_at TEXT DEFAULT CURRENT_TIMESTAMP,
    updated_at TEXT DEFAULT CURRENT_TIMESTAMP
);
```

### 13.4 系统配置表

```sql
CREATE TABLE IF NOT EXISTS system_config_table (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    config_key TEXT NOT NULL UNIQUE,
    config_value TEXT NOT NULL,
    description TEXT,
    updated_at TEXT DEFAULT CURRENT_TIMESTAMP
);
```

## 14. 多线程与并发架构

### 14.1 边缘端线程模型

```text
CaptureThread
  |
  v
FrameQueue
  |
  v
EncodeThread
  |
  v
PacketQueue
  |
  v
StreamThread
```

### 14.2 服务器线程模型

```text
StreamThread[N]
  |
  v
DecodeThread[N]
  |
  v
SharedInferenceQueue
  |
  v
InferenceWorkerPool[M]
  |
  v
PostprocessThread / TrackingThread[N]
  |
  v
AlarmThread
  |
  v
WebSocketThread
```

### 14.3 并发设计原则

1. 视频拉流、解码、推理、报警和通信相互解耦。
2. 每路视频独立维护状态，避免单路故障影响其他通道。
3. 推理线程可以共享 TensorRT Engine，但每个执行上下文需要独立管理。
4. 队列使用容量限制，防止内存无限增长。
5. 实时系统优先保证低延迟，必要时丢弃旧帧。
6. UI 主线程禁止执行耗时任务。
7. 多路视频进入共享推理队列，由 Worker Pool 统一调度 GPU 推理资源。
8. GPU 满载时优先降低分析帧率，不影响客户端基础视频预览。

## 15. 配置文件设计

建议使用 YAML 或 JSON 作为系统配置文件。

示例：

```yaml
server:
  websocket_host: "0.0.0.0"
  websocket_port: 9000
  snapshot_dir: "deploy/ai_server/snapshots"

inference:
  engine_path: "deploy/ai_server/models/engine/yolov8n_fp16.engine"
  input_width: 640
  input_height: 640
  confidence_threshold: 0.35
  nms_threshold: 0.50
  use_fp16: true
  worker_count: 2
  batch_size: 4
  use_cuda_stream: true
  use_pinned_memory: true
  use_nvdec: false

cameras:
  - id: 1
    name: "front_gate"
    rtsp_url: "rtsp://192.168.1.20:8554/live"
    client_rtsp_url: "rtsp://192.168.1.20:8554/live"
    enabled: true
  - id: 2
    name: "warehouse"
    rtsp_url: "rtsp://192.168.1.21:8554/live"
    client_rtsp_url: "rtsp://192.168.1.21:8554/live"
    enabled: true

alarm:
  duplicate_suppress_seconds: 30
  loitering_threshold_seconds: 60
```

## 16. 部署架构

### 16.1 边缘端部署

部署环境：

| 项目 | 说明 |
| --- | --- |
| 硬件 | i.MX6ULL 开发板 |
| 操作系统 | Embedded Linux |
| 摄像头接口 | USB / Ethernet |
| 采集接口 | V4L2 |
| 编码方式 | H.264 |
| 传输方式 | RTSP/RTP |

运行进程：

1. `camera_capture`
2. `h264_encoder`
3. `rtsp_streamer`
4. `edge_watchdog`

### 16.2 AI 服务器部署

部署环境：

| 项目 | 说明 |
| --- | --- |
| 操作系统 | Ubuntu |
| GPU | NVIDIA RTX 4060 或同等级 GPU |
| 推理框架 | TensorRT |
| 加速库 | CUDA、cuDNN |
| 视频处理 | FFmpeg、OpenCV、NVDEC 可选 |
| 通信 | WebSocket |

运行服务：

1. `stream_server`
2. `decode_service`
3. `inference_worker_pool`
4. `alarm_service`
5. `websocket_server`
6. `rtsp_relay_service` 可选，用于向客户端统一转发视频流

### 16.3 Qt 客户端部署

部署环境：

| 项目 | 说明 |
| --- | --- |
| 生产硬件 | i.MX6ULL 板载显示器 |
| 操作系统 | Embedded Linux；Windows / Ubuntu 仅用于主机开发与测试 |
| GUI 框架 | 板载 Qt 5，ARMv7 交叉编译 |
| 本地数据库 | SQLite |
| 视频显示 | 统一 V4L2 采集模块提供的本地帧；RTSP Client 仅作主机测试 |
| 通信方式 | WebSocket Client |

客户端功能：

1. 实时视频预览。
2. 检测结果叠加。
3. 报警列表展示。
4. 报警截图查看。
5. 历史记录查询。
6. 摄像头配置管理。

## 17. 性能指标

### 17.1 推荐性能目标

| 指标 | 目标值 |
| --- | --- |
| 单路视频分辨率 | 1280x720 |
| 单路视频帧率 | 15 到 25 FPS |
| 推理模型 | YOLOv8n |
| TensorRT FP16 推理帧率 | 100 FPS 以上 |
| 单路端到端延迟 | 小于 300 ms |
| 报警推送延迟 | 小于 500 ms |
| 支持路数 | 4 到 9 路，按 GPU 性能扩展 |

### 17.2 性能优化方向

1. 使用 TensorRT FP16 Engine。
2. 使用 CUDA Stream 异步推理。
3. 使用 Pinned Memory 和 `cudaMemcpyAsync` 降低 CPU-GPU 拷贝开销。
4. 多路视频采用 Batch 推理。
5. 解码帧队列采用丢旧帧策略。
6. 预处理尽量迁移到 GPU。
7. 使用 NVDEC 硬件解码降低 CPU 压力。
8. 使用 Inference Worker Pool 提升多路视频并发处理能力。
9. 降低不必要的 UI 重绘频率。

## 18. 架构优化方案

### 18.1 视频流与检测结果分离

WebSocket 主要用于传输检测结果、报警事件和系统状态，不适合承载实时视频数据。系统应将视频流与检测结果拆分为两条链路：

```text
视频链路：
i.MX6ULL / Camera -> RTSP/H.264 -> Qt Client

分析链路：
i.MX6ULL / Camera -> RTSP/H.264 -> AI Server -> TensorRT -> Detection Result

结果链路：
AI Server -> WebSocket/JSON -> Qt Client
```

该方案有三个优势：

1. 降低 WebSocket 通信压力。
2. 视频播放和 AI 分析互不阻塞。
3. 客户端可根据 `camera_id` 和时间戳独立叠加检测框。

### 18.2 Inference Worker Pool

多路摄像头接入后，AI 服务器容易成为系统瓶颈。推荐引入推理工作线程池，将拉流、解码、推理、跟踪和报警进一步解耦。

```text
RTSP Stream[N]
  |
  v
DecodeThread[N]
  |
  v
Shared Frame Queue
  |
  v
Inference Worker Pool
  |
  v
TensorRT FP16 / Batch Inference
  |
  v
Postprocess + ByteTrack
  |
  v
Alarm Engine + WebSocket Push
```

工程实现要点：

1. 每路视频独立拉流和解码。
2. 多路视频帧进入共享推理队列。
3. 推理 Worker 根据 GPU 能力配置数量。
4. 每个 Worker 使用独立 TensorRT Execution Context。
5. GPU 压力过高时丢弃旧帧，优先保证实时性。
6. 多路小模型场景可启用 Batch Inference 提升吞吐。

### 18.3 TensorRT 深度优化

TensorRT 优化不应只停留在 FP16，还应结合 CUDA 运行时机制降低数据传输和调度开销。

推荐优化链路：

```text
Decoded Frame
  |
  v
Pinned Memory
  |
  v
cudaMemcpyAsync
  |
  v
CUDA Stream
  |
  v
TensorRT enqueueV2 / enqueueV3
  |
  v
Async Output Copy
  |
  v
Postprocess / NMS
```

重点措施：

1. 使用 FP16 Engine 提升推理速度。
2. 使用 Pinned Memory 提升 Host 到 Device 拷贝效率。
3. 使用 CUDA Stream 实现异步拷贝和异步推理。
4. 使用 Batch Inference 提升多路视频吞吐。
5. 复用输入输出显存，避免频繁申请释放。
6. 将预处理、NMS 等后处理迁移到 GPU，降低 CPU 占用。

### 18.4 NVDEC 硬件解码

当系统接入多路 720P 或 1080P 视频时，CPU 软件解码可能成为瓶颈。推荐在服务器端引入 NVIDIA NVDEC，将 H.264/H.265 解码任务从 CPU 转移到 GPU。

优化流水线：

```text
RTSP
  |
  v
FFmpeg Demux
  |
  v
NVDEC Hardware Decode
  |
  v
GPU Frame
  |
  v
CUDA Preprocess
  |
  v
TensorRT Inference
  |
  v
ByteTrack
  |
  v
Alarm Engine
```

注意事项：

1. NVDEC 能显著降低 CPU 解码占用。
2. 如果后处理和跟踪仍在 CPU 上执行，仍会发生 GPU 到 CPU 的数据回传。
3. 全 GPU 流水线需要继续 GPU 化预处理、后处理和部分跟踪逻辑。
4. 项目实施建议先完成 FFmpeg 软件解码版本，再逐步加入 NVDEC 优化。

## 19. 可靠性设计

### 19.1 边缘端可靠性

1. 摄像头断开后自动重新初始化。
2. 网络异常后自动重连推流。
3. 编码异常后重启编码器。
4. 心跳机制上报设备状态。
5. 看门狗监控主进程。

### 19.2 服务器可靠性

1. RTSP 拉流失败自动重试。
2. 解码异常自动恢复。
3. 推理异常隔离单路视频。
4. WebSocket 客户端断开后自动清理连接。
5. 报警截图保存失败时仍保留报警记录。
6. 日志记录关键异常。

### 19.3 客户端可靠性

1. WebSocket 断开后自动重连。
2. 数据库写入失败时提示用户。
3. 视频窗口异常时显示离线状态。
4. UI 操作与后台任务分离，避免界面卡死。

## 20. 安全设计

### 20.1 网络安全

1. RTSP 和 WebSocket 端口限制在内网使用。
2. 支持 WebSocket Token 鉴权。
3. 摄像头 RTSP 地址不在客户端明文展示。
4. 服务器配置文件限制访问权限。

### 20.2 数据安全

1. 报警截图按摄像头和日期分目录保存。
2. 数据库定期备份。
3. 删除报警记录时同步处理截图文件。
4. 关键操作记录日志。

### 20.3 运行安全

1. 配置文件校验。
2. 模型文件完整性检查。
3. 队列容量限制，避免内存耗尽。
4. 进程异常退出后自动拉起。

## 21. 日志设计

日志建议按模块分类：

| 日志类型 | 内容 |
| --- | --- |
| edge.log | 采集、编码、推流状态 |
| stream.log | 拉流、解码、断流重连 |
| inference.log | 模型加载、推理耗时、TensorRT 异常 |
| alarm.log | 报警触发、抑制、入库 |
| websocket.log | 客户端连接、消息发送 |
| client.log | Qt 客户端运行状态 |

日志级别：

1. DEBUG
2. INFO
3. WARN
4. ERROR
5. FATAL

## 22. 关键类设计

### 22.1 视频帧结构

```cpp
struct VideoFrame {
    int camera_id;
    int width;
    int height;
    int64_t timestamp;
    cv::Mat image;
};
```

### 22.2 视频流管理类

```cpp
class StreamManager {
public:
    bool addCamera(int cameraId, const std::string& rtspUrl);
    bool removeCamera(int cameraId);
    bool start();
    void stop();
};
```

### 22.3 FFmpeg 解码类

```cpp
class FFmpegDecoder {
public:
    bool open(const std::string& rtspUrl);
    bool readFrame(VideoFrame& frame);
    void close();
};
```

### 22.4 TensorRT 检测类

```cpp
class YoloTensorRTDetector {
public:
    bool loadEngine(const std::string& enginePath);
    std::vector<DetectionResult> infer(const VideoFrame& frame);
    std::vector<std::vector<DetectionResult>> inferBatch(
        const std::vector<VideoFrame>& frames
    );
    void release();
};
```

### 22.5 推理工作线程池类

```cpp
class InferenceWorkerPool {
public:
    bool start(int workerCount, int batchSize);
    bool submitFrame(const VideoFrame& frame);
    void setResultCallback(
        std::function<void(int, const std::vector<DetectionResult>&)> callback
    );
    void stop();
};
```

### 22.6 目标跟踪类

```cpp
class ObjectTracker {
public:
    std::vector<TrackResult> update(
        int cameraId,
        const std::vector<DetectionResult>& detections
    );
};
```

### 22.7 报警管理类

```cpp
class AlarmManager {
public:
    std::vector<AlarmEvent> check(
        const VideoFrame& frame,
        const std::vector<TrackResult>& tracks
    );
};
```

### 22.8 WebSocket 服务类

```cpp
class ResultWebSocketServer {
public:
    bool start(const std::string& host, int port);
    void broadcastDetection(const DetectionMessage& message);
    void broadcastAlarm(const AlarmEvent& alarm);
    void stop();
};
```

## 23. 项目目录建议

建议项目目录如下：

```text
Smart_video_surveillance_system/
  edge/
    capture/
    encoder/
    streamer/
    watchdog/
  server/
    stream/
    decoder/
    inference/
    tracker/
    alarm/
    websocket/
    config/
  client/
    ui/
    video/
    overlay/
    alarm/
    database/
  deploy/
    edge_imx6ull/
      bin/
      config/
      scripts/
      systemd/
      logs/
    ai_server/
      bin/
      config/
      scripts/
      models/
        pytorch/
        onnx/
        engine/
      logs/
      snapshots/
    qt_client/
      bin/
      config/
      scripts/
      logs/
      database/
  configs/
    server.yaml
    cameras.yaml
  database/
    schema.sql
  harness/
    tasks/
    contracts/
    context/
    decisions/
```

## 24. 开发实施计划

### 24.1 第一阶段：视频采集与推流

目标：

1. 完成 i.MX6ULL V4L2 摄像头采集。
2. 完成 H.264 编码。
3. 完成 RTSP 推流。
4. PC 端可使用 VLC 或 FFmpeg 正常拉流播放。

验收标准：

1. 视频流稳定运行 1 小时以上。
2. 分辨率和帧率达到配置要求。
3. 断网恢复后可重新推流。

### 24.2 第二阶段：服务器拉流与解码

目标：

1. 完成 FFmpeg RTSP 拉流。
2. 完成 H.264 解码。
3. 转换为 OpenCV Mat。
4. 支持多路视频接入。

验收标准：

1. 单路解码稳定。
2. 多路拉流互不影响。
3. 断流后自动重连。

### 24.3 第三阶段：YOLO + TensorRT 推理

目标：

1. 完成 YOLOv8 模型导出 ONNX。
2. 完成 TensorRT FP16 Engine 构建。
3. 完成 C++ 推理封装。
4. 完成检测框后处理和 NMS。

验收标准：

1. 单张图片推理结果正确。
2. 视频流实时推理正常。
3. RTX 4060 上 YOLOv8n TensorRT FP16 推理达到 100 FPS 以上。

### 24.4 第四阶段：跟踪与报警

目标：

1. 集成 ByteTrack。
2. 实现人员入侵报警。
3. 实现人员滞留报警。
4. 实现人数统计。
5. 实现报警截图保存。

验收标准：

1. 目标 ID 在连续帧中稳定。
2. ROI 入侵报警准确触发。
3. 滞留报警按时间阈值触发。
4. 报警数据写入 SQLite。

### 24.5 第五阶段：Qt 客户端

目标：

1. 完成单画面、四画面、九画面显示。
2. 完成 WebSocket 检测结果接收。
3. 完成检测框和跟踪 ID 绘制。
4. 完成报警列表和历史查询。

验收标准：

1. 客户端实时显示视频和检测框。
2. 报警事件实时弹出。
3. 历史报警可查询、过滤和查看截图。

### 24.6 第六阶段：联调与优化

目标：

1. 端到端联调。
2. 优化延迟和帧率。
3. 完善异常恢复。
4. 完善日志和配置。

验收标准：

1. 系统稳定运行 8 小时以上。
2. 单路端到端延迟小于 300 ms。
3. 报警推送延迟小于 500 ms。
4. 异常断流、断网后可自动恢复。

## 25. 测试方案

### 25.1 单元测试

测试内容：

1. 配置文件解析。
2. ROI 点位判断。
3. NMS 后处理。
4. 报警规则判断。
5. WebSocket JSON 编解码。
6. SQLite 数据写入和查询。

### 25.2 集成测试

测试内容：

1. i.MX6ULL 到 AI 服务器 RTSP 推流。
2. 板载 Qt 从统一采集模块显示本地帧；主机 Qt RTSP 拉流仅作为回归测试。
3. FFmpeg 软件解码或 NVDEC 硬件解码到可推理帧。
4. 解码帧进入 Inference Worker Pool。
5. TensorRT 推理结果进入 ByteTrack。
6. 跟踪结果进入报警规则。
7. 报警结果通过 WebSocket 推送到 Qt 客户端。

### 25.3 性能测试

测试指标：

1. 拉流帧率。
2. 解码耗时。
3. 预处理耗时。
4. TensorRT 推理耗时。
5. Batch 推理吞吐。
6. 后处理耗时。
7. WebSocket 消息延迟。
8. Qt 绘制帧率。
9. CPU、GPU、内存占用。
10. NVDEC 开启前后的 CPU 占用对比。

### 25.4 稳定性测试

测试场景：

1. 摄像头拔插。
2. 网络断开和恢复。
3. RTSP 服务异常。
4. GPU 推理异常。
5. 客户端断开重连。
6. 数据库文件异常。
7. 长时间运行压力测试。

## 26. 风险与应对

| 风险 | 影响 | 应对方案 |
| --- | --- | --- |
| i.MX6ULL 编码性能不足 | 推流帧率低 | 降低分辨率，使用 MJPEG 摄像头，选择硬件编码方案 |
| RTSP 网络不稳定 | 视频中断 | 增加心跳、超时重连和状态监控 |
| 多路视频推理压力大 | 延迟升高 | 使用 TensorRT FP16、Batch 推理、降低输入帧率 |
| CPU 解码压力过高 | 多路视频卡顿 | 引入 NVDEC 硬件解码，降低 CPU 解码占用 |
| 目标跟踪 ID 跳变 | 滞留报警不准 | 调整 ByteTrack 阈值，优化检测置信度 |
| 报警重复触发 | 用户体验差 | 增加报警冷却时间和同目标抑制 |
| Qt UI 卡顿 | 展示不流畅 | 后台线程处理数据，UI 线程只绘制 |
| 光照变化影响检测 | 漏检误检 | 补充训练数据，进行模型微调 |

## 27. 技术栈汇总

| 方向 | 技术 |
| --- | --- |
| 嵌入式系统 | Linux、i.MX6ULL |
| 视频采集 | V4L2 |
| 视频编码 | H.264 |
| 视频传输 | RTSP、RTP |
| 视频解码 | FFmpeg、NVDEC 可选 |
| 图像处理 | OpenCV、CUDA 预处理可选 |
| 目标检测 | YOLOv8 |
| 推理加速 | TensorRT、CUDA、cuDNN、FP16、Batch Inference |
| 目标跟踪 | ByteTrack |
| 客户端 | Qt |
| 通信 | RTSP、WebSocket |
| 数据库 | SQLite |
| 开发语言 | C++、Python 辅助模型转换 |

## 28. 最终推荐架构

最终推荐采用如下落地架构：

```text
i.MX6ULL 边缘端：
V4L2 Capture + H.264 Encode + RTSP/RTP Stream

视频展示链路：
Local YUYV/RGB Frame + Board Qt Preview + Detection Overlay

远程分析视频链路：
Scaled Frame + H.264 Encode + RTSP/RTP + AI Server

AI 推理服务器：
FFmpeg Demux + Software Decode/NVDEC + Shared Frame Queue + Inference Worker Pool + TensorRT FP16/Batch + ByteTrack + Alarm Engine

结果回传链路：
AI Server + WebSocket JSON + Qt Alarm Management + SQLite
```

系统核心设计原则：

1. i.MX6ULL 负责单次采集、本地 Qt 预览、编码和推流，不承担 AI 推理。
2. AI 推理集中部署在 PC 服务器，便于利用 GPU 和 TensorRT 加速。
3. 视频流和检测结果分离传输，降低客户端耦合度。
4. 推理服务器使用 Inference Worker Pool 统一调度多路视频帧，提高 GPU 利用率。
5. TensorRT 推理结合 FP16、CUDA Stream、Pinned Memory 和 Batch Inference 优化吞吐。
6. 多路高清视频场景可引入 NVDEC 硬件解码，降低 CPU 占用。
7. 多线程队列架构解耦采集、解码、推理、报警和显示。
8. 报警规则基于跟踪 ID 和 ROI 区域实现，保证业务可扩展。
9. Qt 客户端聚焦可视化和管理，不执行耗时计算。

该架构兼顾边缘端低功耗、中心端高性能推理和客户端实时交互，适合课程设计、毕业设计、工程原型和小规模实际场景部署。
