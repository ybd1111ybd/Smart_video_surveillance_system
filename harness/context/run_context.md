# Context: Runtime

## Runtime Split

系统分三类运行环境：

| 环境 | 目录 |
| --- | --- |
| i.MX6ULL 端侧 | `deploy/edge_imx6ull/` |
| PC AI 服务器 | `deploy/ai_server/` |
| Qt 客户端 | `deploy/qt_client/` |

## Network Rules

- 视频链路使用 RTSP/H.264。
- 检测结果和报警事件使用 WebSocket/JSON。
- WebSocket 不传输实时视频帧。

## Current Status

已创建配置模板和部署脚本占位。AI Server RTSP/TensorRT/WebSocket Docker Desktop
验证已通过，运行命令记录在 `deploy/ai_server/RUNBOOK.md`。

## Config Templates

| Environment | Source Config | Deploy Config |
| --- | --- | --- |
| i.MX6ULL edge | `configs/edge.yaml` | `deploy/edge_imx6ull/config/edge.yaml` |
| AI server | `configs/server.yaml` | `deploy/ai_server/config/server.yaml` |
| Qt client | `configs/client.yaml` | `deploy/qt_client/config/client.yaml` |

## Runtime Defaults

- Edge hardware target: i.MX6ULL with OV5640 camera.
- Edge RTSP URL: `rtsp://0.0.0.0:8554/live`
- AI server WebSocket port: `9000`
- AI server snapshot dir: `deploy/ai_server/snapshots/`
- Qt client local database: `deploy/qt_client/database/client_alarm.db`
- AI server detection snapshots are JPEG files written under `deploy/ai_server/snapshots/` when detections exist.
- AI server WebSocket endpoint: `ws://0.0.0.0:9000`, client test endpoint: `ws://127.0.0.1:9000`.
- Qt client probe launcher: `deploy/qt_client/scripts/start.sh websocket|rtsp|overlay|ui`.

## Simulation Source

Before the i.MX6ULL board is available, use an RTSP simulation source for AI server development:

```text
Simulated RTSP source -> AI server FFmpeg decoder -> Frame queue
```

The simulated source may be a local video file, USB camera, or any RTSP test stream.

For Docker Desktop validation, publish MediaMTX on host port `8554`, let
containerized FFmpeg and AI Server access RTSP through
`rtsp://host.docker.internal:8554/live`, and publish AI Server WebSocket with
`-p 9000:9000`.

## Script Placeholders

- `deploy/edge_imx6ull/scripts/start.sh`
- `deploy/edge_imx6ull/scripts/stop.sh`
- `deploy/ai_server/scripts/start.sh`
- `deploy/ai_server/scripts/stop.sh`
- `deploy/qt_client/scripts/start.sh`
- `deploy/qt_client/scripts/stop.sh`

Current Qt client start modes:

- `deploy/qt_client/scripts/start.sh websocket ws://127.0.0.1:9000 5`
- `deploy/qt_client/scripts/start.sh rtsp rtsp://127.0.0.1:8554/live 30`
- `deploy/qt_client/scripts/start.sh overlay`
- `deploy/qt_client/scripts/start.sh ui`
- `deploy/qt_client/scripts/start.sh ui --rtsp rtsp://127.0.0.1:8554/live`
- `deploy/qt_client/scripts/start.sh ui --rtsp rtsp://127.0.0.1:8554/live --ws ws://127.0.0.1:9000`
- `QT_QPA_PLATFORM=offscreen deploy/qt_client/scripts/start.sh ui --self-test`
