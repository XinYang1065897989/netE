// Copyright 2026 XinYang1065897989
// Licensed under the Apache License, Version 2.0
// See LICENSE file in the project root for full license information.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <functional>

namespace netest {

// 一个对端（IP + 主机名 + 端口）
struct PeerEndpoint {
    std::string  ip;
    std::string  host;
    std::uint16_t port;

    PeerEndpoint() : port(0) {}
    PeerEndpoint(const std::string& ip_, const std::string& host_, std::uint16_t port_)
        : ip(ip_), host(host_), port(port_) {}
};

// 一次接收到的数据报
// data 是只读的，生产者可能复用缓冲区；回调方若需保留请自行拷贝
struct RxDatagram {
    const void*  data;
    std::size_t  size;
    std::int64_t timestampNs;   // CLOCK_MONOTONIC，纳秒

    RxDatagram() : data(NULL), size(0), timestampNs(0) {}
    RxDatagram(const void* data_, std::size_t size_, std::int64_t ts_)
        : data(data_), size(size_), timestampNs(ts_) {}
};

// 收到数据包（服务端 / 客户端接收侧 / ICMP 接收侧）
typedef std::function<void(const PeerEndpoint&, const RxDatagram&)> RxHandler;

// 成功发出 n 字节
typedef std::function<void(const PeerEndpoint&, std::size_t)> TxHandler;

// 一次连接建立结束：durationNs > 0 为成功
typedef std::function<void(const PeerEndpoint&, std::int64_t durationNs, bool ok)> ConnectHandler;

} // namespace netest