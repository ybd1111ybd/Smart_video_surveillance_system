# Task: Integration

## Scope

联调任务验证 i.MX6ULL、AI 服务器和浏览器看板的端到端链路。

## Read When Needed

- `harness/contracts/websocket_protocol.md`
- `harness/contracts/database_schema.md`
- `harness/context/run_context.md`
- `ARCHITECTURE.md` 中“总体数据流”“测试方案”的相关章节。

## Integration Flow

```text
OV5640 periodic JPEG -> durable upload queue -> analysis job
  -> smoking/phone-call model -> temporal rule -> SQLite alarm
  -> REST history + WebSocket event -> browser dashboard

OV5640 H.264/RTSP -> MediaMTX -> WebRTC -> browser live monitor
```

## Acceptance Focus

- 周期抓拍在断网时可靠入队，网络恢复后使用原 request ID 补传。
- 模型候选必须经过时序规则，告警开始/确认/恢复可追踪。
- REST 历史、证据图和 WebSocket 实时事件一致。
- 浏览器看板能筛选、查看并确认告警。
- 浏览器能播放 `/live` WebRTC，并把任务 bbox 正确映射到证据 JPEG。
- 模型异常、服务器离线和队列满均有可诊断状态。

## Host Development Status

2026-07-16 已完成无需模型和板卡的主机 MVP：

- 图片任务幂等、JPEG 持久化、后台 worker 和确定性行为 mock。
- 抽烟/打电话多次观测确认、告警持续计数和连续未命中恢复。
- SQLite 观测/告警表、REST 汇总/列表/详情/确认和 WebSocket 生命周期事件。
- 浏览器告警看板、Bearer 令牌、证据图、实时刷新和提示音。
- MediaMTX WebRTC 播放区、可配置视频地址、证据图 Canvas 检测框和无后端 demo 模式。
- SQLite 版本迁移、设备登记、告警事件历史、REST/WebSocket v1 JSON 和前端共享契约解析器。
- 端侧持久上传队列、周期调度 wrapper、端边 multipart 兼容和 host dry-run。

## Remaining External Validation

1. **Model**：接入用户模型，确认预处理、类别索引、输出张量、NMS 和阈值，并用抽烟/打电话/正常负样本评估。
2. **Board**：部署 ARM uploader 与调度器，验证真实 JPEG、周期、CPU/存储、断网堆积和恢复补传。
3. **Production hardening**：WebSocket token 鉴权已完成；仍需 TLS/反向代理、RBAC 和保留期清理。
