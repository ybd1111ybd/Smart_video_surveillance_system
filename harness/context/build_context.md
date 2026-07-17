# Context: Build

## Current Status

已建立 CMake 顶层构建骨架。AI Server 已创建 `ai_server` 可执行目标，并接入 FFmpeg 开发库用于 RTSP 拉流和解码。

## Planned Build Targets

- i.MX6ULL edge target
- AI server target
- Qt client target

## Rule

构建系统设计时必须区分源码目录和部署目录。构建产物应输出到 `deploy/` 对应子目录。

## Current Files

- `CMakeLists.txt`
- `edge/CMakeLists.txt`
- `server/CMakeLists.txt`
- `client/CMakeLists.txt`
- `cmake/toolchains/imx6ull-linux-gnueabihf.cmake`
- `cmake/toolchains/imx6ull-poky-sdk.cmake`
- `harness/context/docker_context.md`

## Current AI Server Skeleton

- Target: `ai_server`
- Entry: `server/app/main.cpp`
- Output: `deploy/ai_server/bin/ai_server`
- Current status: `FFmpegDecoder::open()` can open an RTSP URL, find the video stream, initialize the decoder, and print codec/size metadata. Packet read and frame decode are not implemented yet.

## Configure Examples

Host skeleton check:

```bash
cmake -S . -B build/host
```

AI server skeleton:

```bash
cmake -S . -B build/server -DBUILD_SERVER=ON
cmake --build build/server
```

AI server RTSP open-stream check:

```bash
./deploy/ai_server/bin/ai_server deploy/ai_server/config/server.yaml rtsp://127.0.0.1:8554/live
```

AI server Docker skeleton:

```bash
docker run --rm --user $(id -u):$(id -g) \
  -v "$PWD:/workspace" \
  -w /workspace \
  nvcr.io/nvidia/tensorrt:23.06-py3 \
  bash -lc 'cmake -S . -B build/docker-ai-server -DBUILD_SERVER=ON && cmake --build build/docker-ai-server'
```

Project AI server Docker image:

```bash
docker build -t svss-ai-server-dev:latest -f docker/ai_server/Dockerfile .
docker run --rm --user $(id -u):$(id -g) \
  -v "$PWD:/workspace" \
  -w /workspace \
  svss-ai-server-dev:latest \
  bash -lc 'cmake -S . -B build/docker-ai-server -DBUILD_SERVER=ON && cmake --build build/docker-ai-server'
```

AI server Docker image dependencies include FFmpeg dev libraries, OpenCV dev libraries, SQLite dev libraries, yaml-cpp dev libraries, and Boost headers for Boost.Beast WebSocket support.

Edge cross-compile skeleton:

```bash
cmake -S . -B build/edge \
  -DBUILD_EDGE=ON \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/imx6ull-linux-gnueabihf.cmake
```

Official ATK/Poky SDK build (preferred for the factory image):

```bash
cmake -S . -B build/edge-poky \
  -DBUILD_EDGE=ON \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/imx6ull-poky-sdk.cmake
cmake --build build/edge-poky -j2
```

Default SDK root: `/opt/fsl-imx-x11/4.1.15-2.1.0`. Override it with
`-DIMX6ULL_POKY_SDK_ROOT=/another/path` when necessary.
