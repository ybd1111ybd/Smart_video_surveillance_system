# ADR 0001: Progressive AI Harness

## Status

Accepted

## Context

项目会长期分阶段构建，如果 AI 每次读取全部架构文档和所有任务文件，会浪费上下文并增加遗忘和误改风险。

## Decision

使用 `AGENTS.md` 作为默认入口，采用渐进式披露：

1. 默认只读 `AGENTS.md`、`PROJECT_STATE.md`、`ROADMAP.md`。
2. 根据任务类型读取一个对应 `harness/tasks/*.md`。
3. 只有任务文件明确要求时才读取 `ARCHITECTURE.md` 的相关章节。
4. 完成任务后更新 `PROJECT_STATE.md` 和 `CHANGELOG.md`。

## Consequences

- AI 可以在新会话中恢复项目状态。
- 上下文占用更低。
- 任务边界更清楚。
- 需要持续维护状态文件和任务文件。

