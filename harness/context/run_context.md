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

已创建配置模板和部署脚本占位。

## Config Templates

| Environment | Source Config | Deploy Config |
| --- | --- | --- |
| i.MX6ULL edge | `configs/edge.yaml` | `deploy/edge_imx6ull/config/edge.yaml` |
| AI server | `configs/server.yaml` | `deploy/ai_server/config/server.yaml` |
| Qt client | `configs/client.yaml` | `deploy/qt_client/config/client.yaml` |

## Runtime Defaults

- Edge RTSP URL: `rtsp://0.0.0.0:8554/live`
- AI server WebSocket port: `9000`
- AI server snapshot dir: `deploy/ai_server/snapshots/`
- Qt client local database: `deploy/qt_client/database/client_alarm.db`

## Simulation Source

Before the i.MX6ULL board is available, use an RTSP simulation source for AI server development:

```text
Simulated RTSP source -> AI server FFmpeg decoder -> Frame queue
```

The simulated source may be a local video file, USB camera, or any RTSP test stream.

## Script Placeholders

- `deploy/edge_imx6ull/scripts/start.sh`
- `deploy/edge_imx6ull/scripts/stop.sh`
- `deploy/ai_server/scripts/start.sh`
- `deploy/ai_server/scripts/stop.sh`
- `deploy/qt_client/scripts/start.sh`
- `deploy/qt_client/scripts/stop.sh`
