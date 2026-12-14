# SimpleRTMP

SimpleRTMP 是一个使用 C++17 编写的 RTMP 推流原型。它可以将 Annex B 格式的 H.264 裸码流或 FLV 文件发布到 RTMP 服务器，并提供一个用于检查 FLV 标签和 AVC NALU 的命令行工具。

## 当前功能

- 使用 TCP Socket 连接 RTMP 服务器。
- 完成 RTMP 简单握手，以及 `connect`、`createStream`、`publish` 命令交互。
- 解析服务器返回的 RTMP Chunk，并重组 RTMP 消息。
- H.264 裸流模式：读取带有 3 字节或 4 字节起始码的 Annex B 文件，从 SPS/PPS 配置 AVC，并以固定 25 fps 的节奏循环发送视频 NALU。
- FLV 模式：读取 FLV 标签，将 AVC/H.264 视频及音频标签作为 RTMP 消息发送，并按标签时间戳控制发送节奏。
- 媒体生产与网络发送通过有界队列解耦：生产线程负责读取/组包，调用线程负责按时间戳发送 RTMP 消息。
- `FlvInspect`：输出 FLV 标签信息，并检查 AVC 配置记录及视频标签中的 NALU。

## 推流线程与队列

媒体生产在工作线程中进行，RTMP 消息通过容量为 32 条的有界队列交给调用线程发送。队列满时生产线程会等待消费者腾出空间，不会因为队列容量不足而主动丢弃消息；socket 写入由单一线程负责。

FLV 模式逐标签读取并入队，因此读取、组包和网络发送可以并行推进。H.264 裸流模式会先将文件中的 NALU 全部读入内存，以取得 SPS/PPS 配置；完成这一步后，NALU 的组包和网络发送才会并行进行。因此 H.264 模式目前不会在读取文件阶段就开始推流。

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

### 发布 H.264 裸流

启动 RTMP 服务器后，在**项目根目录**运行：

```bash
./build/SimpleRTMP
```

默认连接 `127.0.0.1:1935`，发布流名为 `test`，读取 `src/media/test.h264`。输入文件路径是相对于当前工作目录解析的。

该模式会持续循环发送文件内容，不会在播放一遍后自动退出。可在终端按 `Ctrl+C` 停止。

### 发布 FLV 文件

```bash
./build/SimpleRTMP --flv path/to/file.flv
```

FLV 文件按标签时间戳发送，播放完毕后程序退出。视频仅支持 AVC/H.264，且接受 AVC sequence header 和 NALU 两种视频包；非空音频标签会转发为 RTMP 音频消息。

### 检查 FLV 文件

```bash
./build/FlvInspect path/to/file.flv
```

工具会输出标签类型、大小和时间戳；对于 AVC 视频，还会显示 AVC 配置记录中的 SPS/PPS 信息或视频标签中的 NALU 类型。

## 项目结构

```text
src/
├── main.cpp                 # 推流程序入口
├── flv_inspect.cpp          # FLV 检查工具入口
├── net/                     # TCP 客户端
├── rtmp/                    # RTMP 握手、命令、消息与 Chunk 解码
└── media/                   # H.264/FLV 读取、SPS 解析及 AVC/视频消息封装
```

## 当前限制

- RTMP 服务器地址和端口、应用名及 `tcUrl` 固定在代码中；目前命令行只支持选择 FLV 文件，不能设置这些连接参数或 H.264 输入路径。
- H.264 裸流模式不含播放时间戳，按每个 VCL NALU 间隔 40 ms 发送，并将每个 VCL NALU 当作一帧处理。它不解析访问单元边界或源视频帧率。
- FLV 模式目前只支持 AVC/H.264 视频标签；音频标签会原样转发，不做音频编码格式转换。FLV 文件播放完毕后推流结束。
- 当前没有自动重连或正式测试套件。
