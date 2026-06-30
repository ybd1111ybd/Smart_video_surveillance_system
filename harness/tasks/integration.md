# Task: Integration

## Scope

联调任务验证端侧、AI 服务器和 Qt 客户端的端到端链路。

## Read When Needed

- `harness/contracts/websocket_protocol.md`
- `harness/contracts/database_schema.md`
- `harness/context/run_context.md`
- `ARCHITECTURE.md` 中“总体数据流”“测试方案”的相关章节。

## Integration Flow

```text
i.MX6ULL RTSP Stream
  -> AI Server Decode + Inference + Alarm
  -> WebSocket Result Push
  -> Qt RTSP Playback + Overlay + Alarm UI
```

## Acceptance Focus

- RTSP 视频链路稳定。
- WebSocket 检测结果能按 `camera_id` 对齐。
- 报警事件能保存并展示。
- 异常断流和重连行为可控。

