# Context: Build

## Current Status

已建立 CMake 顶层构建骨架，当前只配置空目标和三端子目录占位，不包含业务代码。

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

## Configure Examples

Host skeleton check:

```bash
cmake -S . -B build/host
```

Edge cross-compile skeleton:

```bash
cmake -S . -B build/edge \
  -DBUILD_EDGE=ON \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/imx6ull-linux-gnueabihf.cmake
```
