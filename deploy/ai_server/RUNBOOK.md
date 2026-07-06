# AI Server RTSP + TensorRT + WebSocket Runbook

This runbook assumes the AI server binary and TensorRT engine were built for the
project TensorRT 8 Docker image.

Important:

- Run `ai_server` inside `svss-ai-server-dev:latest`.
- The host may have TensorRT 11, while this binary and engine use TensorRT 8.
- Keep the RTSP publisher running while the AI server is running.
- Docker Desktop requires explicit port publishing for host WebSocket access.
  Use `-p 9000:9000`, not `--network host`.
- Containers should access the host-published MediaMTX RTSP endpoint through
  `host.docker.internal`.

## Stop Old Test Containers

Run on the host before starting a clean test:

```bash
docker rm -f svss-ai-server-test svss-ffmpeg-push svss-mediamtx
```

## Terminal 1: Start MediaMTX

Run on the host:

```bash
cd ~/Smart_video_surveillance_system

docker run -d --name svss-mediamtx -p 8554:8554 bluenviron/mediamtx:latest
```

## Terminal 2: Push Synthetic RTSP Stream

Run on the host:

```bash
cd ~/Smart_video_surveillance_system

docker run -d --name svss-ffmpeg-push \
  svss-ai-server-dev:latest \
  ffmpeg -re -f lavfi -i testsrc=size=1280x720:rate=25 \
  -c:v libx264 -preset ultrafast -tune zerolatency \
  -x264-params repeat-headers=1:keyint=25:min-keyint=25:scenecut=0 \
  -pix_fmt yuv420p \
  -rtsp_transport tcp \
  -f rtsp rtsp://host.docker.internal:8554/live
```

## Optional: Prepare MOT17 Real Pedestrian Clip

MOT17 is useful for validating real `person` detections before tracking work.
The official MOT17 page provides full data as `MOT17.zip` and documents short
pedestrian sequences such as `MOT17-02-FRCNN`, which is 600 frames at 1920x1080.

Download and extract `MOT17.zip` outside the Git repository, then create a short
MP4 from one sequence:

```bash
cd ~/Smart_video_surveillance_system

deploy/ai_server/scripts/prepare_mot17_clip.sh \
  /path/to/MOT17 \
  MOT17-02-FRCNN \
  10 \
  deploy/ai_server/test_videos/mot17_sample.mp4
```

Push the MOT17 clip as the RTSP source instead of the synthetic color bars:

```bash
docker rm -f svss-ffmpeg-push

docker run -d --name svss-ffmpeg-push \
  -v "$PWD/deploy/ai_server/test_videos:/videos" \
  svss-ai-server-dev:latest \
  ffmpeg -re -stream_loop -1 -i /videos/mot17_sample.mp4 \
  -c:v libx264 -preset ultrafast -tune zerolatency \
  -x264-params repeat-headers=1:keyint=25:min-keyint=25:scenecut=0 \
  -pix_fmt yuv420p \
  -rtsp_transport tcp \
  -f rtsp rtsp://host.docker.internal:8554/live
```

With MOT17 video, AI Server logs should show `detections` greater than zero and
JPEG snapshots should appear under `deploy/ai_server/snapshots/` when detections
are present.

## Terminal 3: Start AI Server In TensorRT 8 Docker

Run on the host:

```bash
cd ~/Smart_video_surveillance_system

docker run -d --name svss-ai-server-test --gpus all \
  -p 9000:9000 \
  -v "$PWD:/workspace" \
  -w /workspace \
  svss-ai-server-dev:latest \
  ./deploy/ai_server/bin/ai_server \
  deploy/ai_server/config/server.yaml \
  rtsp://host.docker.internal:8554/live \
  3000 \
  deploy/ai_server/models/engine/yolov8n_fp16.engine \
  0.45 \
  0.35 \
  9000
```

Expected signs:

```text
YoloTensorRTDetector loaded engine: deploy/ai_server/models/engine/yolov8n_fp16.engine
WebSocket server listening on ws://0.0.0.0:9000
Consumed frame ...
WebSocket broadcast to 0 clients: ...
```

`detections=0` is normal when using the synthetic `testsrc` color-bar stream.

Check host ports:

```bash
ss -ltn | grep -E ':8554|:9000'
```

## Terminal 4: Test WebSocket From Host

Run on the host while Terminal 3 is still running:

```bash
python3 -m pip install --user websockets
```

Then run:

```bash
python3 - <<'PY'
import asyncio
import websockets

async def main():
    async with websockets.connect("ws://127.0.0.1:9000") as ws:
        for _ in range(5):
            print(await ws.recv())

asyncio.run(main())
PY
```

Expected AI server log changes from:

```text
WebSocket broadcast to 0 clients
```

to:

```text
WebSocket broadcast to 1 clients
```

## Optional: Run AI Server Without Entering Docker

The normal Docker Desktop command above already runs AI Server without entering
the container. If interactive debugging is needed, publish `9000` explicitly:

```bash
cd ~/Smart_video_surveillance_system

docker run --rm -it --gpus all \
  -p 9000:9000 \
  -v "$PWD:/workspace" \
  -w /workspace \
  svss-ai-server-dev:latest \
  bash
```

Then run inside the container:

```bash
./deploy/ai_server/bin/ai_server \
  deploy/ai_server/config/server.yaml \
  rtsp://host.docker.internal:8554/live \
  3000 \
  deploy/ai_server/models/engine/yolov8n_fp16.engine \
  0.45 \
  0.35 \
  9000
```

## Common Problems

### `libnvinfer.so.8` not found

You ran the TensorRT 8 binary directly on the host. Run it inside
`svss-ai-server-dev:latest`.

### `DESCRIBE failed: 404 Not Found`

MediaMTX is reachable, but no stream is published at `/live`. Start or restart
Terminal 2.

### `ss` does not show port `9000`

The AI Server container was probably started with `--network host` under Docker
Desktop. Restart it with `-p 9000:9000`.

### Container name is already in use

Remove old test containers first:

```bash
docker rm -f svss-ai-server-test svss-ffmpeg-push svss-mediamtx
```

### Bash shows `>` after pasting Python

The final heredoc marker must be exactly `PY` at the start of the line. Do not
indent it.
