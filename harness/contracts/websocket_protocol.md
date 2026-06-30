# Contract: WebSocket Protocol

## Purpose

AI 服务器通过 WebSocket 向 Qt 客户端推送检测结果、报警事件和心跳状态。

## Rule

WebSocket 不传输实时视频帧。

## Message Types

- `detection`
- `alarm`
- `heartbeat`

## Required Fields

所有消息必须包含：

```json
{
  "type": "detection",
  "camera_id": 1,
  "timestamp": "2026-06-30 10:00:00.000"
}
```

详细字段在实现 WebSocket 模块时再补充，避免提前锁死协议。

