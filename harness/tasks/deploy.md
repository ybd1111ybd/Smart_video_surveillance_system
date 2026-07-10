# Task: Deploy

## Scope

部署任务负责整理端侧、AI 服务器和 Qt 客户端的运行产物、配置、启动脚本和日志目录。

## Read When Needed

- `harness/context/run_context.md`
- `harness/context/build_context.md`
- 对应端的任务文件：`edge_imx6ull.md`、`ai_server.md`、`qt_client.md`。

## Directories

- Edge deploy: `deploy/edge_imx6ull/`
- AI server deploy: `deploy/ai_server/`
- Qt client deploy: `deploy/qt_client/`

## Rule

部署目录只放运行产物、配置、脚本、日志和模型，不放源码实现。

## Current Runtime Notes

- AI Server Docker Desktop 验证命令记录在 `deploy/ai_server/RUNBOOK.md`。
- Docker Desktop 下不要依赖 `--network host` 暴露 WebSocket 端口；使用 `-p 9000:9000`。
- 容器访问宿主机 MediaMTX RTSP 源时使用 `rtsp://host.docker.internal:8554/live`。
- 端侧硬件目标为 i.MX6ULL + OV5640。
- 端侧默认部署模式为 oneshot 高分辨率抓拍：`deploy/edge_imx6ull/scripts/start.sh snapshot`。
- `edge_scripts` CMake 目标将 `edge/scripts/capture_snapshot.sh` 打包为 `deploy/edge_imx6ull/bin/edge_capture_snapshot`。
- 端侧抓拍输出位于 `deploy/edge_imx6ull/snapshots/`，运行图片忽略，仅保留 `.gitkeep`。
- 实时 H.264 模式尚未接入部署启动脚本。
- Qt 客户端部署启动脚本当前支持 probe 模式：`websocket`、`rtsp`、`overlay`、`ui`。
- Qt UI 连接本机仿真 RTSP 源时使用：`deploy/qt_client/scripts/start.sh ui --rtsp rtsp://127.0.0.1:8554/live`。
- Qt UI 同时连接 RTSP 和 AI Server WebSocket 时使用：`deploy/qt_client/scripts/start.sh ui --rtsp rtsp://127.0.0.1:8554/live --ws ws://127.0.0.1:9000`。
