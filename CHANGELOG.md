# Changelog

## 2026-06-30

- Added project `README.md`.
- Adjusted roadmap: Phase 2 is now AI server RTSP simulation ingest and decode; TensorRT is Phase 3; i.MX6ULL edge capture/streaming is deferred to Phase 4 when board access is available.
- Defined WebSocket protocol v1.0 for detection, alarm, heartbeat, camera status, and error messages.
- Added `.gitkeep` placeholders for empty source, model, deploy, and snapshot directories before first push.
- 创建 Phase 1 工程骨架：CMake 顶层、三端 CMake 占位、i.MX6ULL 工具链模板。
- 创建配置模板：`configs/edge.yaml`、`configs/server.yaml`、`configs/client.yaml`。
- 创建部署配置和脚本占位：`deploy/*/config/`、`deploy/*/scripts/`。
- 创建 SQLite 初始 schema：`database/schema.sql`。
- 在 `agent.md` 和 `AGENTS.md` 中加入 Harness 加载确认输出规则。
- 将 `docs/` 重命名为 `harness/`，并同步更新所有 Harness 路径引用。
- 将 `AGENTS.md` 改为英文精简版，控制在 50 行以内。
- 新增兼容入口 `agent.md`，用于默认读取小写 agent 文件的 AI 工具。
- 创建 `AGENTS.md`，定义 AI 渐进式披露工作规则。
- 创建 `PROJECT_STATE.md`，记录项目长期状态。
- 创建 `ROADMAP.md`，记录阶段路线图。
- 创建 Harness 文档目录：`harness/tasks/`、`harness/contracts/`、`harness/context/`、`harness/decisions/`。
