# SimpleRTMP

SimpleRTMP 是一个使用 C++17 编写的 RTMP 视频推流原型。它读取 Annex B 格式的 H.264 裸码流，连接 RTMP 服务器并循环发布视频。

## 当前功能

- 使用 TCP Socket 连接 RTMP 服务器。
- 完成 RTMP 简单握手，以及 `connect`、`createStream`、`publish` 命令交互。
- 解析服务器返回的 RTMP Chunk，并重组 RTMP 消息。
- 读取带有 3 字节或 4 字节起始码的 Annex B H.264 文件。
- 从 SPS/PPS 配置 AVC，生成 AVC sequence header 和视频 NALU 消息。
- 以固定 25 fps 的节奏循环发送视频 NALU。

## 环境要求

- CMake 3.20 或更高版本
- 支持 C++17 的编译器
- macOS 或 Linux（网络层使用 POSIX Socket API）
- 一个监听 `127.0.0.1:1935` 的 RTMP 服务器；默认应用名为 `live`

项目没有额外的第三方库依赖。

## 构建

在项目根目录执行：

```bash
cmake -S . -B build
cmake --build build
```

## 运行

启动 RTMP 服务器后，在**项目根目录**运行：

```bash
./build/SimpleRTMP
```

当前入口配置连接到 `127.0.0.1:1935`，发布流名为 `test`，并读取 `src/media/test.h264`。输入文件路径是相对于当前工作目录解析的，因此请从项目根目录启动程序。

推流成功后程序会持续循环发送文件内容，不会在播放一遍后自动退出。可在终端按 `Ctrl+C` 停止。

## 项目结构

```text
src/
├── main.cpp                 # 程序入口及当前连接、文件配置
├── net/                     # TCP 客户端
├── rtmp/                    # RTMP 握手、命令、消息与 Chunk 解码
└── media/                   # H.264 读取、SPS 解析及 AVC/视频消息封装
```

## 当前限制

- 服务器地址、端口、应用名、流名和输入文件路径尚未通过命令行或配置文件设置；应用名及 `tcUrl` 也在 RTMP connect 命令中固定。
- 只处理 H.264 视频，不支持音频，也不读取 FLV 容器文件。
- Annex B 裸码流不含播放时间戳；当前按每个 VCL NALU 间隔 40 ms 发送，并将每个 VCL NALU 当作一帧处理。它不解析访问单元边界或源视频帧率，因此不适用于需要准确同步或时序的场景。
- 当前没有自动重连、命令行参数或正式测试套件。
