# Task: Edge i.MX6ULL

## Scope

端侧只负责视频采集、编码、推流和设备守护，不执行 AI 推理。

目标端侧设备为 ATK-IMX6U（i.MX6ULL），摄像头为 OV5640。板卡已可用，当前正在验证真实采集、编码和推流链路。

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

## Current Hardware Status

- Board OS: Linux 4.1.15, ARMv7, approximately 512 MB RAM.
- Capture node: `/dev/video1` (`mx6s-csi`).
- Processing node: `/dev/video0` (`PxP`).
- Capture formats: `RGB565`, `JPEG`, and `YUYV`; 640x480 supports 15/30 fps.
- JPEG caveat: the first 640x480 request produced a 614400-byte raw frame and an empty returned pixel format, so compressed JPEG output is not validated.
- Available tools: `v4l2-ctl`, FFmpeg, and GStreamer 1.0.
- Validated capture: YUYV 640x480, 614400 bytes per frame; FFmpeg 3.0 converts the raw frame to a 640x480x24 BMP.
- Visual result: a well-lit capture after skipping 60 frames has correct layout and color with no tearing or YUYV byte-order issue; the first dark image was caused by the environment.
- Software encoder: board FFmpeg 3.0 is built with `libx264`.
- Encoding result: `libx264` ultrafast/zerolatency at 640x480@30 fps runs at only `0.426x` (about 13 output fps, 221 duplicate frames out of 300) and is not real-time capable.
- Hardware encoder inventory: no `/dev/mxc_vpu` or `/dev/vpu`, and no GStreamer `v4l2h264enc`, `imxvpuenc_h264`, or `vpuenc_h264`; the current image exposes no H.264 hardware encoder path.
- Validated software baseline: YUYV 320x240@15 fps to `libx264` ultrafast/zerolatency, Constrained Baseline, about 400 kb/s, GOP 15, no B-frames; 150 frames ran at 15 fps and `1.02x` with no duplicates or drops.
- Accepted design: high-resolution 2592x1944 JPEG snapshot is the default mode and 320x240@15 fps H.264 is optional; modes must coordinate exclusive access to `/dev/video1`.
- Snapshot implementation: `edge/scripts/capture_snapshot.sh` validates parameters and raw size, converts YUYV with FFmpeg, cleans temporary files, and atomically publishes the JPEG.
- Local validation: shell syntax, CMake packaging, direct dry-run, and deploy-launcher dry-run pass; expected 2592x1944 YUYV size is 10077696 bytes.
- Board validation: one 2592x1944 capture produced a 1523217-byte baseline JPEG in 6.130 seconds; high-resolution capture ran at about 4-7 fps despite the 15 fps request.
- Host inspection: the 2592x1944 frame has no tearing, row corruption, or cropping, but the indoor sample is noisy, slightly blue-purple, and soft; useful 5MP detail still needs a well-lit text-chart and focus test.
- Host link: WSL2 direct Ethernet and SSH verified; current link-local addresses are dynamic and are not deployment defaults.

## Hardware Validation Queue

- Well-lit 1-2 meter printed-text/test-chart capture and lens-focus validation.
- Full deploy-package `start.sh snapshot` validation on the board.
- Optional real-time mode 60-second stability run and RTSP transport integration.
- systemd startup and watchdog integration.
