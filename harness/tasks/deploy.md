# Task: Deploy

## Scope

部署任务负责整理端侧、AI 服务器和 Qt 客户端的运行产物、配置、启动脚本和日志目录。

## Read When Needed

- `harness/context/run_context.md`
- `harness/context/build_context.md`
- 对应端的任务文件：`edge_imx6ull.md`、`ai_server.md`、`qt_client.md`。

## Directories

- Edge deploy: `deploy/edge_imx6ull/`
- AI server deploy: `deploy/ai_server/`
- Qt client deploy: `deploy/qt_client/`

## Rule

部署目录只放运行产物、配置、脚本、日志和模型，不放源码实现。

