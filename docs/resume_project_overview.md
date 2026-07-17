# 智能视频监控系统项目复盘

## 1. 项目定位

本项目是一个基于 i.MX6ULL、FFmpeg、YOLOv8、TensorRT 和 Qt 的智能视频监控系统。系统采用“边缘端采集 + 中心端 AI 推理 + 客户端可视化”的架构，把视频传输和检测结果传输拆成两条链路：实时视频走 RTSP/H.264，检测框、报警、心跳和状态消息走 WebSocket/JSON。

简历上可以概括为：

```text
基于 i.MX6ULL + TensorRT + Qt 的智能视频监控系统：端侧负责视频采集和 RTSP 推流，AI 服务器完成 FFmpeg 解码、YOLOv8 TensorRT 推理、检测结果发布，Qt 客户端完成 RTSP 播放、检测框叠加和报警展示。
```

当前 ATK-IMX6U 板卡已接入，已验证 OV5640 V4L2 采集、2592x1944 YUYV 单帧转 JPEG，并完成 320x240@15 fps `libx264` -> MediaMTX -> Qt RTSP probe 的 60 秒真机闭环。端侧已加入固定网络配置、SysVinit 开机启动、进程看门狗、FFmpeg 残留回收和 RTSP 断线恢复。服务端和客户端仍保留 MediaMTX + FFmpeg RTSP 仿真源，用于无板卡回归测试。

## 2. 为什么这样设计

i.MX6ULL 是低功耗嵌入式处理器，不适合直接运行 YOLO 这类深度学习模型。项目把端侧职责收敛为采集、编码、推流和看门狗，把 AI 推理放在带 NVIDIA GPU 的服务器上，用 TensorRT 加速 YOLOv8，既降低端侧复杂度，也便于后续统一升级模型和扩展多路摄像头。

视频和结构化结果分离是这个项目的核心设计点：

- RTSP/H.264 负责连续视频流，适合低延迟播放和标准播放器接入。
- WebSocket/JSON 负责轻量结构化消息，适合推送检测框、报警事件和运行状态。
- Qt 客户端通过 `camera_id` 把 RTSP 视频和 WebSocket 检测结果对齐，在本地完成叠框显示。
- WebSocket 不传输实时视频帧，避免重复编码、带宽浪费和客户端处理压力。

## 3. 项目框架

仓库按源码、部署产物、配置和工程记忆拆分：

```text
edge/                    i.MX6ULL 端侧源码，负责采集、编码、推流、看门狗
server/                  AI 服务器源码，负责拉流、解码、推理、后处理、WebSocket 推送
client/                  Qt 客户端源码，负责 RTSP 播放、检测框叠加、报警 UI 和本地历史
deploy/edge_imx6ull/     端侧部署包
deploy/ai_server/        AI 服务器部署包、模型、日志、快照和运行手册
deploy/qt_client/        Qt 客户端部署包、配置、本地数据库和启动脚本
configs/                 三端配置模板
database/                SQLite 初始 schema
harness/                 AI 协作任务、接口契约、环境上下文和项目长期记忆
docs/                    简历复盘、说明类文档
```

核心模块分工：

| 模块 | 主要职责 | 当前进展 |
| --- | --- | --- |
| `edge/` | V4L2 采集、H.264 编码、RTSP/RTP 推流、看门狗 | 已验证 OV5640 真机采集、5MP JPEG 抓拍、实时推流、SysVinit 自启动和异常恢复 |
| `server/decoder/` | FFmpeg 打开 RTSP、解封装、H.264 解码、BGR24 转换 | 已实现并通过 RTSP 仿真源验证 |
| `server/stream/` | 解码线程、帧生产、队列投递 | 已实现 `StreamWorker` |
| `server/common/` | 视频帧结构和有界阻塞队列 | 已接入生产者/消费者链路 |
| `server/inference/` | YOLOv8 预处理、TensorRT 推理、后处理、NMS | 已实现预处理、TensorRT 调用路径和 YOLOv8 后处理 |
| `server/visualization/` | 检测框快照输出 | 已实现 JPEG 快照保存 |
| `server/websocket/` | detection JSON 构造和 WebSocket 广播 | 已实现 Boost.Beast WebSocket Server |
| `client/video/` | Qt 客户端 RTSP 解码和 RGB24 帧读取 | 已实现 `RtspFrameReader` |
| `client/protocol/` | detection JSON 结构化解析 | 已实现本地解析 probe |
| `client/overlay/` | bbox 到客户端视口坐标映射 | 已实现 letterbox 映射和裁剪 |
| `client/net/` | 客户端 WebSocket detection 接收 | 已实现后台接收边界 |
| `client/ui/` | Qt Widgets 视频显示和检测框叠加 | 已实现最小 UI probe 和视频线程 |

## 4. 端到端链路怎么通

整体链路可以这样讲：

```text
摄像头 / RTSP 仿真源
  -> RTSP/H.264 视频流
  -> AI Server FFmpeg 拉流解码
  -> BGR24 VideoFrame
  -> 有界队列
  -> YOLOv8 预处理
  -> TensorRT FP16 推理
  -> YOLOv8 后处理 + NMS
  -> detection JSON
  -> WebSocket 广播
  -> Qt Client 接收 detection JSON
  -> Qt Client 同时拉 RTSP 视频
  -> 按 camera_id 和画面尺寸映射检测框
  -> 视频画面叠框显示
```

### 4.1 视频链路

开发阶段使用 MediaMTX + FFmpeg 生成 RTSP 仿真流，模拟 i.MX6ULL 端侧推流。AI Server 通过 FFmpeg 打开 RTSP URL，读取视频流信息，初始化解码器，连续读取 `AVPacket` 并解码成 `AVFrame`。随后通过 `libswscale` 转成 BGR24，封装到项目内部的 `VideoFrame`。

已验证的典型输入是 H.264/yuv420p/1280x720/25fps，转换为 BGR24 后每帧数据大小为：

```text
1280 * 720 * 3 = 2764800 bytes
```

为了避免解码阻塞主流程，服务端通过 `StreamWorker` 在线程中拉流和解码，再把帧送入有界 `BlockingQueue<VideoFrame>`。队列满时丢弃旧帧，保证系统更关注实时性，而不是堆积历史帧。

### 4.2 AI 推理链路

AI Server 将 BGR24 帧预处理成 YOLOv8n 输入格式：

```text
BGR24 VideoFrame
  -> letterbox resize 到 640x640
  -> BGR 转 RGB
  -> HWC 转 CHW
  -> 归一化 float tensor
  -> 1x3x640x640
```

letterbox 过程中会记录 `scale`、`pad_x`、`pad_y`，后处理时用它们把模型输出框从 640x640 输入坐标反变换回原始视频帧坐标。

模型部署流程是：

```text
yolov8n.pt
  -> yolov8n.onnx
  -> yolov8n_fp16.engine
  -> C++ TensorRT Runtime
```

当前已经实现 TensorRT engine 加载、I/O tensor 信息打印、CUDA buffer 分配、CUDA stream、enqueue 推理和输出拷回 CPU。YOLOv8 输出按 `[1,84,8400]` 解析，完成 COCO 80 类解析、置信度过滤、坐标反变换和类别内 NMS。

### 4.3 WebSocket 结果链路

AI Server 将每帧检测结果封装成 WebSocket v1.0 detection 消息，并通过 Boost.Beast WebSocket Server 广播，默认监听：

```text
ws://0.0.0.0:9000
```

detection 消息核心字段如下：

```json
{
  "version": "1.0",
  "type": "detection",
  "camera_id": 1,
  "timestamp": "2026-06-30 10:00:00.125",
  "sequence": 1024,
  "payload": {
    "frame": {
      "width": 1280,
      "height": 720,
      "pts_ms": 1719712800125
    },
    "objects": [
      {
        "track_id": -1,
        "class_id": 0,
        "class_name": "person",
        "confidence": 0.92,
        "bbox": { "x": 120, "y": 80, "w": 60, "h": 150 }
      }
    ]
  }
}
```

Qt 客户端只接收结构化消息，不通过 WebSocket 收视频。客户端解析 detection JSON 后，根据 `frame.width`、`frame.height` 和 `bbox` 做坐标映射。

### 4.4 Qt 显示链路

Qt 客户端同时做两件事：

1. 通过 RTSP 拉取视频，解码为 RGB24，再转换成 `QImage` 给 UI 显示。
2. 通过 WebSocket 接收 detection JSON，解析成结构体，再把检测框叠加到视频显示区域。

由于视频窗口可能不是 16:9，客户端叠框不能简单按窗口宽高拉伸。项目实现了 overlay mapper：先计算视频在控件中的实际显示矩形，保留原始宽高比，再把源帧 bbox 映射到该显示矩形，并裁剪越界框。这样在 1280x720 视频显示到 1024x768 这类 letterbox 视口时，检测框仍能对齐。

UI 线程不能被 RTSP 解码阻塞，所以当前通过 `VideoFrameWorker` 在 `QThread` 中读取 RTSP 帧，再用 Qt queued signal 把 `QImage` 送回主线程绘制。

### 4.5 端侧可靠性与部署链路

端侧不是只执行一条 FFmpeg 命令，而是按下面的进程层级运行：

```text
SysVinit
  -> smart-video-edge-realtime init script
  -> edge_realtime_supervisor
  -> edge_stream_realtime
  -> FFmpeg: OV5640 capture + libx264 encode + RTSP publish
```

本阶段完成了六项可靠性工作：

1. **固定板卡 IP**：板卡原先使用 IPv4LL 自动地址，重启后曾从 `169.254.219.210` 变化为 `169.254.82.33`，导致 SSH 地址和 Windows 防火墙白名单失效。通过 ConnMan 将板卡恢复为固定地址，使部署入口和仅允许板卡访问 TCP 8554 的防火墙规则保持一致。长期部署时可进一步把主机和板卡迁移到独立的私有静态网段。
2. **SysV 开机自启动**：目标 Yocto 镜像没有 systemd，因此实现 `/etc/init.d/smart-video-edge-realtime`，使用 `update-rc.d` 生成 runlevel 2-5 的 `S20` 启动链接和 0/1/6 的 `K20` 停止链接。板卡还同时存在两个 `start-stop-daemon`，脚本显式调用支持 `--status`、`--chdir` 和 PID 文件管理的 `/usr/sbin/start-stop-daemon`，避开功能受限的 BusyBox 版本。重启后服务自动启动并恢复 RTSP 发布。
3. **进程看门狗**：`edge_realtime_supervisor` 持续等待 realtime wrapper；wrapper 异常退出时延时重启，对配置错误退出码 2 停止重试，避免错误配置形成无限拉起循环。实测强制结束 wrapper 后，supervisor 本身保持运行并创建新 wrapper。
4. **FFmpeg 遗留进程回收**：`SIGKILL` 不会执行 shell 的退出清理，wrapper 被强杀后可能遗留 FFmpeg 并继续占用 `/dev/video1`。项目为 FFmpeg 增加独立 PID 文件；新 wrapper 启动时先终止残留 FFmpeg，再回收陈旧 wrapper PID 和摄像头锁。实测 wrapper `1448 -> 1467`、FFmpeg `1459 -> 1492`，摄像头和推流恢复正常。
5. **RTSP 自动恢复**：realtime wrapper 对 FFmpeg 发布失败执行定时重试。实测停止并重启 MediaMTX 后，原有端侧进程自动重新发布 `/live`，不需要人工重启板卡或服务。
6. **Qt 解码链路**：Qt RTSP probe 通过 FFmpeg 拉取 MediaMTX 的 H.264 流并转换为 RGB24。实测连续消费 150 帧 320x240 图像，每帧 `320 * 240 * 3 = 230400` 字节，PTS 持续递增；MediaMTX 恢复后再次连续解码 60 帧。

这部分工作的核心价值是把“手工运行时能够推流”提升为“板卡启动后自动运行、进程或网络异常后能够自行恢复、客户端可以持续解码”的可部署端侧链路。

## 5. 当前效果

目前已经打通和验证的效果包括：

- 工程支持 CMake 构建，三端源码和部署目录分离。
- AI Server 可连接 RTSP 仿真源并连续解码 H.264 视频帧。
- 解码帧可转换为 BGR24，送入有界帧队列。
- YOLOv8n 预处理可输出 `1x3x640x640` tensor，并保留 letterbox 元数据。
- TensorRT FP16 engine 已准备，AI Server 已接入 C++ TensorRT 推理路径。
- YOLOv8 后处理已完成，包括置信度过滤、坐标反变换和 NMS。
- 检测结果可保存为带框 JPEG 快照到 `deploy/ai_server/snapshots/`。
- AI Server 可通过 WebSocket 广播 detection JSON。
- Docker Desktop 环境下已完成 RTSP 仿真源、TensorRT 8 AI Server、宿主机 WebSocket 客户端的端到端验证。
- Qt 客户端已有 WebSocket 接收 probe、RTSP 解码 probe、检测框映射 probe 和最小 UI probe。
- Qt UI 已支持 `--rtsp` 显示真实 RTSP 帧，支持 `--ws` 接收 detection JSON 后实时更新 overlay。
- RTSP 拉帧已移入 Qt 后台线程，避免阻塞 UI 主线程。
- ATK-IMX6U 已完成 OV5640 YUYV 真机采集，2592x1944 抓拍可在板上转换为约 1.5 MB JPEG，整体耗时约 6.13 秒。
- 当前系统镜像无 H.264 硬件编码器；`libx264` 下 640x480@30 fps 无法实时，320x240@15 fps 可达到 `1.02x` 且无复制/丢帧。
- 板卡已向 MediaMTX 连续发布 60 秒 H.264，Qt RTSP probe 完整解码 150 帧 320x240 RGB24，结束后 PID 和摄像头锁自动清理。
- MediaMTX 停止并恢复后，端侧 wrapper 可自动恢复 RTSP publisher，Qt 再次连续解码 60 帧。
- 已完成 SysVinit 服务安装和 `update-rc.d` 注册，板卡重启后服务自动启动并恢复实时推流。
- wrapper 被 `SIGKILL` 后，supervisor 自动重启 wrapper，并终止残留 FFmpeg、回收 PID 文件和摄像头锁。

可以用一句话描述演示效果：

```text
本地 RTSP 源持续推送 H.264 视频，AI Server 拉流解码并运行 YOLOv8 TensorRT 推理，将检测框以 WebSocket JSON 推送给 Qt 客户端；Qt 客户端播放 RTSP 视频，并把检测框按源帧坐标映射到播放窗口上实时叠加显示。
```

## 6. 简历写法参考

以下版本可以直接放入简历，建议保留 4-5 条：

- 设计并实现基于 i.MX6ULL + AI Server + Qt Client 的智能视频监控系统，采用 RTSP/H.264 传输视频、WebSocket/JSON 传输检测和报警结果，实现视频流与结构化结果解耦。
- 基于 V4L2 和 FFmpeg 完成 OV5640 采集与 `libx264` 低延迟推流，在无可用硬件编码器的约束下确定 320x240@15 fps、约 400 kb/s 的实时基线；实现 SysVinit 开机启动、进程看门狗、RTSP 断线重试及 FFmpeg 残留进程/PID/摄像头锁回收。
- 在 AI Server 中基于 FFmpeg 实现 RTSP 拉流、H.264 解码、BGR24 转换和有界帧队列，完成 1280x720/25fps RTSP 仿真流连续解码验证。
- 接入 YOLOv8n TensorRT FP16 推理链路，实现 letterbox 预处理、CUDA 推理调用、YOLOv8 输出解析、坐标反变换和 NMS，并支持检测框快照保存。
- 基于 Boost.Beast 实现 WebSocket detection JSON 广播；在 Qt 客户端实现 detection 协议解析、RTSP 帧显示、检测框坐标映射和 QThread 后台拉流，完成视频播放与检测框叠加链路。

端侧可靠性成果可以单独写成一条：

```text
完成 i.MX6ULL 端侧工程化部署：基于 SysVinit 和 supervisor 实现开机自启动及异常拉起，通过 FFmpeg 子进程 PID 跟踪解决 wrapper 强杀后的摄像头占用问题；验证 MediaMTX 断开恢复、wrapper SIGKILL 恢复以及 Qt 连续解码 150 帧的真机闭环。
```

如果需要更偏“项目成果”的版本：

```text
完成 i.MX6ULL 采集推流、AI Server 解码推理、WebSocket 检测结果发布到 Qt 客户端播放叠框的端到端原型；真机验证 320x240@15 fps H.264 推流、SysVinit 自启动与异常恢复，并完成 Docker TensorRT 和 Qt 解码闭环。
```

## 7. 面试需要重点掌握的问题

### 7.1 架构类

- 为什么 i.MX6ULL 不直接跑 YOLO？
- 为什么视频走 RTSP，而检测结果走 WebSocket？
- 如果多路摄像头接入，AI Server 怎么扩展？
- `camera_id`、timestamp、sequence 分别解决什么问题？
- 为什么部署产物要和源码目录分开？

重点回答：端侧算力有限，RTSP 适合视频流，WebSocket 适合结构化事件；多路扩展时要拆分拉流、解码、推理、后处理和推送线程，并通过队列削峰。

### 7.2 视频与 FFmpeg

- RTSP、RTP、H.264、AVPacket、AVFrame 的关系是什么？
- FFmpeg 解码大致流程是什么？
- 为什么要从 yuv420p 转成 BGR24/RGB24？
- 一帧 1280x720 的 BGR24 为什么是 2764800 字节？
- 网络抖动、断流、延迟积压怎么处理？

重点回答：RTSP 负责会话控制，RTP 承载媒体包，H.264 是编码格式；`AVPacket` 是压缩码流包，`AVFrame` 是解码后的图像帧；BGR24 方便 OpenCV/预处理，RGB24 方便 Qt 显示。

### 7.3 YOLOv8 与 TensorRT

- YOLOv8n 为什么要转 ONNX 再转 TensorRT engine？
- FP16 的收益和风险是什么？
- letterbox 的作用是什么？为什么后处理要反变换坐标？
- YOLOv8 `[1,84,8400]` 输出怎么解析？
- NMS 解决什么问题？置信度阈值和 NMS 阈值如何影响效果？

重点回答：TensorRT engine 针对目标 GPU 优化，FP16 提升吞吐但可能有轻微精度损失；letterbox 保持比例避免形变，后处理必须把模型输入坐标还原到源帧坐标。

### 7.4 并发与实时性

- 为什么要用解码线程和有界队列？
- 队列满了为什么丢旧帧而不是阻塞？
- Qt 为什么要把 RTSP 拉帧放到 `QThread`？
- WebSocket 推送和视频播放不同步时怎么办？

重点回答：监控系统更看重当前画面实时性，旧帧价值低；有界队列可以防止内存无限增长；UI 主线程只负责绘制，阻塞 I/O 放后台线程；检测框可按 `camera_id` 和最近帧策略做近实时叠加。

### 7.5 Qt 客户端

- 检测框为什么不能直接按窗口宽高缩放？
- letterbox 显示时 bbox 怎么映射？
- WebSocket 消息解析失败或字段缺失怎么处理？
- 客户端如何做断线重连和状态显示？
- 报警历史为什么适合放 SQLite？

重点回答：视频显示区域可能有黑边，需要先算真实视频显示矩形，再做坐标映射；协议要能忽略未知字段；SQLite 适合客户端本地轻量化历史记录。

### 7.6 部署与验证

- Docker 在项目里解决了什么问题？
- TensorRT engine 为什么和 TensorRT/CUDA 版本有关？
- 如何验证端到端链路？
- 没有 i.MX6ULL 板卡时如何推进开发？
- 为什么板卡使用 SysVinit 而不是 systemd？
- wrapper 被 `SIGKILL` 后为什么还要单独处理 FFmpeg？
- MediaMTX 断开后端侧如何恢复推流？

重点回答：Docker 固化 TensorRT、CUDA、FFmpeg、OpenCV 等依赖；engine 通常与 TensorRT 版本和 GPU 架构绑定；没有板卡时用 MediaMTX + FFmpeg 仿真 RTSP 源先打通服务器和客户端。目标 Yocto 镜像实际采用 SysVinit，因此按运行环境实现 init 脚本；`SIGKILL` 无法触发 wrapper 的 trap，需要记录 FFmpeg 子进程 PID 并由新 wrapper 回收；RTSP 发布失败由 wrapper 定时重试，看门狗只负责 wrapper 进程级恢复。

## 8. 当前不足和后续优化

项目目前是一个端到端原型，仍有一些需要继续补齐的工程点：

- i.MX6ULL 真机采集、抓拍、60 秒 MediaMTX/Qt 拉流、MediaMTX 断开恢复、SysVinit 自启动和 wrapper 强杀恢复均已验证，但尚待数小时级稳定性与资源占用测试。
- ByteTrack 跟踪、ROI 报警规则和报警状态流转尚未完整实现。
- Qt 客户端还需要完善 WebSocket/RTSP 自动重连、连接状态栏和错误提示。
- 端侧 snapshot/realtime、SysVinit supervisor、异常恢复和开机启动已经完成；后续需把主机与板卡迁移到独立私有静态网段，并补齐三端统一部署流程。
- 多路摄像头下的推理线程池、性能统计、队列策略和 GPU 资源调度还需要进一步设计。
- 检测精度还需要用真实场景数据集和 COCO GT 框做对比验证。
- 报警历史查询、截图同步和本地 SQLite UI 尚未完整落地。

这些不足在面试中不需要回避。更好的说法是：当前项目已经打通端侧真机采集推流、AI 推理、结果推送和客户端解码叠框主链路，并完成端侧自启动与异常恢复；后续重点是跟踪报警、客户端重连、长期稳定性和多路扩展。

## 9. 推荐讲解顺序

面试时可以按下面顺序讲，逻辑会比较清楚：

1. 先讲业务目标：做一个端侧采集、服务器 AI 分析、客户端可视化的监控系统。
2. 讲架构取舍：i.MX6ULL 不跑 AI，视频和检测结果分离传输。
3. 讲主链路：RTSP 输入 -> FFmpeg 解码 -> TensorRT 推理 -> WebSocket 推送 -> Qt 播放叠框。
4. 讲端侧工程化：固定网络、SysVinit、自启动、看门狗、FFmpeg 残留回收和 RTSP 重连。
5. 讲你具体做的模块：服务端解码队列、YOLO/TensorRT、WebSocket 协议、Qt overlay 映射。
6. 讲验证结果：OV5640 抓拍、15 fps 真机推流、wrapper 强杀恢复、Qt 150 帧解码、TensorRT Docker、WebSocket 接收和 Qt UI 叠框。
7. 讲后续优化：跟踪报警、客户端重连、长期稳定性、固定私有网段和多路扩展。
