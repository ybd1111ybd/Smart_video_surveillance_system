# Context: Runtime

## Runtime Split

系统分三类运行环境：

| 环境 | 目录 |
| --- | --- |
| i.MX6ULL 端侧 | `deploy/edge_imx6ull/` |
| PC AI 服务器 | `deploy/ai_server/` |
| Behavior Web 静态资源 | `deploy/ai_server/web/` |

## Network Rules

- Production board transport is WiFi. The board publishes to the Windows WLAN IPv4 address exposing MediaMTX TCP 8554; it must not target a WSL-only address. Direct Ethernet IPv4LL remains the provisioning/recovery path.
- Board WiFi credentials live only in root-owned `/opt/smart_video/edge/config/edge-wifi.env`; ConnMan provisioning uses DHCP and AutoConnect. Prefer a router DHCP reservation for stable board addressing.
- The board USB_HOST2 adapter uses the vendor RTL8188EU driver. `wlan0` must be raised before ConnMan restarts, otherwise ConnMan exposes only Ethernet and `connmanctl enable wifi` fails because no WiFi technology exists.
- During Ethernet bootstrap, ConnMan can leave a provisioned WiFi idle because wired service is already online, and target service enumeration can lag behind a ConnMan restart. The WiFi manager retries scanning/service discovery and explicitly connects the configured SSID before waiting for DHCP; the first validated wireless lease was `10.132.143.105/24`.
- WiFi recovery is now validated through ICMP and SSH. Do not restart ConnMan from the only WiFi-carried management session; retain Ethernet `169.254.219.210` or serial access during provisioning and recovery tests.
- Installing `/etc/init.d/smart-video-edge-wifi` is insufficient: deployment must verify `update-rc.d` created `S18` links in runlevels 2-5 before reboot. The first reboot started `S20` realtime without WiFi until this registration was repaired.
- `smart-video-edge-wifi` now manages a persistent `edge_wifi_supervisor`. It retries when `wlan0` has no IPv4 address, keeps the link intact when only the Windows host check fails, and treats repeated `start` calls as idempotent so WiFi-carried orchestration does not restart ConnMan.
- A healthy board WLAN does not guarantee RTSP reachability: Windows/WSL once moved from the board hotspot subnet to `192.168.0.0/24` while `EDGE_RTSP_URL` still targeted `10.132.143.222`. Always verify both endpoints share a routable network and prefer fixed router DHCP reservations over a roaming phone hotspot.
- 默认周期证据由 AI 服务器从 RTSP 解码 JPEG 后提交本机认证 HTTP API；板卡 multipart 上传是 ADR 0008 回退路径。
- 行为结果和告警事件使用 WebSocket/JSON。
- WebSocket 不传输实时视频帧。
- `behavior_guard` 板卡无 Qt，默认连续发布已验证的 320x240@15 RTSP；浏览器经 WebRTC 播放，AI 服务器每 5 秒从同一路径取帧形成证据任务。
- `behavior_guard` 浏览器实时画面由板卡 RTSP `/live` 经 MediaMTX 转为 WebRTC，默认播放器地址为 `http://<ai_server_host>:8889/live`；WebSocket 不承载视频。
- Docker Desktop 本机浏览器联调时，MediaMTX 发布 `8554/tcp`、`8889/tcp` 和 `8189/udp`，并设置 `MTX_WEBRTCADDITIONALHOSTS=127.0.0.1` 生成可达的本机 ICE candidate。
- 联调总入口为 `deploy/system.sh start|stop|restart|status`；默认通过 SSH 管理 `169.254.219.210:/tmp/smart_video_edge`，需要其他地址时复制 `deploy/system.env.example` 为被 Git 忽略的 `deploy/system.env`。默认启动 realtime/uploader、停止 capture 并启用服务器 sampler；`SVSS_BOARD_TIMESLICE_ENABLED=1` 才切换为 realtime/uploader/capture 分时栈并强制关闭 sampler。缺少服务时回退为临时 realtime-only。

## Current Status

已创建配置模板和部署脚本占位。AI Server RTSP/TensorRT/WebSocket Docker Desktop
验证已通过，运行命令记录在 `deploy/ai_server/RUNBOOK.md`。

共享图片任务服务已提供独立入口 `deploy/ai_server/bin/image_job_server`，默认开发
监听 `127.0.0.1:8080`，数据库和 JPEG 默认位于 `deploy/ai_server/data/`。设备 token
从 `SVSS_DEVICE_TOKEN` 读取；缺省 token 仅用于本机开发。当前分析 worker 为
`behavior_guard` mock，真实抽烟/打电话模型尚未接入。

`image_job_server` 同时启动 WebSocket 9000 并托管 `deploy/ai_server/web/`。
浏览器使用 sessionStorage 保存开发 Bearer token，通过 REST 加载告警与证据图，
通过带 token 的 WebSocket 接收结构化刷新通知。生产部署仍必须增加 HTTPS/WSS 和 RBAC。
启动入口为 `deploy/ai_server/scripts/start.sh`，读取
`deploy/ai_server/config/behavior-server.env`；示例位于同目录的 `.example` 文件。
服务器启动时自动执行 SQLite schema 版本 1-3 事务迁移。旧双 profile 任务表只重命名
归档，不会并入当前告警查询。正式 JSON API 使用 `version/code/message/data` v1 外壳，
浏览器通过 `api_contract.js` 拒绝不兼容版本。

端侧共享 `edge_image_uploader` 已实现 HTTP multipart、Bearer token、原子磁盘
队列、总任务/字节上限、持久化指数退避和永久失败隔离。主机构建产物只用于探针并
保留在 `build/edge/edge/bin/`；只有 ARM 交叉构建才允许把 uploader 写入
`deploy/edge_imx6ull/bin/`。官方 Poky 4.1.15-2.1.0 SDK 已安装，并已生成 GCC 5.3
ARMv7 hard-float uploader；已完成板卡运行、1280x720 JPEG 入队和单任务断网恢复上传验证。
`edge_upload_supervisor` 在 uploader 异常退出后重新拉起进程，但对配置错误退出码 2
停止重启；空队列轮询不持续写日志。

ATK-IMX6U 真实板卡已接入：运行 Linux 4.1.15/ARMv7，约 512 MB 内存，
OV5640 CSI 采集节点为 `/dev/video1` (`mx6s-csi`)，并已验证 WSL2 主机到板卡的
直连网络和 SSH 登录。当前 `169.254.0.0/16` 地址由链路本地机制自动生成，
不作为部署默认值。

端侧手工抓拍模式支持最高已验证的 2592x1944 YUYV 单帧转 JPEG，通过
`deploy/edge_imx6ull/scripts/start.sh snapshot` 启动。生产默认按 ADR 0009 由
`realtime` 唯一占用 `/dev/video1`，按已验证的 320x240@15、约 400 kb/s 连续发布。
640x480@8 软件 H.264 实机只交付约 3.7 fps 且出现严重累积延迟，已从默认配置撤回。
AI 服务器 `rtsp_frame_sampler` 默认每 5 秒取一帧并
提交本机 analysis job API，不停止 publisher。ADR 0008 的 1280x720 分时抓拍、
认证上传和离线队列继续保留，但必须关闭服务端 sampler 后才可启用。
实机 2592x1944 单帧抓拍总耗时约 6.130 秒，高分辨率采集实际约
4-7 fps；配置中 `requested_fps: 15` 是传感器请求值，不是已保证的实际帧率。
实机 realtime 闭环已通过 60 秒验证：板卡向 MediaMTX `/live` 发布 H.264，
Qt RTSP probe 解码 150 帧 320x240 RGB24，运行结束后 PID 和摄像头锁清理正常。
Windows 宿主机需允许板卡地址访问 TCP 8554；当前规则仅限
`169.254.219.210`，链路本地地址变化后必须更新。
MediaMTX 停止/重启测试已确认端侧 realtime wrapper 会自动恢复 publisher；
恢复后 Qt probe 解码 60 帧，`stop.sh` 优雅停止和 PID/摄像头锁清理通过。
真实板卡 `/live` 现已进一步通过 Docker MediaMTX WebRTC 在生产浏览器看板播放成功；
本机联调使用 `MTX_WEBRTCADDITIONALHOSTS=127.0.0.1` 和 8189/UDP 端口映射。
ATK Yocto 镜像使用 SysVinit，默认 runlevel 5，提供 `start-stop-daemon` 和
`update-rc.d`，不提供 systemd。主服务入口为
`deploy/edge_imx6ull/init.d/smart-video-edge-realtime`，运行
`edge_realtime_supervisor` 作为进程级看门狗，并从
`/opt/smart_video/edge/config/edge-realtime.env` 读取 RTSP 环境。systemd 单元仅作为
其他目标镜像的可选模板。

该镜像同时存在功能受限的 `/sbin/start-stop-daemon` 和支持 `--status`、
`--chdir`、PID 文件生命周期选项的 `/usr/sbin/start-stop-daemon`。SysV 服务脚本必须
显式调用后者，不能依赖 `PATH` 解析。

SysV 实机部署已完成：`update-rc.d` 已创建 runlevel 2-5 的启动链接和 0/1/6 的
停止链接，板卡重启后服务可自动启动并恢复 RTSP 发布。wrapper `SIGKILL` 测试确认
supervisor 会拉起新 wrapper，新 wrapper 会终止孤立 FFmpeg 并回收陈旧 PID 文件与
摄像头锁。

历史 Qt/RTSP 代码仅用于回归，不属于 `behavior_guard` 生产运行路径。

## Config Templates

| Environment | Source Config | Deploy Config |
| --- | --- | --- |
| i.MX6ULL edge | `configs/edge.yaml` | `deploy/edge_imx6ull/config/edge.yaml` |
| AI server | `configs/server.yaml` | `deploy/ai_server/config/server.yaml` |
| Qt client | `configs/client.yaml` | `deploy/qt_client/config/client.yaml` |

## Runtime Defaults

- Edge hardware target: i.MX6ULL with OV5640 camera.
- Edge behavior capture interval: `5` seconds by default.
- Edge RTSP publish path: `/live`; browser MediaMTX WebRTC player port: `8889`.
- AI server WebSocket port: `9000`
- AI server image job HTTP port: `8080` (development default)
- AI server image job data: `deploy/ai_server/data/`
- AI server snapshot dir: `deploy/ai_server/snapshots/`
- Browser dashboard: `http://<ai_server_host>:8080/`
- AI server detection snapshots are JPEG files written under `deploy/ai_server/snapshots/` when detections exist.
- AI server WebSocket endpoint: `ws://0.0.0.0:9000`, client test endpoint: `ws://127.0.0.1:9000`.
- Edge scheduler: `deploy/edge_imx6ull/bin/edge_behavior_capture_scheduler`.
- Default edge strategy: continuous 320x240@15 H.264; server samples one RTSP
  frame every 5 seconds.
- Fallback scheduler: pause RTSP, capture/enqueue one 1280x720 JPEG, then
  restore the previous realtime state.

## Simulation Source

Keep an RTSP simulation source for host-only AI server development and regression testing when the i.MX6ULL board is not part of the test run:

```text
Simulated RTSP source -> AI server FFmpeg decoder -> Frame queue
```

The simulated source may be a local video file, USB camera, or any RTSP test stream.

For Docker Desktop validation, publish MediaMTX on host port `8554`, let
containerized FFmpeg and AI Server access RTSP through
`rtsp://host.docker.internal:8554/live`, and publish AI Server WebSocket with
`-p 9000:9000`.

## Runtime Scripts

- `deploy/edge_imx6ull/scripts/start.sh`
- `deploy/edge_imx6ull/scripts/stop.sh`
- `deploy/edge_imx6ull/bin/edge_wifi_manager`
- `deploy/edge_imx6ull/init.d/smart-video-edge-wifi`
- `deploy/ai_server/scripts/start.sh`
- `deploy/ai_server/scripts/stop.sh`
- `deploy/qt_client/scripts/start.sh`
- `deploy/qt_client/scripts/stop.sh`

Current edge start modes:

- `deploy/edge_imx6ull/scripts/start.sh snapshot`
- `deploy/edge_imx6ull/scripts/start.sh realtime --rtsp-url rtsp://<server-ip>:8554/live`
- `deploy/edge_imx6ull/scripts/start.sh realtime --rtsp-url rtsp://<server-ip>:8554/live --duration 60`
- `deploy/edge_imx6ull/scripts/start.sh snapshot-enqueue [snapshot options]`
- `deploy/edge_imx6ull/scripts/start.sh capture-scheduler --once --interval 30`
- `deploy/edge_imx6ull/scripts/start.sh upload-drain --endpoint http://<server-ip>:8080/api/v1/analysis/jobs`
- `deploy/edge_imx6ull/scripts/start.sh upload-run --endpoint http://<server-ip>:8080/api/v1/analysis/jobs`
- `deploy/edge_imx6ull/scripts/stop.sh`
- `deploy/ai_server/bin/rtsp_frame_sampler` (managed by AI server start/stop)

Current Qt client start modes:

- `deploy/qt_client/scripts/start.sh websocket ws://127.0.0.1:9000 5`
- `deploy/qt_client/scripts/start.sh rtsp rtsp://127.0.0.1:8554/live 30`
- `deploy/qt_client/scripts/start.sh overlay`
- `deploy/qt_client/scripts/start.sh ui`
- `deploy/qt_client/scripts/start.sh ui --rtsp rtsp://127.0.0.1:8554/live`
- `deploy/qt_client/scripts/start.sh ui --rtsp rtsp://127.0.0.1:8554/live --ws ws://127.0.0.1:9000`
- `QT_QPA_PLATFORM=offscreen deploy/qt_client/scripts/start.sh ui --self-test`

These host commands are regression paths. Board production deployment must
wait for `BoardLocalFrameSource` and the unified V4L2 capture owner; Qt and
FFmpeg must not open `/dev/video1` independently.
