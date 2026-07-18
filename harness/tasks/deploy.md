# Task: Deploy

## Scope

部署任务负责整理 `behavior_guard` 端侧、AI 服务器和浏览器看板的运行产物、配置、启动脚本和日志目录。

## Read When Needed

- `harness/context/run_context.md`
- `harness/context/build_context.md`
- 对应端的任务文件：`edge_imx6ull.md`、`ai_server.md`、`qt_client.md`。

## Directories

- Edge deploy: `deploy/edge_imx6ull/`
- AI server deploy: `deploy/ai_server/`
- Browser dashboard build output: `deploy/ai_server/web/`

## Rule

部署目录只放运行产物、配置、脚本、日志和模型，不放源码实现。

## Current Runtime Notes

- ADR 0006 defines one production profile: headless `behavior_guard`; ADR 0009 makes continuous validated 320x240@15 RTSP plus AI-server evidence sampling the default. VGA software H.264 was rejected after live latency testing.
- Device tokens, user models, runtime images, and databases must remain outside Git.
- `image_job_server`、SQLite 数据库和上传 JPEG 已落入 AI Server 部署边界；运行数据位于 `deploy/ai_server/data/` 并由 Git 忽略。
- 图片任务服务默认开发端口为 8080，部署时必须设置 `SVSS_DEVICE_TOKEN`；公网部署还必须配置 HTTPS/WSS 终止。
- 端侧 uploader 主机构建输出位于 `build/edge/edge/bin/`，避免 x86 文件污染 ARM 部署包；仅交叉编译时输出 `deploy/edge_imx6ull/bin/edge_image_uploader`。
- uploader 从 root-owned `edge-upload.env` 读取 token 和端点，通过独立 `smart-video-edge-uploader` SysV 服务持续清空离线队列；官方 Poky SDK ARM 构建已完成，实机恢复测试待完成。
- `rtsp_frame_sampler` 已打包到 AI Server，由 `scripts/start.sh`/`stop.sh` 管理 PID 和日志，默认每 5 秒从 `/live` 取一张 320x240 JPEG 提交本机任务 API。
- `edge_behavior_capture_scheduler` 继续按 ADR 0008 打包为回退；启用时必须设置 `SVSS_STREAM_SAMPLER_ENABLED=0`，避免重复证据任务。
- `image_job_server` 同时托管 `deploy/ai_server/web/`，HTTP 8080 提供 REST/静态资源，WebSocket 9000 提供结构化实时事件。
- MediaMTX 需同时发布 RTSP 8554 和 WebRTC HTTP 8889；远程浏览器还需配置 ICE UDP 8189 及可达地址。
- `deploy/system.sh` 统一提供 `start|stop|restart|status`；默认 `SVSS_BOARD_TIMESLICE_ENABLED=0`，启动 realtime/uploader 并明确停止 capture，证据由服务端 sampler 产生。设为 1 可恢复分时回退。
- WiFi部署包含 `edge_wifi_manager`、`edge-wifi.env.example` 和 `smart-video-edge-wifi`；统一启动在 realtime 前启动 WiFi，统一停止默认保留 ConnMan 无线连接，避免远程维护链路被主动切断。
- `edge_wifi_manager` 在重启 ConnMan 前显式拉起 `wlan0`，兼容板载 RTL8188EU 只有接口 UP 后才注册 WiFi technology 的行为。
- 有线部署链路保持在线时，管理器会在限定时间内循环扫描、等待目标 service 出现并显式连接，避免 ConnMan 因 Ethernet 已在线而跳过无线 AutoConnect，或因重启后的枚举延迟错过连接。
- WiFi 安装验收必须同时检查 `/etc/init.d/smart-video-edge-wifi` 和 runlevel 2-5 的 `S18` 链接；首次重启曾因只安装脚本、未注册 `update-rc.d` 而让 `S20` realtime 在无 WiFi 条件下启动。
- WiFi 部署还必须安装 `edge_wifi_supervisor`；SysV 服务常驻管理该 supervisor，重复 start 不重置已连接链路，掉线后持续调用 manager 恢复。日志为 `/opt/smart_video/edge/logs/edge-wifi-supervisor.log`。
- AI Server `scripts/start.sh`/`stop.sh` 已实现 PID 管理、环境文件、日志、数据库、图片目录和静态资源参数；不再是占位脚本。
- 端侧提供 `smart-video-edge-capture` SysV 模板，与 uploader 服务分离管理周期抓拍和队列补传；建议启动顺序为 realtime 20、uploader 21、capture 22。
- AI Server 无需单独手工执行建表命令：启动时应用 SQLite 版本 1-3；`database/migrations/` 保留可审计 SQL，旧双 profile 表安全归档。

- AI Server Docker Desktop 验证命令记录在 `deploy/ai_server/RUNBOOK.md`。
- Docker Desktop 下不要依赖 `--network host` 暴露 WebSocket 端口；使用 `-p 9000:9000`。
- 容器访问宿主机 MediaMTX RTSP 源时使用 `rtsp://host.docker.internal:8554/live`。
- 端侧硬件目标为 i.MX6ULL + OV5640。
- 端侧默认部署模式为 oneshot 高分辨率抓拍：`deploy/edge_imx6ull/scripts/start.sh snapshot`。
- `edge_scripts` CMake 目标将 `edge/scripts/capture_snapshot.sh` 打包为 `deploy/edge_imx6ull/bin/edge_capture_snapshot`。
- `edge_scripts` 同时打包 `edge_stream_realtime` 和共享 `camera_lock.sh`。
- 端侧抓拍输出位于 `deploy/edge_imx6ull/snapshots/`，运行图片忽略，仅保留 `.gitkeep`。
- 实时 H.264 模式通过 `start.sh realtime --rtsp-url <url>` 前台运行，`stop.sh` 使用 PID 文件优雅停止。
- snapshot/realtime 共享摄像头锁；实时模式没有 RTSP URL 默认值，部署时必须显式配置上级 MediaMTX/RTSP 服务器。
- 端侧实机部署、MediaMTX 发布和 Qt RTSP probe 流程记录在 `deploy/edge_imx6ull/RUNBOOK.md`。
- Windows Docker Desktop 发布 TCP 8554 后，还需配置仅允许板卡地址的入站防火墙规则；当前 60 秒 MediaMTX/Qt probe 实机闭环已通过。
- ATK Yocto 镜像使用 SysVinit，不含 systemd；主部署入口是 `/etc/init.d/smart-video-edge-realtime`，通过 `start-stop-daemon` 管理 `edge_realtime_supervisor`。
- `edge_realtime_supervisor` 监控 realtime wrapper 异常退出，对配置错误退出码 2 不重启；`update-rc.d` runlevel 注册、重启自启动和 wrapper 强杀恢复均已通过实机验证。
- realtime wrapper 记录 FFmpeg 子进程 PID，异常重启时终止孤立 FFmpeg，并回收陈旧 wrapper PID 和摄像头锁。
- systemd 单元仅保留为其他 Embedded Linux 镜像的可选模板，不安装到当前 ATK 板卡。
- Qt 客户端部署启动脚本当前支持 probe 模式：`websocket`、`rtsp`、`overlay`、`alignment`、`ui`。
- Qt/RTSP probe 仅保留为历史开发回归，不属于 `behavior_guard` 生产部署。
- Qt UI 连接本机仿真 RTSP 源时使用：`deploy/qt_client/scripts/start.sh ui --rtsp rtsp://127.0.0.1:8554/live`。
- Qt UI 同时连接 RTSP 和 AI Server WebSocket 时使用：`deploy/qt_client/scripts/start.sh ui --rtsp rtsp://127.0.0.1:8554/live --ws ws://127.0.0.1:9000`。
- 主机 `ui` 模式已改为左右双栏并带 3 秒/90 帧匹配缓存；该模式继续使用 `HostRtspFrameSource`。
- `BoardLocalFrameSource` 当前只是编译通过的目标接口，尚未形成 ARMv7 部署产物；上板前需确认 Qt QPA/Framebuffer 并实现统一 V4L2 capture owner。
