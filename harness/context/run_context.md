# Context: Runtime

## Runtime Split

系统分三类运行环境：

| 环境 | 目录 |
| --- | --- |
| i.MX6ULL 端侧 | `deploy/edge_imx6ull/` |
| PC AI 服务器 | `deploy/ai_server/` |
| Behavior Web 静态资源 | `deploy/ai_server/web/` |

## Network Rules

- 周期 JPEG 使用认证 HTTP multipart 上传。
- 行为结果和告警事件使用 WebSocket/JSON。
- WebSocket 不传输实时视频帧。
- `behavior_guard` 板卡无 Qt，同时提供低分辨率 RTSP 实时流和周期 JPEG 证据上传；浏览器显示实时流与 REST/WebSocket 告警结果。
- `behavior_guard` 浏览器实时画面由板卡 RTSP `/live` 经 MediaMTX 转为 WebRTC，默认播放器地址为 `http://<ai_server_host>:8889/live`；WebSocket 不承载视频。

## Current Status

已创建配置模板和部署脚本占位。AI Server RTSP/TensorRT/WebSocket Docker Desktop
验证已通过，运行命令记录在 `deploy/ai_server/RUNBOOK.md`。

共享图片任务服务已提供独立入口 `deploy/ai_server/bin/image_job_server`，默认开发
监听 `127.0.0.1:8080`，数据库和 JPEG 默认位于 `deploy/ai_server/data/`。设备 token
从 `SVSS_DEVICE_TOKEN` 读取；缺省 token 仅用于本机开发。当前分析 worker 为
`behavior_guard` mock，真实抽烟/打电话模型尚未接入。

`image_job_server` 同时启动 WebSocket 9000 并托管 `deploy/ai_server/web/`。
浏览器使用 sessionStorage 保存开发 Bearer token，通过 REST 加载告警与证据图，
通过 WebSocket 接收结构化刷新通知。生产部署必须增加 HTTPS/WSS、WebSocket 鉴权和 RBAC。
启动入口为 `deploy/ai_server/scripts/start.sh`，读取
`deploy/ai_server/config/behavior-server.env`；示例位于同目录的 `.example` 文件。
服务器启动时自动执行 SQLite schema 版本 1-3 事务迁移。旧双 profile 任务表只重命名
归档，不会并入当前告警查询。正式 JSON API 使用 `version/code/message/data` v1 外壳，
浏览器通过 `api_contract.js` 拒绝不兼容版本。

端侧共享 `edge_image_uploader` 已实现 HTTP multipart、Bearer token、原子磁盘
队列、总任务/字节上限、持久化指数退避和永久失败隔离。主机构建产物只用于探针并
保留在 `build/edge/edge/bin/`；只有 ARM 交叉构建才允许把 uploader 写入
`deploy/edge_imx6ull/bin/`。官方 Poky 4.1.15-2.1.0 SDK 已安装，并已生成 GCC 5.3
ARMv7 hard-float uploader；尚未完成上板运行和断网恢复验证。
`edge_upload_supervisor` 在 uploader 异常退出后重新拉起进程，但对配置错误退出码 2
停止重启；空队列轮询不持续写日志。

ATK-IMX6U 真实板卡已接入：运行 Linux 4.1.15/ARMv7，约 512 MB 内存，
OV5640 CSI 采集节点为 `/dev/video1` (`mx6s-csi`)，并已验证 WSL2 主机到板卡的
直连网络和 SSH 登录。当前 `169.254.0.0/16` 地址由链路本地机制自动生成，
不作为部署默认值。

端侧默认运行模式为 2592x1944 YUYV 单帧抓拍并转 JPEG，通过
`deploy/edge_imx6ull/scripts/start.sh snapshot` 启动。可选实时模式通过
`deploy/edge_imx6ull/scripts/start.sh realtime --rtsp-url <url>` 启动，已验证
软编码基线为 320x240@15 fps、约 400 kb/s。两种模式通过共享锁
互斥访问 `/dev/video1`。
实机 2592x1944 单帧抓拍总耗时约 6.130 秒，高分辨率采集实际约
4-7 fps；配置中 `requested_fps: 15` 是传感器请求值，不是已保证的实际帧率。
实机 realtime 闭环已通过 60 秒验证：板卡向 MediaMTX `/live` 发布 H.264，
Qt RTSP probe 解码 150 帧 320x240 RGB24，运行结束后 PID 和摄像头锁清理正常。
Windows 宿主机需允许板卡地址访问 TCP 8554；当前规则仅限
`169.254.219.210`，链路本地地址变化后必须更新。
MediaMTX 停止/重启测试已确认端侧 realtime wrapper 会自动恢复 publisher；
恢复后 Qt probe 解码 60 帧，`stop.sh` 优雅停止和 PID/摄像头锁清理通过。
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
- `deploy/ai_server/scripts/start.sh`
- `deploy/ai_server/scripts/stop.sh`
- `deploy/qt_client/scripts/start.sh`
- `deploy/qt_client/scripts/stop.sh`

Current edge start modes:

- `deploy/edge_imx6ull/scripts/start.sh snapshot`
- `deploy/edge_imx6ull/scripts/start.sh realtime --rtsp-url rtsp://<server-ip>:8554/live`
- `deploy/edge_imx6ull/scripts/start.sh realtime --rtsp-url rtsp://<server-ip>:8554/live --duration 60`
- `deploy/edge_imx6ull/scripts/start.sh snapshot-enqueue [snapshot options]`
- `deploy/edge_imx6ull/scripts/start.sh upload-drain --endpoint http://<server-ip>:8080/api/v1/analysis/jobs`
- `deploy/edge_imx6ull/scripts/start.sh upload-run --endpoint http://<server-ip>:8080/api/v1/analysis/jobs`
- `deploy/edge_imx6ull/scripts/stop.sh`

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
