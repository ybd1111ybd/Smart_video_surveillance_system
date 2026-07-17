# Task: AI Server

## Scope

AI 服务器负责 `behavior_guard` 图片接入、抽烟/打电话模型适配、时序确认、告警持久化、HTTP API、WebSocket 事件和浏览器后台。

当前 i.MX6ULL 板卡暂不可用时，AI 服务器开发优先使用本地视频文件、USB 摄像头或 RTSP 测试源模拟端侧视频流。

## Read When Needed

- `harness/contracts/websocket_protocol.md`
- `harness/contracts/database_schema.md`
- `harness/context/build_context.md`
- `harness/context/run_context.md`
- `ARCHITECTURE.md` 中“AI 推理服务器架构设计”“TensorRT 推理设计”“架构优化方案”的相关章节。

## Directories

- Source: `server/`
- Deploy: `deploy/ai_server/`

## Boundaries

- 不负责 Qt UI 展示。
- 不把实时视频帧通过 WebSocket 发送给客户端。
- 模型部署文件放入 `deploy/ai_server/models/`。
- 设备令牌、运行数据库、上传图片和用户模型不得提交 Git。
- 单帧候选必须经过多次周期观测的时序规则后才能升级为行为告警。

## Expected Outputs

- 服务器可执行程序放入 `deploy/ai_server/bin/`。
- 服务器配置放入 `deploy/ai_server/config/`。
- ONNX 和 TensorRT Engine 放入 `deploy/ai_server/models/`。
- 运行日志放入 `deploy/ai_server/logs/`。
- 报警截图放入 `deploy/ai_server/snapshots/`。

## Current Priority

Phase 2 优先实现：

### Phase 2A: RTSP simulation source

- 使用本地视频文件、USB 摄像头或第三方 RTSP 测试流模拟 i.MX6ULL。
- 默认目标 URL：`rtsp://127.0.0.1:8554/live`。
- 仿真工具可以使用 MediaMTX、FFmpeg 或其他 RTSP server。

### Phase 2B: Server module skeleton

- `server/common/`: shared frame types and queues.
- `server/config/`: server configuration structs and parser boundary.
- `server/stream/`: RTSP source description and stream manager boundary.
- `server/decoder/`: FFmpeg decoder boundary.
- `server/app/`: AI server executable entry.

Status: done.

### Phase 2C: FFmpeg open stream

- 打开 RTSP URL。
- 读取 AVPacket。
- 识别视频流。
- 处理断流和打开失败。

Status: done. RTSP URL opening, stream discovery, codec context initialization, packet reading, and frame metadata decoding are implemented.

### Phase 2D: Decode frame

- H.264 软件解码到视频帧。
- 输出帧宽、高、时间戳和像素格式。
- 后续再转换到 OpenCV Mat 或统一 Frame Buffer。

Status: done. AVFrame metadata output is implemented, 30-frame RTSP decode validation passed locally, and BGR24 `VideoFrame::data` byte-size validation passed.

### Phase 2E: Frame queue

- 解码线程写入有界队列。
- 队列满时丢弃旧帧。
- 后续推理线程从队列读取最新帧。

Status: done. `StreamWorker` decode thread and bounded `BlockingQueue<VideoFrame>` are implemented, build successfully, and passed local 30-frame RTSP producer/consumer validation.

### Phase 2F: YOLO input preprocessing boundary

- Convert BGR24 `VideoFrame` to `1x3x640x640` RGB/CHW/normalized float tensor.
- Preserve letterbox scale and padding metadata for output box remapping.
- Keep this module independent from TensorRT so it can be tested before engine loading.

Status: done. CPU preprocessing boundary is implemented, builds successfully, and passed local RTSP validation with `1x3x640x640`, `1228800` elements, `scale=0.5`, `pad_x=0`, and `pad_y=140`.

## Phase 3: TensorRT inference

### Phase 3A: Model artifact layout

- PyTorch weights: `deploy/ai_server/models/pytorch/`.
- ONNX files: `deploy/ai_server/models/onnx/`.
- TensorRT engines: `deploy/ai_server/models/engine/`.
- Model artifacts are deployment files and must not be committed to Git.

Status: done. `yolov8n.pt`, `yolov8n.onnx`, and `yolov8n_fp16.engine` are available under the AI server deploy model directories. Model artifacts are ignored by Git.

### Phase 3B: TensorRT detector interface

- Load `deploy/ai_server/models/engine/yolov8n_fp16.engine`.
- Create TensorRT runtime, engine, execution context, input/output buffers.
- Accept `TensorInput` from the preprocessing module.
- Return `std::vector<Detection>` for downstream tracking, alarms, and WebSocket output.

Status: in progress. Detector interface and main-flow integration are implemented. Default build checks engine file availability without TensorRT runtime. `ENABLE_TENSORRT=ON` discovers CUDA runtime headers/libs and builds on host. Runtime validation previously passed by running `ai_server` in Docker with engine load, one RTSP frame, preprocessing, and detector interface call. TensorRT I/O metadata logging, CUDA input/output buffers, CUDA stream, enqueue, output copy, YOLOv8 `[1,84,8400]` postprocessing, COCO class mapping, confidence filtering, letterbox coordinate remapping, class-wise NMS, threshold configuration, and detection snapshot output are implemented. Docker runtime validation with COCO images and stricter thresholds is next.

### Phase 3C: Real video validation

- Use MOT17 pedestrian video to validate that YOLOv8n COCO `person` detections are produced from real frames.
- Use `deploy/ai_server/scripts/prepare_mot17_clip.sh` to convert an extracted MOT17 sequence into a short MP4 outside committed artifacts.
- Push the generated MP4 through the existing MediaMTX/FFmpeg RTSP simulation path.

Status: planned. The MOT17 clip preparation script and runbook commands are available; the large MOT17 dataset and generated MP4 remain local runtime artifacts and must not be committed.

## Shared Still-Image Job Foundation

- `image_job_server` provides authenticated multipart JPEG creation, job query,
  and protected source-image retrieval endpoints.
- SQLite `analysis_jobs` persists state and enforces idempotency with the unique
  `(device_id, request_id)` key.
- A bounded single worker emits deterministic `behavior_guard` mock candidates
  until the user-supplied model adapter is connected.
- Repository and HTTP handler probes cover authentication, real JPEG decoding,
  idempotent retry, asynchronous completion, query, and image retrieval.

Status: host MVP implemented, including temporal rules, SQLite alarm lifecycle,
REST queries/acknowledgement, WebSocket notifications, and the browser dashboard.
Formal migrations, startup recovery, production authentication, and the real
smoking/phone-call model adapter remain pending.

## Phase 5: Tracking, alarm, and WebSocket

### Phase 5A: Detection result message

- Build WebSocket v1.0 detection JSON from `VideoFrame` and `std::vector<Detection>`.
- Include camera ID, timestamp, sequence, frame metadata, class, confidence, track ID, and source-frame bbox.
- Keep real-time video out of WebSocket.

Status: in progress. `DetectionPublisher` builds protocol-compatible detection JSON and is wired into the AI Server main flow. A Boost.Beast WebSocket server listens on `ws://0.0.0.0:9000` and broadcasts detection JSON to connected clients. External WebSocket client validation is next.

### Phase 5B: Tracking boundary

- Assign stable `track_id` values before publishing detections.
- Use high-confidence detections first and low-confidence detections to recover existing tracks.
- Keep the tracker replaceable without changing detector, alarm, or WebSocket interfaces.

Status: in progress. A lightweight ByteTrack-style two-stage IoU association
boundary is integrated and passes a synthetic ID-continuity probe. It is not a
full ByteTrack implementation; Kalman prediction and Hungarian assignment must
be supplied by a proven backend before production claims.

### Phase 5C: Minimal ROI intrusion alarm

- Evaluate tracked person anchors against a normalized ROI.
- Emit once on entry, suppress while inside, tolerate short missed detections,
  and allow a new event after a confirmed exit and re-entry.
- Broadcast protocol-compatible alarm JSON without carrying image bytes.

Status: implemented for the minimal rule and validated with synthetic tracks.
Alarm persistence, snapshots linked to alarm records, cooldown policies, and
start/ongoing/recovered lifecycle messages remain pending.
