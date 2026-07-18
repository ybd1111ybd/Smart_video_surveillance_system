# AI Agent Harness
This file is the default entry point for AI work in this repository.
Goal: build the project in phases, preserve memory in files, and keep context small.
Use progressive disclosure: read only the files needed for the current task.
Do not load all docs by default.
Start each task by reading only:
1. `AGENTS.md`
2. `PROJECT_STATE.md`
3. `ROADMAP.md`
Then read one task-specific file:
| Task | File |
| --- | --- |
| i.MX6ULL edge | `harness/tasks/edge_imx6ull.md` |
| AI server | `harness/tasks/ai_server.md` |
| Qt client | `harness/tasks/qt_client.md` |
| Deploy/package | `harness/tasks/deploy.md` |
| Integration/test | `harness/tasks/integration.md` |
| WebSocket protocol | `harness/contracts/websocket_protocol.md` |
| Still-image API | `harness/contracts/image_analysis_api.md` |
| Database schema | `harness/contracts/database_schema.md` |
| Build environment | `harness/context/build_context.md` |
| Runtime environment | `harness/context/run_context.md` |
Strict requirement before any project work:
`Harness loaded. Current phase: <phase>. Task domain: <edge/server/client/deploy/integration>.`
This statement must be printed exactly before analysis, edits, builds, tests, or commits.
Read `ARCHITECTURE.md` only when a task file explicitly asks for relevant sections.
Repository files are long-term memory; chat history is not.
After structural, interface, config, or behavior changes, update:
1. `PROJECT_STATE.md`
2. `CHANGELOG.md`
If an interface changes, update `harness/contracts/`.
If deployment changes, update `harness/context/run_context.md` and `harness/tasks/deploy.md`.
If a major technical decision is made, add `harness/decisions/NNNN-title.md`.
Do not skip roadmap phases unless the user explicitly asks.
Keep source modules separate from deploy artifacts.
Source modules live in `edge/`, `server/`, and `client/`.
Deploy artifacts live in `deploy/edge_imx6ull/`, `deploy/ai_server/`, and `deploy/qt_client/`.
Do not send real-time video frames over WebSocket.
Video transport is RTSP/H.264.
Detection, alarm, and heartbeat messages use WebSocket/JSON.
i.MX6ULL continuously publishes H.264 and runs the watchdog; time-sliced capture and durable upload queueing remain fallback paths.
The AI server samples RTSP evidence frames and handles smoking/phone-call inference, temporal rules, alarm storage, APIs, and events.
The production product is the headless `behavior_guard` profile with a browser dashboard.
Qt and host RTSP playback are retained only as historical development/test paths.
