# Task: Qt Client

## Scope

Qt 客户端负责 RTSP 视频播放、检测框叠加、报警展示、报警处理和历史查询。

## Read When Needed

- `harness/contracts/websocket_protocol.md`
- `harness/contracts/database_schema.md`
- `harness/context/run_context.md`
- `ARCHITECTURE.md` 中“Qt 客户端架构设计”的相关章节。

## Directories

- Source: `client/`
- Deploy: `deploy/qt_client/`

## Boundaries

- 不执行 YOLO 或 TensorRT 推理。
- 不使用 WebSocket 接收视频帧。
- 不直接修改服务器模型文件。

## Expected Outputs

- 客户端可执行程序放入 `deploy/qt_client/bin/`。
- 客户端配置放入 `deploy/qt_client/config/`。
- 本地 SQLite 数据库放入 `deploy/qt_client/database/`。
- 客户端日志放入 `deploy/qt_client/logs/`。

