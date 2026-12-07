# netest — 轻量级网络性能与连通性测试工具

[![License](https://img.shields.io/badge/License-Apache_2.0-blue.svg)](https://opensource.org/licenses/Apache-2.0)
[![Language](https://img.shields.io/badge/language-C%2B%2B11-blue.svg)](https://en.cppreference.com/w/cpp/11)
[![Platform](https://img.shields.io/badge/platform-Linux-lightgrey.svg)]()

`netest` 是一套基于 Linux `epoll` 的网络性能测试工具，包含两个可执行程序：

- **`netEC`** — 客户端/发送端，支持 UDP 组播、TCP、ICMP
- **`netES`** — 服务端/接收端，支持 UDP 组播、TCP

两者配合可以测量吞吐量、RTT、连接建立时间（CST）、丢包与乱序等指标。

## 特性

- **三种协议**：UDP（组播/单播）、TCP、ICMP（Echo Request/Reply）
- **多种测试模式**：
  - 吞吐测试（固定/随机包长、稳定流量）
  - RTT（Round-Trip Time）测量
  - CST（Connection Setup Time）测量，统计纳秒/微秒/毫秒/秒级分布
- **多线程观测**：`-at` 启用孪生线程，每秒刷新统计信息，不阻塞主发送/接收循环
- **硬件亲和**：支持绑定 CPU 核心（`-bc`）、绑定网卡（`-bi`）、设置收发缓冲区（`-rb` / `-sb`）
- **优雅退出**：`Ctrl+C` 后输出完整统计报告（发送量、接收量、RTT 分布、CST 分布等）
- **零外部依赖**：仅依赖 POSIX + Linux 内核特性，C++11 标准库

## 系统要求

| 项目 | 要求 |
|---|---|
| 操作系统 | Linux（依赖 `epoll` ET 模式、`SO_BINDTODEVICE`） |
| 内核 | 3.7+（推荐 4.x 及以上） |
| 编译器 | GCC 4.8+ / Clang 3.4+ |
| C++ 标准 | **C++11（强制）** |
| 权限 | UDP/TCP 无需特殊权限；ICMP 需 `CAP_NET_RAW`（root 或 `sudo`） |

## 编译

```bash
mkdir -p build && cd build
cmake -DCMAKE_CXX_STANDARD=11 -DCMAKE_CXX_STANDARD_REQUIRED=ON ..
make -j$(nproc)
```

编译完成后在 `build/` 目录下得到两个可执行文件：

```
build/netEC
build/netES
```

如果项目暂未配置 CMake，也可以直接：

```bash
g++ -std=c++11 -O2 -pthread -o netEC  netEC.cxx  epollService.cxx capabilityService.cxx
g++ -std=c++11 -O2 -pthread -o netES  netES.cxx  epollService.cxx capabilityService.cxx
```

> `-D_MESSAGE_` 是一个编译开关，启用后支持 `Message` 结构化报文（`-sp` 拆分发送、`-dp` 详细打印）。不定义时走裸 buffer 模式，功能更精简。

## 快速开始

### 1. UDP 组播基础收发

终端 1（接收端）：

```bash
./netES 227.227.227.227 6666 2000 5000
```

终端 2（发送端）：

```bash
./netEC 227.227.227.227 6666 2000 5000 10
```

发送端发送 10 秒（`timeout=10`），发送速率 5000 包/秒，每包 2000 字节。接收端按 Ctrl+C 查看统计。

### 2. UDP 组播 + 孪生线程观测

```bash
# 终端 1
./netES 227.227.227.227 6666 2000 5000 -at

# 终端 2
./netEC 227.227.227.227 6666 2000 5000 10 -at
```

两端都用 `-at`，每秒刷新一次收发状态。

### 3. TCP RTT 测量

```bash
# 终端 1（服务端）
./netES 127.0.0.1 6666 2000 5000 -tcp -at

# 终端 2（客户端）
./netEC 127.0.0.1 6666 2000 100 10 -tcp -rtt -at
```

服务端收到请求后原样回发，客户端记录 RTT。退出时输出最小值、平均值、最大值。

### 4. TCP 连接建立时间（CST）

```bash
# 终端 1
./netES 127.0.0.1 6666 2000 5000 -tcp -at

# 终端 2：每秒建立 100 次连接，统计 CST
./netEC 127.0.0.1 6666 2000 5000 10 -tcp -cst 100 -at
```

### 5. ICMP RTT（需 root）

```bash
sudo ./netEC 127.0.0.1 0 2000 100 5 -icmp -rtt
```

> ICMP 无服务端概念，目标主机的内核自动回复 Echo Reply，`netES` 不参与。

## 命令行参数

### `netEC`（客户端）

```
netEC IP port send_length send_speed timeout [options]
```

**位置参数**（顺序固定）：

| 参数 | 说明 |
|---|---|
| `IP` | 目标 IP 地址 |
| `port` | 目标端口 |
| `send_length` | 每包字节数 |
| `send_speed` | 每秒发送包数 |
| `timeout` | 测试持续秒数 |

**可选参数**（顺序任意）：

| 参数 | 值 | 说明 |
|---|---|---|
| `-at` | 无 | 启用孪生线程，每秒刷新状态（服务端需同样加 `-at`） |
| `-bc` | CPU 列表 | 绑定进程到指定 CPU 核心，如 `-bc 0-3` 或 `-bc 0,2,4` |
| `-bi` | 网卡名 | 绑定发送网卡，如 `-bi eth0` |
| `-blh` | 无 | UDP only，发送组播前绑定本机地址 |
| `-cst` | 次数 | 测试 TCP 连接建立时间（CPS） |
| `-icmp` | 无 | 切换到 ICMP 模式 |
| `-ip` | IP | 设置目标 IP（与位置参数等价，便于乱序） |
| `-ll` | 无 | UDP only，组播也发往本机 |
| `-port` | 端口 | 设置目标端口（与位置参数等价） |
| `-rb` | 字节 | 设置接收缓冲区大小，支持 `16M` 等后缀 |
| `-rl` | `[min-max]` | 随机包长，如 `-rl 2000-5000` |
| `-rto` | `时间单位` | 接收超时，如 `-rto 1s` |
| `-rtt` | 无 | 启用 RTT 测量 |
| `-sb` | 字节 | 设置发送缓冲区大小 |
| `-sf` | 无 | 稳定流量（按时间片休眠） |
| `-sp` | 无 | 拆分 MessageHeader 和 MessageBuffer 分别发送（需 `-D_MESSAGE_`） |
| `-sto` | `时间单位` | 发送超时 |
| `-tcp` | 无 | 切换到 TCP 模式 |
| `-ttl` | 整数 | 设置 TTL |
| `-v` | 无 | 打印版本 |

### `netES`（服务端）

```
netES IP port send_length send_speed [options]
```

**位置参数**（顺序固定）：

| 参数 | 说明 |
|---|---|
| `IP` | 组播地址 |
| `port` | 监听端口 |
| `send_length` | 每包字节数（用于缓冲区分配） |
| `send_speed` | 每秒接收包数（用于流量控制） |

**可选参数**：

| 参数 | 值 | 说明 |
|---|---|---|
| `-am` | IP / `localhost` | 加入指定 IP 地址的组播组 |
| `-at` | 无 | 启用孪生线程 |
| `-ip` | IP | TCP 目标 IP |
| `-port` | 端口 | 监听端口 |
| `-rtt` | 无 | 启用 RTT 回发 |
| `-dp` | 无 | 详细打印收到的报文（需 `-D_MESSAGE_`） |
| `-sp` | 无 | 拆分接收 MessageHeader 和 MessageBuffer（需 `-D_MESSAGE_`） |
| `-tcp` | 无 | 切换到 TCP 模式 |
| `-v` | 无 | 打印版本 |

## 统计报告

Ctrl+C 或达到 `timeout` 后，两端输出统一格式的报告：

```
======================================================================================
Total send amount                              [50000]
Total send length                              [100000000]
Total time consumption of sending              [10.012s]
Approximate traffic amount of sending          [9.99MB/s]
--------------------------------------------------------------------------------------
Total RTT samples                              [50000]
Minimum time consumption of RTT                [45.2us]
Average time consumption of RTT                [52.8us]
Median  time consumption of RTT                [51.3us]
Maximum time consumption of RTT                [1.2ms]
======================================================================================
```

`netES` 侧额外输出按源 IP 分组的序列中断/缺失统计：

```
recvfrom [node-a:192.168.1.10]:
total recv            [50000]
pre-interrupt amount  [2]
pre-interrupt rate    [0.004000]%
abcense               [3]
abcense rate          [0.006000]%
```

## 常见问题

### Q：`netEC -icmp` 报 `Operation not permitted`

ICMP 使用 `SOCK_RAW`，需要 `CAP_NET_RAW` 权限。三个选择：

```bash
# 1. 用 sudo
sudo ./netEC 127.0.0.1 0 2000 100 5 -icmp -rtt

# 2. 给二进制加 cap（推荐）
sudo setcap cap_net_raw+ep ./netEC

# 3. 改 sysctl 允许 ping 免 root（仅限 ICMP，全局影响）
sudo sysctl -w net.ipv4.ping_group_range="0 2147483647"
```

### Q：`-bi eth0` 报 `Operation not permitted`

`SO_BINDTODEVICE` 需要 `CAP_NET_RAW`。用 `sudo` 或 `setcap cap_net_raw+ep ./netEC`。

### Q：UDP 组播收不到包

检查：

1. 接收端是否在正确的组播组（默认 `227.227.227.227`）
2. 网卡是否启用 `MULTICAST`：`ip link show eth0 | grep MULTICAST`
3. 容器/虚拟机是否开启组播转发
4. 发送端是否误关 `IP_MULTICAST_LOOP`（默认关闭，本机回环需 `-ll`）

### Q：`-at` 孪生线程和主发送冲突

`netEC` 的孪生线程用 `targetPort + 1`（TCP 模式）或 `targetPort`（UDP 模式）监听。确保端口未被占用：

```bash
ss -tlnp | grep 6666
ss -tlnp | grep 6667   # TCP + -at 时的孪生端口
```

### Q：老内核编译失败

要求 Linux 3.7+（epoll ET + `MSG_FASTOPEN`）。更低内核需自行注释相关代码。

## 已知限制

- **仅 Linux**：依赖 `epoll`、`SO_BINDTODEVICE`、`CAP_NET_RAW`
- **不支持 C++98/03**：强制 C++11
- **ICMP 与标准 `ping` 不互通**：自定义了 `ICMPDatagramHeader`，`checksum` 未做网络序转换。仅适用于两端都用本工具的测试
- **大包部分写回**：`onReadable` 中 RTT 回发只处理"一次写完"的情况；超大包可能需要 pending buffer + `EPOLLOUT`（roadmap）
- **`_MESSAGE_` 模式下的 TCP**：依赖 `MessageHeader` 结构，未开启宏时 TCP 功能不可用

## 路线图

- [ ] `runUdpServerLoop` / `runTcpClientLoop` 抽象
- [ ] `onWritable` 处理大包 pending buffer
- [ ] ICMP checksum 网络序修正，与标准 `ping` 互通
- [ ] 参数解析框架统一（替代手写 `if/else`）
- [ ] 单元测试（`doubleToString` / `median` / `parseTimeWithUnit` / ICMP 校验和）

## 贡献

欢迎提交 Issue 和 PR。提交前请确保：

1. `cmake -DCMAKE_CXX_STANDARD=11 .. && make` 零警告
2. 用 `-Wall -Wextra -Wpedantic` 编译通过
3. ASan（`-fsanitize=address,undefined`）跑一遍无报错
4. README 中相应参数表已更新

## 许可证

本项目采用 [Apache License 2.0](https://www.apache.org/licenses/LICENSE-2.0) 开源。

Copyright (c) 2026 XinYang1065897989

你可以自由使用、修改、分发本软件，包括商业用途。分发时请保留 `LICENSE` 文件和版权声明。

详见 `LICENSE` 文件。

## 致谢

- epoll ET 模型参考 [Nginx](https://nginx.org/)
- 统计指标定义参考 [iperf3](https://github.com/esnet/iperf) 与 `ping` / `mtr`

## 版权

Copyright (c) 2026 XinYang1065897989

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.