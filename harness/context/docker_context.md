# Context: Docker

## Current Status

AI server has been built successfully inside the local TensorRT Docker image.

A project-owned AI server development Dockerfile has been added and built successfully.

## Available Image Used

```text
nvcr.io/nvidia/tensorrt:23.06-py3
```

The image contains:

- TensorRT 8.6.1
- CMake 3.24.0
- g++ 11.3.0
- Python 3.10.6

Current limitation:

- The base image does not include project-specific FFmpeg/OpenCV development dependencies.
- GPU was not detected in the first container check because the container was not started with NVIDIA runtime support.

## Build Command

Run from repository root:

```bash
docker run --rm --user $(id -u):$(id -g) \
  -v "$PWD:/workspace" \
  -w /workspace \
  nvcr.io/nvidia/tensorrt:23.06-py3 \
  bash -lc 'cmake -S . -B build/docker-ai-server -DBUILD_SERVER=ON && cmake --build build/docker-ai-server'
```

Run scaffold binary:

```bash
docker run --rm --user $(id -u):$(id -g) \
  -v "$PWD:/workspace" \
  -w /workspace \
  nvcr.io/nvidia/tensorrt:23.06-py3 \
  bash -lc './deploy/ai_server/bin/ai_server deploy/ai_server/config/server.yaml'
```

## Next Docker Step

Build the project-owned AI server development image:

```bash
docker build -t svss-ai-server-dev:latest -f docker/ai_server/Dockerfile .
```

Or use compose:

```bash
docker compose -f docker/ai_server/docker-compose.yml build
docker compose -f docker/ai_server/docker-compose.yml run --rm ai_server_dev
```

The project image adds:

- `pkg-config`
- FFmpeg CLI and development libraries
- OpenCV development libraries
- SQLite development library
- yaml-cpp development library
- Debug tools

Verified dependency versions:

```text
libavformat 58.76.100
libavcodec 58.134.100
libavutil 56.70.100
libswscale 5.9.100
opencv4 4.5.4
yaml-cpp 0.7.0
sqlite3 3.37.2
```

Verified image:

```text
svss-ai-server-dev:latest
size: 13.3GB
```

Verify dependencies:

```bash
docker run --rm svss-ai-server-dev:latest \
  bash -lc 'pkg-config --modversion libavformat libavcodec libavutil libswscale opencv4'
```

Verified project build:

```bash
docker run --rm --user $(id -u):$(id -g) \
  -v "$PWD:/workspace" \
  -w /workspace \
  svss-ai-server-dev:latest \
  bash -lc 'cmake -S . -B build/docker-ai-server-dev -DBUILD_SERVER=ON && cmake --build build/docker-ai-server-dev && ./deploy/ai_server/bin/ai_server deploy/ai_server/config/server.yaml'
```

Run RTSP open-stream check after starting a stream at `rtsp://127.0.0.1:8554/live`:

```bash
docker run --rm --user $(id -u):$(id -g) \
  -v "$PWD:/workspace" \
  -w /workspace \
  svss-ai-server-dev:latest \
  bash -lc './deploy/ai_server/bin/ai_server deploy/ai_server/config/server.yaml rtsp://127.0.0.1:8554/live'
```
