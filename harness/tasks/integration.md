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
OV5640 320x240@15 continuous H.264/RTSP -> MediaMTX
  +-> WebRTC -> browser live monitor
  +-> server sample every 5 seconds -> 320x240 JPEG analysis job
        -> smoking/phone-call model -> temporal rule -> SQLite alarm
        -> REST history + WebSocket event -> browser dashboard

Fallback: time-sliced 1280x720 JPEG -> durable board upload queue -> analysis job
```

## Acceptance Focus

- 默认服务端取帧不能中断板卡 publisher，浏览器和取帧读者必须能并发读取 `/live`。
- 回退分时抓拍在断网时可靠入队，网络恢复后使用原 request ID 补传。
- 模型候选必须经过时序规则，告警开始/确认/恢复可追踪。
- REST 历史、证据图和 WebSocket 实时事件一致。
- 浏览器看板能筛选、查看并确认告警。
- 浏览器“最新抓拍”能分页读取普通 analysis job，通过认证图片接口展示周期 JPEG，并区分未发现违规、处理中、失败和命中行为。
- 浏览器能删除单张抓拍或批量清理已结束任务；正在处理的任务和仍被告警引用的证据必须保留。
- 浏览器能播放 `/live` WebRTC，并把任务 bbox 正确映射到证据 JPEG。
- 模型异常、服务器离线和队列满均有可诊断状态。

## Host Development Status

2026-07-16 已完成无需模型和板卡的主机 MVP：

- 图片任务幂等、JPEG 持久化、后台 worker 和确定性行为 mock。
- 抽烟/打电话多次观测确认、告警持续计数和连续未命中恢复。
- SQLite 观测/告警表、REST 汇总/列表/详情/确认和 WebSocket 生命周期事件。
- 浏览器告警看板、Bearer 令牌、证据图、实时刷新和提示音。
- MediaMTX WebRTC 播放区、可配置视频地址、证据图 Canvas 检测框和无后端 demo 模式。
- 真实板卡 H.264 `/live` 经 MediaMTX WebRTC 到浏览器的播放闭环已完成。
- 最新抓拍列表 API 和浏览器缩略图/原图查看区域已完成，普通无告警照片不再只能通过数据库路径查看。
- 最新抓拍已支持单张删除和安全批量清理，数据库任务、行为观测与 JPEG 同步回收，告警证据引用受保护。
- SQLite 版本迁移、设备登记、告警事件历史、REST/WebSocket v1 JSON 和前端共享契约解析器。
- 端侧持久上传队列、周期调度 wrapper、端边 multipart 兼容和 host dry-run。

## Remaining External Validation

1. **Model**：接入用户模型，确认预处理、类别索引、输出张量、NMS 和阈值，并用抽烟/打电话/正常负样本评估。
2. **Board**：WiFi supervisor、SysV 启动顺序、无人干预重启、RTSP、浏览器视频和服务端取帧恢复已通过；仍需多小时 CPU/存储、丢包和长期运行验收。
3. **Production hardening**：WebSocket token 鉴权已完成；仍需 TLS/反向代理、RBAC 和保留期清理。
