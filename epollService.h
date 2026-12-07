// Copyright 2026 XinYang1065897989
// Licensed under the Apache License, Version 2.0
// See LICENSE file in the project root for full license information.

#pragma once

#include <map>
#include <string>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/epoll.h>
#include <sys/types.h>
#include <sys/socket.h>
// arpa/inet.h 已引用
// #include <netinet/in.h>
#include <netinet/ip_icmp.h>
// #include <sys/xattr.h>
#include <sys/syscall.h>
// #include <linux/capability.h>
#include<linux/filter.h>
//绑定网卡
#include <net/if.h>

#include <fstream>

#include "stringService.h"
#include "capabilityService.h"

#define MAX_SOCKET_PORT 65536
#define MAX_LISTEN 10
#define MAX_EPOLL_FDS 65536
#define MAX_EPOLL_EVENTS_PER_WAIT 1024
#define MAX_BUFFER_SIZE 128
// 默认 epoll_wait 超时时间[1000]毫秒=[1秒]
#define DEFAULT_EPOLL_WAIT_TIMEOUT 1000
// 默认[边缘触发]
#define DEFAULT_EPOLL_EXECUTE_MODE EPOLLET
// 默认[秒级][发送]超时时间[1秒]
#define DEFAULT_SECOND_LEVEL_SEND_TIMEOUT 1
// 默认[秒级][接收]超时时间[1秒]
#define DEFAULT_SECOND_LEVEL_RECEIVE_TIMEOUT 1
// 默认[毫秒级][发送]超时时间[1000]毫秒=[1秒]
#define DEFAULT_MILLISECOND_LEVEL_SEND_TIMEOUT 1000
// 默认[毫秒级][接收]超时时间[1000]毫秒=[1秒]
#define DEFAULT_MILLISECOND_LEVEL_RECEIVE_TIMEOUT 1000
// 默认[微秒级][发送]超时时间[1000000]微秒=[1秒]
#define DEFAULT_MICROSECOND_LEVEL_SEND_TIMEOUT 1000000
// 默认[微秒级][接收]超时时间[1000000]微秒=[1秒]
#define DEFAULT_MICROSECOND_LEVEL_RECEIVE_TIMEOUT 1000000
// 16 MB
#define DEFAULT_SOCKET_SEND_BUFFER_SIZE 16 * 1024 * 1024
// 16 MB
#define DEFAULT_SOCKET_RECEIVE_BUFFER_SIZE 16 * 1024 * 1024

#include <errno.h>

// ============================================================
// readAll / writeAll 的状态码（复用标准 errno）
//
//   命名统一加 IO_ 前缀，避免和系统 errno 混淆
//   具体值直接用 errno.h 里的 POSIX 标准值
// ============================================================

// 三、返回值语义表
// readAll(fd, buf, expectLen, timeout)
// 返回值	errno	语义	调用方处理
// == expectLen	0	完整读满	正常处理
// < expectLen 且 > 0	IO_TIMEOUT	部分读 + 超时	重试 / 跳过
// > 0	IO_EOF	部分读 + 对端关闭	处理已读数据后 close
// = 0	IO_TIMEOUT	0 字节 + 超时	重试
// = 0	IO_EOF	0 字节 + 对端关闭	close
// >= 0	IO_RESET	连接重置（部分读可能 > 0）	close
// < 0	IO_BADARG 等	参数或系统错误	打日志
// < 0	其他 errno	系统调用失败	打日志
// writeAll(fd, buf, expectLen, timeout)
// 返回值	errno	语义	调用方处理
// == expectLen	0	完整写满	正常处理
// < expectLen 且 > 0	IO_TIMEOUT	部分写 + 超时	重试 / 跳过
// > 0	IO_PIPE	部分写 + 对端关闭	close
// = 0	IO_TIMEOUT	0 字节 + 超时	重试
// = 0	IO_PIPE	0 字节 + 对端关闭	close
// >= 0	IO_RESET	连接重置	close
// < 0	IO_BADARG 等	参数或系统错误	打日志
// < 0	其他 errno	系统调用失败	打日志
// 核心语义（两句话总结）
// return == expectLen ⇒ 完整完成，errno 一定是 0
// return >= 0 && errno != 0 ⇒ 部分完成或状态异常，errno 说明原因
// return < 0 ⇒ 系统错误，errno 说明原因

// 超时：poll 等待超过 timeout 秒仍未满足条件
#define IO_TIMEOUT       ETIMEDOUT      // errno 110

// 对端关闭（read）：收到 FIN，读端 EOF
#ifndef ENODATA
#define ENODATA 61                      // 兼容不含 XSI STREAMS 的老平台
#endif
#define IO_EOF           ENODATA        // errno 61

// 对端关闭（write）：收到 RST 或对端已 close 读端（SIGPIPE 场景）
#define IO_PIPE          EPIPE          // errno 32

// 连接重置（read/write 通用）
#define IO_RESET         ECONNRESET     // errno 104

// 参数错误（fd < 0 / expectLen 不合理等）
#define IO_BADARG        EINVAL         // errno 22

// ============================================================
// 【新增】协议枚举
//   - 与 IPPROTO_* 常量值对齐（ICMP=1, TCP=6, UDP=17）
//   - 客户端（netEC）和服务端（netES）共用
//   - 未来扩展：加枚举值 + 在 protocolReflection 里加名字即可
// ============================================================
enum class Protocol : unsigned char
{
    ICMP = 1,   // IPPROTO_ICMP
    TCP  = 6,   // IPPROTO_TCP
    UDP  = 17   // IPPROTO_UDP
};

// 转换为 unsigned char（用于 printf %u、getprotobyname 参数等）
inline unsigned char toIpProto(Protocol p) noexcept
{
    return static_cast<unsigned char>(p);
}

extern map<Protocol, string> protocolReflection;

extern bool isValidIPAddress(const string &source);

extern int IPAddressToNetworkSequence(const char *__restrict__ source, 
                                      const size_t& scale, 
                                      u_int& destination);

extern int IPAddressToNetworkSequence(const string& source, u_int& destination);

extern int networkSequenceToIPAddress(const u_int& source, char* destination, const size_t& scale);

extern int networkSequenceToIPAddress(const u_int& source, string& destination);

extern map<string, string>hostNameToIPAddress;

extern int getHostsFromFile();

extern int getHostNamebyIPAddress(char *__restrict__ &hostName, const char *__restrict__ &IPAddress);

extern int getHostNamebyIPAddress(string &hostName, const string &IPAddress);

extern bool ipVerification(const char *__restrict__ ipAddress);

extern bool portVerification(const int &port);

extern int TCPServerInitialization(const int &port);

extern int TCPClientInitialization(const string &IPAddress, const int &port);

extern int UDPClientInitialization(const string &IPAddress, const int &port, struct sockaddr_in &sockAddrIn);

extern int ICMPInitialization(const string &IPAddress, struct sockaddr_in &sockAddrIn);

extern int ICMPSend(const int &socketFileDescriptor, const void *__restrict__ source, const size_t &sourceScale, const struct sockaddr_in &destination, const size_t &destinationScale);

extern int ICMPReceive(const int &socketFileDescriptor, void *__restrict__ destination, size_t &destinationScale, struct sockaddr_in &source, socklen_t &sourceScale);

extern int setNonBlock(const int &sockFd);

extern int setBlock(const int &sockFd);

extern int epollInitialization(const int &listenSockFd);

// ============================================================
// readAll / writeAll 统一签名
//
//   返回值：实际读/写字节数（>= 0）或系统错误（< 0，errno 已设置）
//
//   状态通过 errno 传出（返回值 >= 0 时也有效）：
//     0            完整完成（返回值 == expectLen）
//     IO_TIMEOUT   超时（返回值可能 > 0 表示部分完成）
//     IO_EOF       对端关闭（read，返回值可能 > 0）
//     IO_PIPE      对端关闭（write，返回值可能 > 0）
//     IO_RESET     连接重置（返回值可能 > 0）
//     IO_BADARG    参数错误（返回值 == -1）
//
//   调用示例：
//     ssize_t n = readAll(fd, &header, sizeof(header), 1);
//     if (n < 0)                    { log(strerror(errno)); close(fd); }
//     else if (errno == 0)          { process(header); }        // 完整完成
//     else if (errno == IO_TIMEOUT) { retry(); }                // 超时
//     else if (errno == IO_EOF)     { close(fd); }              // 对端关闭
// ============================================================
extern ssize_t readAll(const int &sourceReadFd,
                       void *__restrict__ destinationReadBuffer,
                       const size_t &expectReadLength,
                       const long &timeout = -1);

extern ssize_t writeAll(const int &sourceWriteFd,
                       const void *__restrict__ destinationWriteBuffer,
                       const size_t &expectWriteLength,
                       const long &timeout = -1);

extern int bindInterface(const int &socketFileDescriptor, const string &destinationInterface);

typedef struct NetworkSequenceIPReflection
{
    u_int networkSequence;

    string IPAddress,
    
           nodeName;

    NetworkSequenceIPReflection () {}

    NetworkSequenceIPReflection(u_int networkSequence, string IPAddress) : networkSequence(networkSequence), IPAddress(IPAddress) 
    {
        getHostNamebyIPAddress(nodeName, IPAddress);
    }

    bool operator<(const NetworkSequenceIPReflection &networkSequenceIPReflection) const
    {
        if (networkSequence != networkSequenceIPReflection.networkSequence)
        {
            return networkSequence < networkSequenceIPReflection.networkSequence;
        }

        if (IPAddress != networkSequenceIPReflection.IPAddress)
        {
            return IPAddress < networkSequenceIPReflection.IPAddress;
        }

        return nodeName < networkSequenceIPReflection.nodeName;
    }
}NetworkSequenceIPReflection;

#define MAX_ICMP_DATAGRAM_SCALE 65536

typedef struct ICMPDatagramHeader
{
    // struct icmphdr
    // {
    //     uint8_t type;         /* message type */
    //     uint8_t code;         /* type sub-code */
    //     uint16_t checksum;
    //     union
    //     {
    //         struct
    //         {
    //         uint16_t  id;
    //         uint16_t  sequence;
    //         } echo;                     /* echo datagram */
    //         uint32_t    gateway;        /* gateway address */
    //         struct
    //         {
    //         uint16_t  __glibc_reserved;
    //         uint16_t  mtu;
    //         } frag;                     /* path mtu discovery */
    //     } un;
    // };
    
    struct icmphdr ICMPHeader;

    size_t dataScale;

    ICMPDatagramHeader()
    {
        ICMPHeader = icmphdr{};

        dataScale = 0;
    }

    void print() const
    {
        printf("icmphdr.type                     [%u]\n", ICMPHeader.type);

        printf("icmphdr.code                     [%u]\n", ICMPHeader.code);

        printf("icmphdr.checksum                 [%u]\n", ICMPHeader.checksum);

        printf("icmphdr.un.echo.id               [%u]\n", ICMPHeader.un.echo.id);

        printf("icmphdr.un.echo.sequence         [%u]\n", ICMPHeader.un.echo.sequence);

        printf("icmphdr.un.gateway               [%u]\n", ICMPHeader.un.gateway);

        printf("icmphdr.un.frag.__glibc_reserved [%u]\n", ICMPHeader.un.frag.__glibc_reserved);

        printf("icmphdr.un.frag.mtu              [%u]\n", ICMPHeader.un.frag.mtu);

        printf("dataScale                        [%lu]\n", dataScale);
    }
}__attribute__((packed)) ICMPDatagramHeader;

static_assert(sizeof(ICMPDatagramHeader) == sizeof(icmphdr) + sizeof(size_t), "ICMPDatagramHeader scale error!");

typedef struct ICMPDatagram
{
    ICMPDatagramHeader header;

    string data;

    ICMPDatagram()
    {
        header = ICMPDatagramHeader{};

        data = "";
    }
}ICMPDatagram;

// ============================================================
// EPOLL 回调框架（TCP 服务端）
//   - 框架负责：listenFd 的 epoll 注册、accept 循环、每客户端 fd 的
//     非阻塞设置、EPOLLIN/EPOLLOUT 分发、EPOLLERR/HUP/RDHUP 统一
//     清理（epoll_ctl(DEL) + close + onClose）
//   - 业务负责：onAccept 记录 fd → peer；onReadable 读数据/回发/统计；
//     onWritable 处理写事件；onError/onClose 打日志/清 map
//   - 所有回调都是可选项：未设置（std::function 为空）则跳过
// ============================================================
#include <functional>
#include <signal.h>
#include <stdint.h>
#include "event.h"     // netest::PeerEndpoint

// accept 成功：fd 已 setNonBlock 且已注册 EPOLLIN | EPOLLET
typedef std::function<void(int, const netest::PeerEndpoint&)> TcpAcceptHandler;

// fd 可读：返回 true 继续，false 表示"业务要求关闭"（框架负责 close）
typedef std::function<bool(int, const netest::PeerEndpoint&)>  TcpReadableHandler;

// fd 可写：返回 true 继续，false 表示"业务要求关闭"
typedef std::function<bool(int, const netest::PeerEndpoint&)>  TcpWritableHandler;

// fd 发生 EPOLLERR / EPOLLHUP / EPOLLRDHUP：框架在回调返回后统一 close
typedef std::function<void(int, const netest::PeerEndpoint&, uint32_t)> TcpErrorHandler;

// fd 已被框架 close：业务在此清理自己的映射（如 fd → peer 表）
typedef std::function<void(int, const netest::PeerEndpoint&)> TcpCloseHandler;

struct TcpServerCallbacks
{
    TcpAcceptHandler   onAccept;
    TcpReadableHandler onReadable;
    TcpWritableHandler onWritable;
    TcpErrorHandler    onError;
    TcpCloseHandler    onClose;
};

// TCP 服务端主循环
//   前置条件：listenFd 已 socket() + bind() + listen()，业务不要再自己 epoll_ctl
//   退出条件：g_stopFlag 被置为非 0
//   返回 0 = 正常退出；-1 = epoll_create 失败
extern int runTcpServerLoop(int listenFd,
                            const TcpServerCallbacks& callbacks,
                            volatile sig_atomic_t& g_stopFlag);