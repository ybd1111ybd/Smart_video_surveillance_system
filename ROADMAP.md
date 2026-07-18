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

状态：已完成

目标：

- V4L2 采集。
- H.264 编码。
- RTSP/RTP 推流。
- 端侧看门狗和重连。

已完成：

- ATK-IMX6U 与 WSL2 主机网线直连及 SSH 登录验证。
- 确认 Linux 4.1.15、约 512 MB 内存和板载 V4L2/FFmpeg/GStreamer 工具。
- 确认 `/dev/video1` 为 `mx6s-csi` 采集节点，`/dev/video0` 为 PxP 处理节点。
- 确认 OV5640 支持 `RGB565`、`JPEG`、`YUYV`，640x480 支持 30 fps。
- 完成 YUYV 640x480 单帧采集（614400 字节）并使用板载 FFmpeg 3.0 转换为 640x480 BMP。
- 完成充足环境光下的主机端画面复测：画面和颜色正常，无错行、撕裂或 YUYV 字节序异常。
- 确认板载 FFmpeg 3.0 已启用 `libx264`。
- 完成 640x480@30 fps `libx264` 测试：10 秒视频编码耗时 24.592 秒，仅 `0.426x`，300 帧中重复 221 帧，确认该配置不能实时运行。
- 完成硬件编码器盘点：无 VPU 设备节点，无 GStreamer H.264 硬件编码元件，当前系统镜像只有 `libx264` 软件路径。
- 完成 320x240@15 fps `libx264` 降级测试：150 帧无复制/丢帧，实际 15 fps、`1.02x`、约 417 kb/s，满足实时编码门槛。
- 已确定端侧双模式：2592x1944 高分辨率 JPEG 单帧抓拍为默认模式，320x240@15 fps H.264 为可选实时模式。
- 已实现高分辨率抓拍脚本、CMake 打包、双模式配置、默认 snapshot 启动脚本和 oneshot systemd 服务。
- 已验证 shell 语法、CMake 打包以及两条 snapshot dry-run 路径。
- 已在 ATK-IMX6U 完成 2592x1944 YUYV -> JPEG 实机抓拍：输出约 1.5 MB baseline JPEG，耗时 6.130 秒，高分辨率采集实际约 4-7 fps。
- 已完成 2592x1944 主机画面检查：帧结构完整，无错行、撕裂或裁切；室内样片偏软且噪声较高，有效细节尚待强照明测试卡和对焦复测。
- 已实现 snapshot/realtime 共享摄像头锁，支持 PID/模式记录、并发拒绝和陈旧锁回收。
- 已实现可选 realtime RTSP 发布脚本，接入已验证 320x240@15 fps H.264 基线、PID 生命周期、优雅停止和断线重试。
- 已将 realtime 模式接入 CMake、启停脚本和配置，并完成锁竞争、重试、停止和 dry-run 测试。
- 已完成 60 秒实机 RTSP 闭环：板卡发布 H.264 到 MediaMTX，Qt RTSP probe 连续解码 150 帧 320x240 RGB24，结束后 PID/摄像头锁清理正常。
- 已完成 MediaMTX 停止/重启实机测试：端侧 wrapper 自动恢复 publisher，Qt 恢复后解码 60 帧，`stop.sh` 优雅停止和 PID/锁清理通过。
- 已确认 ATK Yocto 使用 SysVinit 而非 systemd，新增 realtime supervisor 和 `start-stop-daemon` init 脚本，完成异常重启上限、配置错误防循环、TERM 退出和 CMake 打包测试。

完成情况补充：

- 已完成 realtime SysVinit 实机启停、`update-rc.d` 注册和重启自启动验证。
- 已完成 wrapper `SIGKILL` 自动重启、孤立 FFmpeg 终止、陈旧 PID/摄像头锁回收和 RTSP 恢复验证。
- Phase 4 端侧采集、推流与可靠性部署完成，后续长期稳定性和私有静态网段配置归入 Phase 7。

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
- 已实现轻量 ByteTrack 风格两阶段关联边界并生成稳定 `track_id`，合成跨帧轨迹验证通过。
- 已实现最小 ROI 入侵状态机和 alarm JSON 广播，覆盖进入、抑制、漏检宽限、离开与重入。
- detection payload 新增可选帧 sequence，和 WebSocket envelope sequence 分离。

下一步：

- 使用板卡真实 RTSP 在 TensorRT 8 Docker 中验证 detection/alarm JSON。
- 接入完整 Kalman/Hungarian ByteTrack 后端，替换当前轻量关联实现。
- 增加报警持久化、开始/持续/恢复状态和冷却策略。

## Phase 6: Qt 客户端

状态：进行中

目标：

- i.MX6ULL 板载本地摄像头预览，生产路径不回拉自身 RTSP。
- 保留主机 RTSP 视频播放作为开发和回归测试路径。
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
- Qt UI 已实现左右双栏：左侧最新视频，右侧匹配帧与检测框，底部显示连接和缓存状态。
- 已实现 3 秒/90 帧缓存、PTS 优先匹配和分析帧到本地显示帧的坐标映射。
- 已新增 `VideoFrameSource` 抽象和可用的主机 RTSP 实现；板载 V4L2 实现保留为明确接口。
- frame alignment、双栏 offscreen 和 RTSP 打开失败安全退出测试通过。

下一步：

- 确认板载 Qt QPA 显示后端与 ARMv7 交叉编译环境，部署最小双栏窗口。
- 实现 `BoardLocalFrameSource` 和统一 V4L2 采集双分支。
- 增强 WebSocket/视频源自动重连，并在板卡测量帧缓存内存和绘制 FPS。

## Phase 7: 集成、部署和测试

状态：未开始

目标：

- 端侧、服务器和客户端联调。
- 部署脚本。
- 性能测试和稳定性测试。

## Product Track: Behavior Guard

- 唯一产品 profile 为 `behavior_guard`：i.MX6ULL 连续发布已验证的 320x240@15 H.264，AI 服务器每 5 秒从 RTSP 取帧生成图片任务；板卡分时抓拍与持久队列保留为回退。
- 图片 job API、Bearer 认证、幂等、JPEG 持久化和后台 worker 已完成。
- 抽烟/打电话候选边界、时序触发与恢复规则已完成，真实模型适配待用户模型。
- SQLite 行为观测与告警生命周期、REST 查询/确认、WebSocket 通知已完成。
- SQLite 版本 1-3 迁移、旧表归档、设备登记和告警事件历史已完成。
- REST/WebSocket v1 JSON 契约与前端共享解析器、契约探针已完成。
- 浏览器看板的汇总、筛选、详情、证据图、确认处理和实时刷新已完成。
- 浏览器 MediaMTX WebRTC 实时监控、可配置视频地址、证据照片 Canvas 检测框和无后端 demo 预览已完成。
- 浏览器最新抓拍区域和 `analysis_jobs` 分页 API 已完成，可查看普通周期照片、任务状态和模型候选，不与告警记录混用。
- 浏览器抓拍支持单张删除和安全批量清理；告警引用证据与运行中任务受保护，已删除任务的 JPEG 同步回收。
- ADR 0009 连续流取帧已成为默认：640x480@8 软件 H.264 实机因约 3.7 fps 和严重延迟被拒绝，恢复 320x240@15 实时基线；服务端 5 秒取帧及生命周期管理已实现。ADR 0008 分时 1280x720 队列方案继续保留。
- ADR 0010 WiFi生产传输代码已完成：ConnMan provisioning、DHCP自动连接、SysV启动、状态/服务器检查和无板探针通过；待上板验证无线驱动、吞吐、掉线恢复和重启。
- 生产加固待后续：TLS、WebSocket 鉴权、RBAC、数据清理。
