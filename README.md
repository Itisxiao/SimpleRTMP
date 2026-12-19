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

### 推流到虎牙

1. 在虎牙直播后台创建或进入直播，找到当前直播间的 **推流地址** 和 **推流码/串流密钥**。推流地址和密钥属于直播凭据，不要公开或提交到代码仓库；不同直播间的地址、密钥和签名参数可能不同。
2. 如果后台分别显示服务器地址和推流码，按 `rtmp://主机[:端口]/应用名/推流码` 组合。若后台提供完整 RTMP 推流地址，直接使用完整地址，并保留其中的签名查询参数，不要自行改写。程序接受的地址格式为 `rtmp://HOST[:PORT]/APP/STREAM`。
3. 在项目根目录构建并运行。将下面的占位内容替换为虎牙后台提供的实际值：

```bash
cmake -S . -B build
cmake --build build
./build/SimpleRTMP --url 'rtmp://推流主机:1935/应用名/推流码?签名参数' \
  --h264 src/media/test.h264 --fps 25
```

如果后台的推流地址不含推流码，可将地址与密钥拆开传入：

```bash
./build/SimpleRTMP --host 推流主机 --port 1935 --app 应用名 \
  --stream 推流码 --h264 src/media/test.h264 --fps 25
```

也可以用 `--flv path/to/file.flv` 推送本地 FLV 文件；`--url` 不能与 `--host`、`--port`、`--app` 或 `--stream` 同时使用。成功连接并开始发布后，终端会显示 `RTMP publish started successfully`。H.264 裸流模式会循环播放文件，按 `Ctrl+C` 停止。

`src/media/test.h264` 仅用于验证推流链路。实际直播请使用含有效 SPS/PPS 的 Annex B H.264 裸流，或使用包含 AVC/H.264 视频的 FLV 文件；裸流模式不含音频。FLV 中的音频标签会原样转发，编码兼容性取决于输入文件和虎牙直播要求。若虎牙后台提供了签名参数，请将完整推流地址放在单引号内传入，避免 shell 将其中字符解释为特殊语法。

### 发布 H.264 裸流

启动 RTMP 服务器后，在**项目根目录**运行：

```bash
./build/SimpleRTMP
```

默认连接 `127.0.0.1:1935`，发布流名为 `test`，读取 `src/media/test.h264`。可用 `--h264 FILE` 指定输入文件、`--fps NUM[/DEN]` 设置裸流帧率，或用 `--url rtmp://HOST[:PORT]/APP/STREAM` 指定 RTMP 推流地址。输入文件路径是相对于当前工作目录解析的。运行 `./build/SimpleRTMP --help` 查看完整参数。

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

- 仅支持明文 `rtmp://`，不支持 RTMPS/TLS。推流地址、端口、应用名和流名可通过 `--url` 或单独参数指定；程序不会自动获取或刷新虎牙推流码。
- H.264 裸流模式不含播放时间戳，会根据 SPS 中可读取的帧率或 `--fps` 设置发送，并将解析出的访问单元作为帧处理。它不支持音频。
- FLV 模式目前只支持 AVC/H.264 视频标签；音频标签会原样转发，不做音频编码格式转换。FLV 文件播放完毕后推流结束。
- 当前没有自动重连。
