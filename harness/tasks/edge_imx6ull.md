# Task: Edge i.MX6ULL

## Scope

端侧只负责视频采集、编码、推流和设备守护，不执行 AI 推理。

## Read When Needed

- `ARCHITECTURE.md` 中“边缘端架构设计”和“部署架构”的相关章节。
- `harness/context/build_context.md`
- `harness/context/run_context.md`

## Directories

- Source: `edge/`
- Deploy: `deploy/edge_imx6ull/`

## Boundaries

- 不依赖 CUDA、TensorRT、OpenCV DNN。
- 不保存报警数据库。
- 不通过 WebSocket 发送检测结果。

## Expected Outputs

- 端侧可执行程序放入 `deploy/edge_imx6ull/bin/`。
- 端侧配置放入 `deploy/edge_imx6ull/config/`。
- 启停脚本放入 `deploy/edge_imx6ull/scripts/`。
- systemd 服务放入 `deploy/edge_imx6ull/systemd/`。

