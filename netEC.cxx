// Copyright 2026 XinYang1065897989
// Licensed under the Apache License, Version 2.0
// See LICENSE file in the project root for full license information.

#include "netE.h"
#include "epollService.h"
#include "timeService.h"
#include "specificProtocol.h"

// 回调基础设施、Stats、工具函数
#include "event.h"
#include "stats.h"
#include "util.h"

#include <stack>
#include <pthread.h>     // pthread_create/join
#include <signal.h>      // sig_atomic_t
#include <cstring>
#include <cerrno>
#include <cstdio>
//支持C++11
#ifdef _CPLUSPLUS11_
#include <random>

random_device random_device_engine;

mt19937 gen(random_device_engine());
//不支持C++11
#else
#include <math.h>
#include <cstdlib>
//随机数生成器
int randomGeneration(int minimum, int maximum)
{
    return (int)round(1.0 * rand() / RAND_MAX * (maximum - minimum + 1) + minimum);
}
#endif

set<int>bindCPUList = set<int>();

set<string>solidArguments = set<string>();

int targetPort = 6666,

    send_seq = 0,

    recv_seq = 0,

	send_speed,

    send_length,

    max_send_length = -1,

    min_send_length = -1,

    recv_length,
    
    timeToLive = 1,
    // 是否测试 TCP 连接建立时间
    connectionPerSecond = 0;

time_t timeout = DEFAULT_TIMEOUT,

       time_interval,

       sendTimeout = DEFAULT_SECOND_LEVEL_SEND_TIMEOUT,

       receiveTimeout = DEFAULT_SECOND_LEVEL_RECEIVE_TIMEOUT;
     //总发送数目
long total_send_num = 0,
     //总发送长度
     total_send_length = 0,
     //预期发送数目
     prospectSendAmount = 5000 * 60,
     // 接收序号
     receiveSequence = 0,
     // 总接收数量
     totalReceiveAmount = 0,
     // 总接收长度
     totalReceiveLength = 0,
     
     prospectSetupAmount = 0;
//是否启动孪生线程
bool isAssociatedThread = false,
     //是否将组播报文发送至本机
     isLocalLoop = false,
     //是否设置接收缓冲区
     isReceiveBuffer = false,
     //是否以随机长度发送
     isRandomLength = false,
     //是否设置随机长度范围
     isSetRandomLengthRange = false,
     //是否绑定至指定CPU核心
    //  isBindCore = false,
     //是否绑定主机名称
     isBindLocalHost = false,
     //是否设置发送缓冲区
     isSendBuffer = false,
     //是否在发送每条报文后休眠
     isStableFlow = false,
     //是否绑定网卡
     isBindInterface = false,
     // 是否测试 RTT (往返时延)
     isRoundTripTime = false,
     // 发送超时
     isSendTimeout = false,
     // 接收超时
     isReceiveTimeout = false;

// 【新增】全局停止标志，async-signal-safe
volatile sig_atomic_t g_stop = 0;
// 协议名
string protocolName = "",
       // 网卡名
       interfaceName = "",
       // 未处理 CPU 参数
       rawBindCPUArgument = "",
       // 未处理随机长度参数
       rawRandomLengthArgument = "",
       // ICMP 目标 IP 地址
       ICMPTargetIPAddress = "127.0.0.1",
       // TCP 目标 IP 地址
       TCPTargetIPAddress = "127.0.0.1",
       // UDP 目标 IP 地址
       UDPTargetIPAddress = "227.227.227.227";

Protocol executeMode = Protocol::UDP;
// 协议号在 /etc/protocols 中查看
unsigned char sendTimeoutLevel = 3,
              
              receiveTimeoutLevel = 3;

#ifdef _MESSAGE_
bool isSplitMessage = false;
#endif
// 时间片
long time_slice = 0,
     //时间片内剩余时间
     time_left_slice = 0,
     //耗时
     time_consumption_slice = 0,
       
     total_time_consumption_slice = 0,
     
     total_time_consumption = 0,
     
     total_time_consumption_sleep = 0;

struct timespec time_begin,

                time_end,

                time_before_slice,
                
                time_after_slice,

                time_before_sleep,
                
                time_after_sleep,
                
                timeBeforeRTTSend,
                
                timeAfterRTTReceive;

int printPrompt(const int &argc, const vector<string> &argvs)
{
    printf("======================================================================================================================================================\n");
    #ifdef _MESSAGE_
    printf("using %s IP port send_length send_speed timeout [-bc n] [-bi eth] [-blh] [-ll] [-rb n] [-rl [m-n]] [-sb n] [-sf] [-sp] [-ttl n]\n", argvs[0].c_str());
    #else
    printf("using %s IP port send_length send_speed timeout [-bc n] [-bi eth] [-blh] [-ll] [-rb n] [-rl [m-n]] [-sb n] [-sf] [-ttl n]\n", argvs[0].c_str());
    #endif
    printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");
    printf("Explanation for input parameter(s):\n");
    printf("IP, port, send_length, send_speed, timeout, [must in predetermined sequence]\n");
    printf("-at  |can in random sequence| work with associated thread to display info(s) during every second(s). netES -at needed, too;\n");
    printf("-bc  |can in random sequence| execute on specified CPU core(s) by bind process to CPU core(s);\n");
    printf("-bi  |can in random sequence| execute on specified interface by setup socket;\n");
    printf("-blh |can in random sequence| UDP only | bind local host address before send UDP multicast;\n");
    printf("-icmp|can in random sequence| [ICMP] mode switch on;\n");
    printf("-ip  |can in random sequence| setup target [IP] address;\n");
    printf("-ll  |can in random sequence| UDP only | send UDP multicast to local host;\n");
    printf("-port|can in random sequence| setup target [port];\n");
    printf("-rb  |can in random sequence| set prospect socket receive buffer size of socket before send UDP multicast send UDP multicast;\n");
    printf("-rl  |can in random sequence| send with random length;\n");
    printf("-rto |can in random sequence| receive will be forced return after specified timeout;\n");
    printf("-rtt |can in random sequence| measure round-trip-time between local and remote hosts;\n");
    printf("-sb  |can in random sequence| send with specified buffer size by setup socket;\n");
    printf("-sf  |can in random sequence| send with stable flow;\n");
    #ifdef _MESSAGE_
    printf("-sp  |can in random sequence| send MessageHeader and MessageBuffer respectively;\n");
    #endif
    printf("-sto |can in random sequence| send will be forced return after specified timeout by setup socket;\n");
    printf("-tcp |can in random sequence| [TCP] mode switch on;\n");
    printf("-ttl |can in random sequence| send with specified time-to-live by setup socket;\n");
    printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");
    printf("For example:\n");
    printf("%s 227.227.227.227 6666 %d %d %d\n", argvs[0].c_str(), DEFAULT_SEND_LENGTH, DEFAULT_SEND_SPEED, DEFAULT_TIMEOUT);
    printf("is legal and valid\n");
    #ifdef _MESSAGE_
    printf("%s 227.227.227.227 6666 %d %d %d -at -bc 0 -bi bond0 -blh -ll -rb 16M -rl -sb 16M -sf -sp -ttl 3\n", argvs[0].c_str(), DEFAULT_SEND_LENGTH, DEFAULT_SEND_SPEED, DEFAULT_TIMEOUT);
    printf("is legal and valid\n");
    printf("%s 227.227.227.227 -at -bc 0 -bi bond0 -blh -ll -rb 16M -rl -sb 16M -sf -sp -ttl 3 6666 %d %d %d\n", argvs[0].c_str(), DEFAULT_SEND_LENGTH, DEFAULT_SEND_SPEED, DEFAULT_TIMEOUT);
    printf("is legal and valid\n");
    #else
    printf("%s 227.227.227.227 6666 -at %d %d %d -bc 0 -bi bond0 -blh -ll -rb 16M -rl 2000-5000 -sb 16M -sf -ttl 3\n", argvs[0].c_str(), DEFAULT_SEND_LENGTH, DEFAULT_SEND_SPEED, DEFAULT_TIMEOUT);
    printf("is legal and valid\n");
    printf("%s 227.227.227.227 -at -bc 0 -bi bond0 -blh -ll -rb 16M -rl 2000-5000 -sb 16M -sf -ttl 3 6666 %d %d %d\n", argvs[0].c_str(), DEFAULT_SEND_LENGTH, DEFAULT_SEND_SPEED, DEFAULT_TIMEOUT);
    printf("is legal and valid\n");        
    #endif
    printf("%s 6666 227.227.227.227 %d %d %d\n", argvs[0].c_str(), DEFAULT_SEND_LENGTH, DEFAULT_SEND_SPEED, DEFAULT_TIMEOUT);
    printf("is illegal and invalid, cause IP and port are not in correct sequence\n");

    if(argc != 1)
    {
        return -1;
    }        	
    else
    {
        printf("======================================================================================================================================================\n");
    }

    return 1;
}

//测试nanosleep函数耗时
void nanosleepTimeConsumption()
{
    clock_gettime(CLOCK_REALTIME, &time_before_sleep);

    nanosleep(NULL, NULL);

    clock_gettime(CLOCK_REALTIME, &time_after_sleep);

    total_time_consumption_sleep = (time_after_sleep.tv_sec - time_before_sleep.tv_sec) * TIME_ACCURACY_SECOND_TO_NANOSECOND + time_after_sleep.tv_nsec - time_before_sleep.tv_nsec;

    printf("Time consumption of nanosleep(NULL, NULL) [%ld]\n", total_time_consumption_sleep);
}
//测试usleep函数耗时
void usleepTimeConsumption()
{
    clock_gettime(CLOCK_REALTIME, &time_before_sleep);

    usleep(1);

    clock_gettime(CLOCK_REALTIME, &time_after_sleep);

    total_time_consumption_sleep = (time_after_sleep.tv_sec - time_before_sleep.tv_sec) * TIME_ACCURACY_SECOND_TO_NANOSECOND + time_after_sleep.tv_nsec - time_before_sleep.tv_nsec;

    printf("Time consumption of usleep(1) [%ld]\n", total_time_consumption_sleep);
}
//一秒钟之内的精确nanosleep函数
void accuracyNanoSleepInOneSecond(const long &prosectSleepNanoSecond)
{
    clock_gettime(CLOCK_REALTIME, &time_before_sleep);

    total_time_consumption_sleep = 0;

    while (1)
    {        
        //纳秒级休眠(当前参数耗时一般为4微秒)
        nanosleep(NULL, NULL);

        clock_gettime(CLOCK_REALTIME, &time_after_sleep);

        total_time_consumption_sleep = (time_after_sleep.tv_sec - time_before_sleep.tv_sec) * TIME_ACCURACY_SECOND_TO_NANOSECOND + time_after_sleep.tv_nsec - time_before_sleep.tv_nsec;

        if (total_time_consumption_sleep >= prosectSleepNanoSecond)
        {
            break;
        }
    }
    // 休眠时间超出预期
    if (total_time_consumption_sleep - prosectSleepNanoSecond >= TIME_ACCURACY_SECOND_TO_NANOSECOND / 2)
    {
        printf("[NetEvaluationClient] in [%s] nanosleep additional time consumption [%ld] detected, in [%s] line [%d]\n", __func__, total_time_consumption_sleep, __FILE__, __LINE__);
    }
}
//将流量字符串转化为实际数值
int stringToByte(const string &source)
{
    int result = 0,
    
        index = 0;

    for (size_t i = 0; i < source.size(); i++)
    {
        if (isNumber(source[i]))
        {
            result *= 10;

            result += source[i] - '0';
        }
        else
        {
            if (source[i] == 't' || source[i] == 'T')
            {
                index = max(index, 4);
            }
            else if (source[i] == 'g' || source[i] == 'G')
            {
                index = max(index, 3);
            }
            else if (source[i] == 'm' || source[i] == 'M')
            {
                index = max(index, 2);
            }
            else if (source[i] == 'k' || source[i] == 'K')
            {
                index = max(index, 1);
            }            
        }
    }

    while(index--)
    {
        result *= 1024;
    }

    return result;
}
//处理原始CPU列表字符串并存入集合
// 【新增】用 netest::parseCpuList 替换原 solveCPUList
void solveCPUList(const string &source, set<int> &destination)
{
    netest::parseCpuList(source, destination);
}

void solveSendLength(const string &source)
{
    min_send_length = numeric_limits<int>::max();

    max_send_length = numeric_limits<int>::min();

    size_t prePosition = 0,

           postPosition = 0;

    string subString;

    do
    {
        postPosition = source.find("-", postPosition);

        if (postPosition == string::npos)
        {
            break;
        }

        subString = source.substr(prePosition, postPosition - prePosition);

        if (isNumber(subString))
        {
            max_send_length = max(max_send_length, stringToInt(subString));

            min_send_length = min(min_send_length, stringToInt(subString));
        }

        postPosition++;

        if (postPosition >= source.length())
        {
            break;
        }

        prePosition = postPosition;        
    }while(1);
    
    //cout << min_send_length << " " << max_send_length << endl;
    //未更新
    if (min_send_length == numeric_limits<int>::max())
    {
        min_send_length = -1;
    }
    //未更新
    if (max_send_length == numeric_limits<int>::min())
    {
        max_send_length = -1;
    }
    //防止出现0
    if (min_send_length < 1)
    {
        min_send_length = 1;
    }
    //防止出现0
    if (max_send_length < 1)
    {
        max_send_length = 1;
    }
    //入参不合法
    if (min_send_length == max_send_length && min_send_length < 2)
    {
        min_send_length = -1;

        max_send_length = -1;
    }
    //不允许上溢
    if (min_send_length > DEFAULT_SEND_LENGTH)
    {
        min_send_length = DEFAULT_SEND_LENGTH;
    }
    //不允许上溢
    if (max_send_length > DEFAULT_SEND_LENGTH)
    {
        max_send_length = DEFAULT_SEND_LENGTH;
    }
}
//设置CPU亲合度|优先级
void setCPUAffinity(const set<int> &source)
{
    //获取逻辑CPU数量
    int cpuAmount = sysconf(_SC_NPROCESSORS_CONF);

    cpu_set_t cpuSet;

    CPU_ZERO(&cpuSet);

    // for(set<int>::iterator it = source.begin(); it != source.end(); it++)
    for (const auto &item : source)
    {
        if (item < cpuAmount)
        {
            CPU_SET(item, &cpuSet);
        }        
    }

    int ret = sched_setaffinity(0, sizeof(cpu_set_t), &cpuSet);

    if (ret < 0)
    {
        printf("[NetEvaluationClient] in [%s], sched_setaffinity failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);
    }
}
//获取当前CPU亲合度|优先级
string getCPUAffinity(const set<int> &source)
{
    //获取逻辑CPU数量
    int cpuAmount = sysconf(_SC_NPROCESSORS_CONF);

    string result = "";

    cpu_set_t cpuSet;

    CPU_ZERO(&cpuSet);    

    int ret = sched_getaffinity(0, sizeof(cpu_set_t), &cpuSet);

    if (ret < 0)
    {
        printf("[NetEvaluationClient] in [%s], sched_getaffinity failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

        return result;
    }

    // for(set<int>::iterator it = source.begin(); it != source.end(); it++)
    for (const auto &item : source)
    {
        if (item < cpuAmount)
        {
            ret = CPU_ISSET(item, &cpuSet);

            if (ret > 0)
            {
                result += "[" + to_string(item) + "]";
            }
        }
    }

    return result;
}

// 【新增】替换原 timeUnits / trafficUnits map
static const char* kTimeUnitNames[] = { "ns", "us", "ms", "s" };

static inline const char* timeUnitName(unsigned char level)
{
    return (level < 4) ? kTimeUnitNames[level] : "unknown";
}

// 【新增】用 netest::parseTimeWithUnit 替换原 stringToTime
int stringToTime(const string &source, unsigned char &level, time_t &destination)
{
    int lv = 0;
    std::int64_t value = 0;
    if (!netest::parseTimeWithUnit(source, lv, value)) {
        return -1;
    }
    level = static_cast<unsigned char>(lv);
    destination = static_cast<time_t>(value);
    return 1;
}

int send_buffer_size = DEFAULT_SOCKET_SEND_BUFFER_SIZE,

    recv_buffer_size = DEFAULT_SOCKET_RECEIVE_BUFFER_SIZE;



vector<string> argvs = vector<string>();

void printVersion()
{
    printf("======================================================================================================================================================\n");

    printf("2025-04-29\n");

    printf("Modify \"-rl\" and \"-rl min_send_length-max_send_length\" compatible for main process\n");

    printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

    printf("2025-04-30\n");

    printf("Add \"-bc\" into main process\n");

    printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

    printf("2025-05-06\n");

    printf("Add \"-v\" \"--v\" \"-version\" \"--version\" into main process\n");

    printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

    printf("2025-05-10\n");

    printf("Add \"timeStamp\" while starting and stoping into main process\n");

    printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

    printf("2025-05-13\n");

    printf("Add \"-1\" for \"timeout\" into main process\n");

    printf("Fix \"total_time_consumption\" fault when Ctrl + C stoping into main process\n");

    printf("Add \"unit\" for send traffic after stoping into main process\n");

    printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

    printf("2025-06-25\n");

    printf("Add \"errstr\" to explain \"errno\" into main process\n");

    printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

    printf("2025-11-21\n");

    printf("Add \"epoll service\" to display transportation status of multicast into associated thread\n");

    printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

    printf("2025-12-01\n");

    printf("Add \"-at\" to make associated thread a optional switch\n");

    printf("Add \"node name\" into display info for associated thread and main process\n");

    printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

    printf("2026-06-05\n");

    printf("Modify default pfint style to \"refresh print\" for display transportation status of multicast at associated thread\n");

    printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

    printf("2026-07-08 18:34:xx\n");

    printf("Add [TCP:Transmission Control Protocol] [RTT:Round-Trip Time] [Packet Loss Rate] test capability into main process\n");

    printf("Add [UDP:User Data-program Protocol] [RTT:Round-Trip Time] test capability into main process\n");

    printf("======================================================================================================================================================\n");

    printf("2026-07-16 16:56:xx\n");

    printf("Add [TCP:Transmission Control Protocol] [Connection Setup Time] test capability into main process\n");

    printf("======================================================================================================================================================\n");

    printf("202x-xx-xx\n");

    printf("Add [TCP:Transmission Control Protocol]-[Connectivity Robustness]-[Connection Setup Time]-[CPS:Connections Per Second]-[Bi-Transmission Delay]-[Transmission Throughput]-[Retransmission Rate]-[Transmission Jitter]-[Transmission Valid Rate] test capability into main process\n");

    printf("[Transmission Valid Rate] = (total transmission length - real reach packet length) / total transmission length * 100%%\n");

    printf("======================================================================================================================================================\n");

    printf("%-17s [process name]\n", argvs[0].c_str());

    printf("%-17s [compile date]\n", __DATE__);

    printf("%-17s [compile time]\n", __TIME__);

    printf("%-17s [license]\n", "Apache-2.0");

    printf("%-17s [source]\n", "https://github.com/XinYang1065897989/netE");

    printf("Copyright (c) 2026 XinYang1065897989\n");

    printf("======================================================================================================================================================\n");

    exit(0);
}

SpecificProtocol requestSpecificProtocol,

                 respondSpecificProtocol;

// netEC.cxx —— 完整替换
struct AssociatedContext {
    netest::RxHandler        onRx;            // 收到请求报文
    netest::TxHandler        onTx;            // 成功回写响应报文
    SpecificProtocol*        respondProtocol; // 服务端响应体（线程独占）
};

void* associatedServer(void* arg)
{
    AssociatedContext* ctx = static_cast<AssociatedContext*>(arg);
    if (ctx == NULL || ctx->respondProtocol == NULL) {
        printf("[AssociatedServer] invalid context\n");
        return (void*)0;
    }

    int associatedListenSockFd = TCPServerInitialization(
        executeMode == Protocol::TCP ? targetPort + 1 : targetPort);
    if (associatedListenSockFd < 0) {
        printf("[AssociatedServer] TCPServerInitialization failed\n");
        return (void*)0;
    }

    int associatedEpollSockFd = epollInitialization(associatedListenSockFd);
    if (associatedEpollSockFd < 0) {
        close(associatedListenSockFd);
        return (void*)0;
    }

    struct epoll_event epollSet[MAX_EPOLL_EVENTS_PER_WAIT];
    int triggeredAmount = 0;

    map<int/*socket file descriptior*/, string/*IPAddress*/>sourceIPAddresses = map<int, string>();
    string nowTimeStamp;

    // 【修改点 P2-a】cout -> printf，避免与主线程 printf 混用
    printf("\033[s");
    fflush(stdout);

    while (g_stop == 0) {
        printf("\033[u\033[J\033[s");

        triggeredAmount = epoll_wait(associatedEpollSockFd, 
                                     epollSet, 
                                     MAX_EPOLL_EVENTS_PER_WAIT,
                                     DEFAULT_EPOLL_WAIT_TIMEOUT);
        if (triggeredAmount == 0) {
            continue;
        }
        if (triggeredAmount < 0) {
            if (errno == EINTR) continue;
            getNowTimeStamp(nowTimeStamp);
            printf("[%s] [AssociatedServer] epoll_wait failed, errno [%d], errstr [%s]\n",
                   nowTimeStamp.c_str(), errno, strerror(errno));
            break;
        }

        for (int i = 0; i < triggeredAmount; ++i) {
            // ---------- 1. 新连接 ----------
            if (epollSet[i].data.fd == associatedListenSockFd) {
                while (1) {
                    struct sockaddr_in peerAddr;
                    socklen_t peerLen = sizeof(peerAddr);
                    bzero(&peerAddr, sizeof(peerAddr));
                    int clientFd = accept(associatedListenSockFd,
                                          (struct sockaddr*)&peerAddr, &peerLen);
                    if (clientFd < 0) {
                        if (errno == EAGAIN || errno == EWOULDBLOCK) break;
                        continue;
                    }
                    if (setNonBlock(clientFd) < 0) { close(clientFd); continue; }

                    struct epoll_event ev;
                    bzero(&ev, sizeof(ev));
                    ev.events  = EPOLLIN | EPOLLET;
                    ev.data.fd = clientFd;
                    if (epoll_ctl(associatedEpollSockFd, EPOLL_CTL_ADD, clientFd, &ev) < 0) {
                        close(clientFd);
                        continue;
                    }
                    // 【修改点 1】用 inetNtoP 替代 inet_ntoa（线程安全）
                    char ipBuf[INET_ADDRSTRLEN] = {0};
                    netest::inetNtoP(peerAddr.sin_addr.s_addr, ipBuf, sizeof(ipBuf));
                    sourceIPAddresses[clientFd] = ipBuf;
                }
                continue;
            }

                        // ---------- 2. 已连接客户端 ----------
            int requestFd = epollSet[i].data.fd;
            uint32_t ev = epollSet[i].events;

            string sourceIPAddress = sourceIPAddresses[requestFd];
            string sourceNodeName;
            getHostNamebyIPAddress(sourceNodeName, sourceIPAddress);

            // ---------- 2.1 EPOLLERR：直接关闭，数据无意义 ----------
            if (ev & EPOLLERR) {
                epoll_ctl(associatedEpollSockFd, EPOLL_CTL_DEL, requestFd, NULL);
                close(requestFd);
                sourceIPAddresses.erase(requestFd);
                continue;
            }

            // ---------- 2.2 EPOLLIN：先读数据，即使同时有 RDHUP ----------
            if (ev & EPOLLIN) {
                // 【重构】readAll / writeAll 使用 ssize_t + errno 语义
                //   返回值 == 期望字节数 且 errno == 0     → 完整完成
                //   返回值 < 期望 或 errno != 0            → 部分完成 / 超时 / 关闭
                //   返回值 < 0                             → 系统错误
                SpecificProtocol request;
                ssize_t n = readAll(requestFd, &request, sizeof(request));

                if (n < 0) {
                    printf("[AssociatedServer] readAll failed: %s\n", strerror(errno));
                    epoll_ctl(associatedEpollSockFd, EPOLL_CTL_DEL, requestFd, NULL);
                    close(requestFd);
                    sourceIPAddresses.erase(requestFd);
                    continue;
                }
                if (n != static_cast<ssize_t>(sizeof(request)) || errno != 0) {
                    printf("[AssociatedServer] readAll incomplete: %s (read %zd/%zu)\n",
                           strerror(errno), n, sizeof(request));
                    epoll_ctl(associatedEpollSockFd, EPOLL_CTL_DEL, requestFd, NULL);
                    close(requestFd);
                    sourceIPAddresses.erase(requestFd);
                    continue;
                }

                // 完整读完，构造 PeerEndpoint 供 onRx / onTx 使用
                netest::PeerEndpoint peer(sourceIPAddress, sourceNodeName, 0);

                if (ctx->onRx) {
                    netest::RxDatagram dg(&request, static_cast<std::size_t>(n),
                                          netest::nowMonotonicNs());
                    ctx->onRx(peer, dg);
                }

                ctx->respondProtocol->timeClock = time(NULL);
                ssize_t w = writeAll(requestFd, ctx->respondProtocol,
                                     sizeof(*ctx->respondProtocol));
                if (w != static_cast<ssize_t>(sizeof(*ctx->respondProtocol)) || errno != 0) {
                    printf("[AssociatedServer] writeAll failed: %s (wrote %zd/%zu)\n",
                           strerror(errno), w, sizeof(*ctx->respondProtocol));
                    epoll_ctl(associatedEpollSockFd, EPOLL_CTL_DEL, requestFd, NULL);
                    close(requestFd);
                    sourceIPAddresses.erase(requestFd);
                    continue;
                }

                if (ctx->onTx) {
                    ctx->onTx(peer, static_cast<std::size_t>(w));
                }

                struct epoll_event ev2;
                bzero(&ev2, sizeof(ev2));
                ev2.data.fd = requestFd;
                ev2.events  = EPOLLIN | EPOLLET;
                epoll_ctl(associatedEpollSockFd, EPOLL_CTL_MOD, requestFd, &ev2);
            }

            // ---------- 2.3 EPOLLHUP | EPOLLRDHUP：数据读完后再关闭 ----------
            if (ev & (EPOLLHUP | EPOLLRDHUP)) {
                epoll_ctl(associatedEpollSockFd, EPOLL_CTL_DEL, requestFd, NULL);
                close(requestFd);
                sourceIPAddresses.erase(requestFd);
                continue;
            }
        }
        fflush(stdout);
    }

    // 【修改点 4】退出时关闭 epoll fd，避免泄漏
    close(associatedEpollSockFd);
    close(associatedListenSockFd);
    return (void*)0;
}

void onSignal(int /*sig*/)
{
    g_stop = 1;
}

int main(int argc, char **argv)
{
    // 【修改点 1】信号处理改为 async-signal-safe
    signal(SIGINT,  onSignal);
    signal(SIGTERM, onSignal);

    solidArguments.insert("-at");
    solidArguments.insert("-bc");
    solidArguments.insert("-bi");
    solidArguments.insert("-blh");
    solidArguments.insert("-cst");
    solidArguments.insert("-icmp");
    solidArguments.insert("-ip");
    solidArguments.insert("-ll");
    solidArguments.insert("-port");
    solidArguments.insert("-rb");
    solidArguments.insert("-rl");
    solidArguments.insert("-rto");
    solidArguments.insert("-rtt");
    solidArguments.insert("-sb");
    solidArguments.insert("-sf");
    #ifdef _MESSAGE_
    solidArguments.insert("-sp");
    #endif
    solidArguments.insert("-sto");
    solidArguments.insert("-tcp");
    solidArguments.insert("-ttl");

    string preArgument = "",

           postArgument = "";

    for (int i = 0; i < argc; i++)
    {
        preArgument = argv[i];

        if (i + 1 < argc)
        {
            postArgument = argv[i + 1];
        }
        else
        {
            postArgument = "";
        }

        if (preArgument == "-at")
        {
            isAssociatedThread = true;
        }
        else if (preArgument == "-bc")
        {
            //参数设置错误
            if (solidArguments.find(postArgument) != solidArguments.end())
            {
                continue;
            }

            rawBindCPUArgument = postArgument;

            if (!endsWith(postArgument, ","))
            {
                postArgument.push_back(',');
            }

            solveCPUList(postArgument, bindCPUList);               

            i++;
        }
        else if (preArgument == "-bi")
        {
            //参数设置错误
            if (solidArguments.find(postArgument) != solidArguments.end())
            {
                continue;
            }
            //网卡名不为空
            if (!postArgument.empty() && postArgument != "")
            {
                isBindInterface = true;

                interfaceName = postArgument;

                i++;
            }   
            else
            {
                isBindInterface = false;

                printf("[NetEvaluationClient] in [%s], interfaceName is [NULL], [-bi] parameter is not effective, in [%s] line [%d]\n", __func__, __FILE__, __LINE__);
            }                     
        }
        else if (preArgument == "-blh")
        {
            isBindLocalHost = true;
        }
        else if (preArgument == "-cst")
        {
            // 启用参数时尝试每秒建立 100 次连接[默认]
            connectionPerSecond = 100;
            //参数设置错误
            if (solidArguments.find(postArgument) != solidArguments.end())
            {
                continue;
            }
            else if (!postArgument.empty())
            {
                // 启用参数指定每秒建立的连接数
                connectionPerSecond = stringToInt(postArgument);
            }                        
        }
        else if (preArgument == "-h" || preArgument == "--help")
        {
            printPrompt(argc, argvs);

            exit(1);
        }
        // ICMP 协议位于 IP 层, 需要目的 IP 地址, 无端口概念
        else if (preArgument == "-icmp")
        {
            executeMode = Protocol::ICMP;
        }
        else if (preArgument == "-ip")
        {
            //参数设置错误
            if (solidArguments.find(postArgument) != solidArguments.end())
            {
                continue;
            }

            if (isValidIPAddress(postArgument))
            {
                UDPTargetIPAddress = postArgument;

                TCPTargetIPAddress = postArgument;

                ICMPTargetIPAddress = postArgument;

                i++;
            }
        }
        //允许本节点接收本节点发出的组播
        else if (preArgument == "-ll")
        {
            isLocalLoop = true;
        }
        else if (preArgument == "-port")
        {
            //参数设置错误
            if (solidArguments.find(postArgument) != solidArguments.end())
            {
                continue;
            }

            targetPort = stringToInt(postArgument);

            i++;            
        }
        //设置接收缓冲区大小        
        else if (preArgument == "-rb")
        {           
            //参数设置错误
            if (solidArguments.find(postArgument) != solidArguments.end())
            {
                continue;
            }

            if (isNumber(postArgument))
            {
                isReceiveBuffer = true;

                recv_buffer_size = stringToByte(postArgument);

                if (recv_buffer_size < 1024)
                {
                    recv_buffer_size = 1024;
                }

                i++;
            }            
        }
        //随机长度random_length
        else if (preArgument == "-rl")
        {
            isRandomLength = true;
            //参数设置错误
            if (solidArguments.find(postArgument) != solidArguments.end())
            {
                continue;
            }
            //参数合法
            if (postArgument.find("-") != string::npos)
            {
                rawRandomLengthArgument = postArgument;

                if (!endsWith(postArgument, "-"))
                {
                    postArgument.push_back('-');
                }

                solveSendLength(postArgument);

                i++;
            }
        }
        else if (preArgument == "-rto")
        {
            isReceiveTimeout = true;
            //参数设置错误
            if (solidArguments.find(postArgument) != solidArguments.end())
            {
                continue;
            }

            stringToTime(postArgument, receiveTimeoutLevel, receiveTimeout);
        }
        else if (preArgument == "-rtt")
        {
            isRoundTripTime = true;
        }
        //设置发送缓冲区大小
        else if (preArgument == "-sb")
        {
            //参数设置错误
            if (solidArguments.find(postArgument) != solidArguments.end())
            {
                continue;
            }               
            
            if (isNumber(postArgument))
            {
                isSendBuffer = true;

                send_buffer_size = stringToByte(postArgument);

                if (send_buffer_size < 1024)
                {
                    send_buffer_size = 1024;
                }                

                i++;
            }             
        }
        else if (preArgument == "-sf")
        {
            isStableFlow = true;
        }       
        #ifdef _MESSAGE_
        //split message
        else if (preArgument == "-sp")
        {
            isSplitMessage = true;
        }                
        #endif
        // send timeout
        else if (preArgument == "-sto")
        {
            isSendTimeout = true;
            //参数设置错误
            if (solidArguments.find(postArgument) != solidArguments.end())
            {
                continue;
            }

            stringToTime(postArgument, sendTimeoutLevel, sendTimeout);
        }
        else if (preArgument == "-tcp")
        {
            executeMode = Protocol::TCP;
        }
        else if (preArgument == "-ttl")
        {
            //参数设置错误
            if (solidArguments.find(postArgument) != solidArguments.end())
            {
                continue;
            }   

            if (isNumber(postArgument))
            {
                timeToLive = stringToInt(postArgument);

                if (timeToLive < 1)
                {
                    timeToLive = 1;
                }
                //跳过postArgument
                i++;
            }
        }
        else if (preArgument.find("-v") != string::npos || preArgument.find("version") != string::npos)
        {
            printVersion();
        }
        else
        {
            argvs.push_back(argv[i]);
        }    
    }

    argc = argvs.size();

    int clientSocketFileDescriptor,

        ret;

    struct sockaddr_in multicastSendSocketAddressIn,
    
                       multicastReceiveSocketAddressIn,
                       
                       ICMPSendSocketAddressIn,
                       
                       ICMPReceiveSocketAddressIn;

    socklen_t multicastSendSocketAddressInLength = sizeof(multicastSendSocketAddressIn),
    
              multicastReceiveSocketAddressInLength = sizeof(multicastReceiveSocketAddressIn),
              
              ICMPSendSocketAddressInLength = sizeof(ICMPSendSocketAddressIn),
              
              ICMPReceiveSocketAddressInLength = sizeof(ICMPReceiveSocketAddressIn);
              
    // 【修改点 2】用 find 替代 operator[]，避免未知 key 插入空串
    //   【P0 修复】protocolReflection 的 key 类型是 Protocol，不是 unsigned char
    {
        map<Protocol, string>::const_iterator it = protocolReflection.find(executeMode);
        if (it == protocolReflection.end())
        {
            printf("[NetEvaluationClient] in [%s] invalid protocol [%u], in [%s] line [%d]\n",
                   __func__, toIpProto(executeMode), __FILE__, __LINE__);
            return -1;
        }
        protocolName = it->second;
    }

    struct protoent *protocol = getprotobyname(protocolName.c_str());

    if (protocol == NULL)
    {
        printf("[NetEvaluationClient] in [%s] invalid protocol [%u:%s], in [%s] line [%d]\n", __func__, toIpProto(executeMode), protocolName.c_str(), __FILE__, __LINE__);

        return -1;
    }
    // 连接建立测试仅限于 TCP
    if (connectionPerSecond > 0 && executeMode != Protocol::TCP)
    {
        printf("[NetEvaluationClient] in [%s] connection setup time test is only for [%s], in [%s] line [%d]\n", __func__, protocolName.c_str(), __FILE__, __LINE__);

        executeMode = Protocol::TCP;
    }

    if (argc == 1)
    {
        printPrompt(argc, argvs);
    }
    // UDP
    if (executeMode == Protocol::UDP)
    {
        if (argc > 1)
        {
            if(argc != 6)
            {
                printPrompt(argc, argvs);

                exit (-1);
            }
            else
            {
                for (const auto &item : argvs)
                {
                    if (!isNumber(item) && item != *argvs.begin() && !isValidIPAddress(item))
                    {
                        printPrompt(argc, argvs);

                        exit (-1);
                    }
                }

                UDPTargetIPAddress = argvs[1];

                targetPort = stringToInt(argvs[2]);
            }
        }
        // 初始化 UDP 套接字
        clientSocketFileDescriptor = UDPClientInitialization(UDPTargetIPAddress, targetPort, multicastSendSocketAddressIn);

        if (clientSocketFileDescriptor < 0)
        {
            printf("[NetEvaluationClient] in [%s] create [%s] socket failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, protocolName.c_str(), clientSocketFileDescriptor, errno, strerror(errno), __FILE__, __LINE__);

            exit(-1);
        }
    }
    // TCP
    else if (executeMode == Protocol::TCP)
    {
        // // 测试 TCP 连接建立[性能]
        // if (connectionPerSecond > 0)
        // {
        //     // 并不初始化客户端, 减少连接建立测试额外因素干扰
        // }
        // else
        // {
        //     // 初始化 TCP 套接字
        //     clientSocketFileDescriptor = TCPClientInitialization(TCPTargetIPAddress, targetPort);
        // }

        // 初始化 TCP 套接字
        clientSocketFileDescriptor = TCPClientInitialization(TCPTargetIPAddress, targetPort);

        if (clientSocketFileDescriptor < 0)
        {
            printf("[NetEvaluationClient] in [%s] create [%s] socket failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, protocolName.c_str(), clientSocketFileDescriptor, errno, strerror(errno), __FILE__, __LINE__);

            exit(-1);
        }
    }
    // ICMP
    else if (executeMode == Protocol::ICMP)
    {
        clientSocketFileDescriptor = ICMPInitialization(ICMPTargetIPAddress, ICMPSendSocketAddressIn);

        if (clientSocketFileDescriptor < 0)
        {
            printf("[NetEvaluationClient] in [%s] create [%s] socket failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, protocolName.c_str(), clientSocketFileDescriptor, errno, strerror(errno), __FILE__, __LINE__);

            exit(-1);
        }
        // ICMP 没有服务端概念, 测试时强制开启 RTT 选项, 否则测试可能蜕变为网络攻击, 后续考虑 -icmp 和 -rtt 分离
        if (!isRoundTripTime)
        {
            printf("[NetEvaluationClient] in [%s] default [RTT] option is necessary for [%s] protocol, in [%s] line [%d]\n", __func__, protocolName.c_str(), __FILE__, __LINE__);

            isRoundTripTime = true;
        }        
    }
    // 绑定本机地址相关
    if (isBindLocalHost)
    {
        if (executeMode != Protocol::UDP)
        {
            printf("======================================================================================================================================================\n");

            printf("[NetEvaluationClient] in [%s] no need to bind local host without [UDP] protocol, in [%s] line [%d]\n", __func__, __FILE__, __LINE__);

            isBindLocalHost = false;
        }
        else
        {
            int opt = 1;
            //只有绑定本机IP地址时需要保证IP地址可复用
            ret = setsockopt(clientSocketFileDescriptor, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

            if (ret < 0)
            {
                printf("[NetEvaluationClient] in [%s], setsockopt SO_REUSEADDR failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

                return -7;
            }

            struct hostent *hostentPointer;

            char hostname[128];

            bzero(&hostname, sizeof(hostname));

            gethostname(hostname, sizeof(hostname));

            hostentPointer = gethostbyname(hostname);

            if (hostentPointer == NULL)
            {            
                printf("[NetEvaluationClient] in [%s] gethostbyname failed, ret [%d], errno [%d], errstr [%s], in [%s], line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);
                return -8;
            }

            struct sockaddr_in multicastBindLocalHostSocketAddressIn;

            multicastBindLocalHostSocketAddressIn.sin_family = AF_INET;

            bcopy((char*)hostentPointer->h_addr, (char*)&multicastBindLocalHostSocketAddressIn.sin_addr, hostentPointer->h_length);

            multicastBindLocalHostSocketAddressIn.sin_port = htons(targetPort);
            // 3、绑定多播组端口 bind
            ret = bind(clientSocketFileDescriptor, (struct sockaddr*)&multicastBindLocalHostSocketAddressIn, sizeof(multicastBindLocalHostSocketAddressIn));

            if (ret < 0)
            {
                printf("[NetEvaluationClient] in [%s] bind failed, ret [%d], errno [%d], errstr [%s], in [%s], line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

                return -9;        
            }        
            else if (isAssociatedThread)
            {
                respondSpecificProtocol.isBindLocalHost = true;
            }
        }        
    }
    // 设置本地回环 UDP only
    if (executeMode != Protocol::UDP && isLocalLoop)
    {
        printf("======================================================================================================================================================\n");

        printf("[NetEvaluationClient] in [%s] no local loop option without [UDP] protocol, in [%s] line [%d]\n", __func__, __FILE__, __LINE__);

        isLocalLoop = false;
    }
    // 当前存在的问题: 不设置 -ll 组播也能本机收发
    else if (executeMode == Protocol::UDP && !isLocalLoop)
    {
        unsigned char noLoopBack = 0;

        ret = setsockopt(clientSocketFileDescriptor, IPPROTO_IP, IP_MULTICAST_LOOP, &noLoopBack, sizeof(noLoopBack));

        if(ret < 0)
        {
            printf("[NetEvaluationClient] in [%s], setsockopt IP_MULTICAST_LOOP failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

            return -3;
        }
        else if (isAssociatedThread)
        {
            respondSpecificProtocol.isLocalLoop = true;
        }
    }
    // 设置 TTL
    if (timeToLive > 1)
    {
        int IPTimeToLive = 0,
        
            multicastTimeToLive = 0;

        socklen_t timeToLiveScale = sizeof(int);

        if (executeMode == Protocol::UDP)
        {
            // 多播场景下必须使用 IP_MULTICAST_TTL
            // 不能使用 IP_TTL 代替
            // 以 UDP 方式启动时
            // 为套接字同时设置 IP 与 MULTICAST 的 TTL 值
            ret = setsockopt(clientSocketFileDescriptor, IPPROTO_IP, IP_MULTICAST_TTL, &timeToLive, timeToLiveScale);

            if(ret < 0)
            {
                printf("[NetEvaluationClient] in [%s] setsockopt [IPPROTO_IP-IP_MULTICAST_TTL] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

                return -4;
            }

            ret = getsockopt(clientSocketFileDescriptor, IPPROTO_IP, IP_MULTICAST_TTL, &multicastTimeToLive, &timeToLiveScale);

            if(ret < 0)
            {
                printf("[NetEvaluationClient] in [%s] getsockopt [IPPROTO_IP-IP_MULTICAST_TTL] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

                return -4;
            }

            if (multicastTimeToLive != timeToLive)
            {
                printf("[NetEvaluationClient] in [%s] setsockopt [IP_MULTICAST_TTL] failed, expect [%d], actual [%d], in [%s] line [%d]\n", __func__, timeToLive, multicastTimeToLive, __FILE__, __LINE__);

                return -4;
            }
            else if (isAssociatedThread)
            {
                respondSpecificProtocol.timeToLive = timeToLive;
            }
        }
        //
        ret = setsockopt(clientSocketFileDescriptor, IPPROTO_IP, IP_TTL, &timeToLive, timeToLiveScale);

        if(ret < 0)
        {
            printf("[NetEvaluationClient] in [%s] setsockopt [IPPROTO_IP-IP_TTL] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

            return -4;
        }

        ret = getsockopt(clientSocketFileDescriptor, IPPROTO_IP, IP_TTL, &IPTimeToLive, &timeToLiveScale);

        if(ret < 0)
        {
            printf("[NetEvaluationClient] in [%s] getsockopt [IPPROTO_IP-IP_TTL] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

            return -4;
        }
                
        if (IPTimeToLive != timeToLive)
        {
            printf("[NetEvaluationClient] in [%s] setsockopt [IP_TTL] failed, expect [%d], actual [%d], in [%s] line [%d]\n", __func__, timeToLive, IPTimeToLive, __FILE__, __LINE__);

            return -4;
        }
        else if (isAssociatedThread)
        {
            respondSpecificProtocol.timeToLive = timeToLive;
        }
    }

    ret = setsockopt(clientSocketFileDescriptor, SOL_SOCKET, SO_SNDBUF, &send_buffer_size, sizeof(send_buffer_size));

    if (ret < 0)
    {
        printf("[NetEvaluationClient] in [%s] setsockopt SO_SNDBUF failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);
    }
    else if (isAssociatedThread)
    {
        respondSpecificProtocol.sendBufferSize = send_buffer_size;
    }

    ret = setsockopt(clientSocketFileDescriptor, SOL_SOCKET, SO_RCVBUF, &recv_buffer_size, sizeof(recv_buffer_size));

    if (ret < 0)
    {
        printf("[NetEvaluationClient] in [%s] setsockopt SO_RCVBUF failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);
    }
    else if (isAssociatedThread)
    {
        respondSpecificProtocol.receiveBufferSize = recv_buffer_size;
    }

    if (bindCPUList.size() > 0)
    {
        setCPUAffinity(bindCPUList);

        if (isAssociatedThread)
        {
            respondSpecificProtocol.isBindCore = true;
        }
    }

    if (isBindInterface)
    {
        ret = bindInterface(clientSocketFileDescriptor, interfaceName);

        if (ret < 0)
        {
            printf("[EpollService] in [%s] bindInterface [%s] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, interfaceName.c_str(), ret, errno, strerror(errno), __FILE__, __LINE__);

            isBindInterface = false;
        }
        else if (isAssociatedThread)
        {
            respondSpecificProtocol.isBindInterface = true;
        }
    }

    if (isSendTimeout)
    {
        struct timeval timeoutValue;

        ret = timevalConversion(3, sendTimeout, timeoutValue);

        ret = setsockopt(clientSocketFileDescriptor, SOL_SOCKET, SO_SNDTIMEO, &timeoutValue, sizeof(timeoutValue));

        if (ret < 0)
        {
            printf("[EpollService] in [%s] setsockopt [SO_SNDTIMEO] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

            return ret;
        }
    }

    if (isReceiveTimeout)
    {
        struct timeval timeoutValue;

        ret = timevalConversion(3, receiveTimeout, timeoutValue);

        ret = setsockopt(clientSocketFileDescriptor, SOL_SOCKET, SO_RCVTIMEO, &timeoutValue, sizeof(timeoutValue));

        if (ret < 0)
        {
            printf("[EpollService] in [%s] setsockopt [SO_SNDTIMEO] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

            return ret;
        }
    }

    send_length = argc == 1 ? DEFAULT_SEND_LENGTH : atoi(argvs[3].c_str());

    if (send_length > MAX_SEND_LENGTH)
    {
        send_length = MAX_SEND_LENGTH;
    }

    if (isRandomLength)
    {
        if (max_send_length == -1 || min_send_length == -1)
        {
            min_send_length = 1;

            max_send_length = send_length;
        }
        else
        {
            isSetRandomLengthRange = true;

            if (min_send_length == max_send_length)
            {
                min_send_length = 1;
            }
        }

        if (isAssociatedThread)
        {
            respondSpecificProtocol.isRandomLength = true;
        }
    }
    else
    {
        min_send_length = send_length;

        max_send_length = send_length;
    }

    recv_length = argc == 1 ? DEFAULT_RECV_LENGTH : atoi(argvs[3].c_str());

    if (recv_length > DEFAULT_SEND_LENGTH)
    {
        recv_length = DEFAULT_SEND_LENGTH;
    }

	send_speed = argc == 1 ? DEFAULT_SEND_SPEED : atoi(argvs[4].c_str());

    if(send_speed <= 0)
	{
		printf("send_speed [%d] error, has been corrected as [1]\n", send_speed);
		send_speed = 1;
	}
    else if (send_speed > 10000)
    {   
        size_t send_flow_size_t;

        if (isSetRandomLengthRange)
        {
            send_flow_size_t = max_send_length * send_speed;
        }
        else
        {
            send_flow_size_t = send_length * send_speed;
        }

        if (send_flow_size_t >= MAX_SEND_SPEED)
        {
            printf("[NetEvaluationClient] in order to maintain system stability, send_speed [%d] would be limited as [10000]\n", send_speed);

            send_speed = 10000;
        }   
    }

    if (connectionPerSecond > 0)
    {
        //时间片(将1秒钟切分为若干个时间片,具体数量由入参吞吐量决定)
        time_slice = TIME_ACCURACY_SECOND_TO_NANOSECOND / connectionPerSecond;
    }
    else
    {
        //时间片(将1秒钟切分为若干个时间片,具体数量由入参吞吐量决定)
        time_slice = TIME_ACCURACY_SECOND_TO_NANOSECOND / send_speed;
    }

	timeout = argc == 1 ? DEFAULT_TIMEOUT : atoi(argvs[5].c_str());

    prospectSendAmount = send_speed * timeout;

    if (connectionPerSecond > 0)
    {
        prospectSetupAmount = connectionPerSecond * timeout;
    }

    if (isAssociatedThread)
    {
        respondSpecificProtocol.timeout = timeout;

        respondSpecificProtocol.prospectTransportAmount = prospectSendAmount;
    }

    printf("======================================================================================================================================================\n");

    string nowTimeStamp = "";

    getNowTimeStamp(nowTimeStamp);

    if (executeMode == Protocol::UDP)
    {
        printf("[%s] %s start with [%s] broadcast address [%s] port [%d] send_length [%d] send_speed [%d] timeout [%ld]\n", 
            nowTimeStamp.c_str(),
            argvs[0].c_str(),
            protocolName.c_str(),
            UDPTargetIPAddress.c_str(),
		    // (argc == 1 ? "227.227.227.227" : argvs[1].c_str()),
		    targetPort,
		    send_length,
		    send_speed,
		    timeout);
    }
    else if (executeMode == Protocol::TCP)
    {
        printf("[%s] %s start with [%s] address [%s] port [%d] send_length [%d] send_speed [%d] timeout [%ld]\n", 
            nowTimeStamp.c_str(),
            argvs[0].c_str(),
            protocolName.c_str(),
            TCPTargetIPAddress.c_str(),
		    targetPort,
		    send_length,
		    send_speed,
		    timeout);
    }
    else if (executeMode == Protocol::ICMP)
    {
        printf("[%s] %s start with [%s] address [%s] send_length [%d] send_speed [%d] timeout [%ld]\n", 
            nowTimeStamp.c_str(),
            argvs[0].c_str(),
            protocolName.c_str(),
            ICMPTargetIPAddress.c_str(),
		    send_length,
		    send_speed,
		    timeout);
    }

    if (isAssociatedThread)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");
        printf("-at, [AssociatedThread] create associated thread to display info(s) during every second(s)\n");
    }

    if (bindCPUList.size() > 0)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");       

        string setCPUs = getCPUAffinity(bindCPUList);

        printf("-bc %s, [BindCPUCore] bind CPU core(s) %s before send UDP multicast\n", rawBindCPUArgument.c_str(), setCPUs.c_str());             
    }

    if (isBindInterface)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");
        printf("-bi %s, [BindInterface] bind interface before send UDP multicast\n", interfaceName.c_str());
    }

    if (isBindLocalHost)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");
        printf("-blh, [BindLocalHost] bind local host address before send UDP multicast\n");
    }

    if (connectionPerSecond > 0)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");
        printf("-cst %d, [ConnectionSetupTime] evaluate connection setup time consumption with [%d] connection setup per second\n", connectionPerSecond, connectionPerSecond);
    }
    // UDP only
    if (isLocalLoop)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");
        printf("-ll, [LocalLoop] send UDP multicast to local host\n");
    }

    if (isReceiveBuffer)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");
        printf("-rb, [ReceiveBuffer] set prospect socket receive buffer size of socket with [%d] before send UDP multicast\n", recv_buffer_size);
    }

    if (isRandomLength)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");
        if (isSetRandomLengthRange)
        {
            printf("-rl %s, [RandomLength] send UDP multicast with random length between [%d] and [%d]\n", rawRandomLengthArgument.c_str(), min_send_length, max_send_length);
        }
        else
        {
            printf("-rl, [RandomLength] send UDP multicast with random length\n");
        }
    }

    if (isSendTimeout)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

        // 【修改点】用 timeUnitName() 替代已删除的 timeUnits map
        printf("-sto %ld%s, [SendTimeout] send will terminate after specified timeout [%ld%s]\n",
               sendTimeout, timeUnitName(sendTimeoutLevel),
               sendTimeout, timeUnitName(sendTimeoutLevel));
    }

    if (isReceiveTimeout)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

        // 【修改点】用 timeUnitName() 替代已删除的 timeUnits map
        printf("-rto %ld%s, [ReceiveTimeout] receive will terminate after specified timeout [%ld%s]\n",
               receiveTimeout, timeUnitName(receiveTimeoutLevel),
               receiveTimeout, timeUnitName(receiveTimeoutLevel));
    }

    if (isRoundTripTime)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

        printf("-rtt, [RoundTripTime] test round trip time with [%s]\n", protocolName.c_str());
    }

    if (isSendBuffer)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");
        printf("-sb, [SendBuffer] set prospect socket send buffer size of socket with [%d] before send UDP multicast\n", send_buffer_size);
    }

    if (isStableFlow)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");
        printf("-sf, [StableFlow] send UDP multicast with stable flow\n");        
    }

    #ifdef _MESSAGE_
    if (isSplitMessage)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");
        printf("-sp, [SplitMessage] send MessageHeader and MessageBuffer respectively\n");
    }
    #endif

    if (timeToLive > 1)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");
        // 后续区分协议打印
        printf("-ttl %d, [TimeToLive] send [%s] with prospect time-to-live %d\n", timeToLive, protocolName.c_str(), timeToLive);
    }

	printf("======================================================================================================================================================\n");

    #ifdef _CPLUSPLUS11_
    clock_gettime(CLOCK_REALTIME, &time_begin);
    //当发送量相当大时,获取时间间隔将会成为耗时瓶颈,因此计算时间间隔后,直接用总耗时来衡量每秒发送消息的数量
    // nanosleep()函数本身的耗时不小于60微秒
    // clock_gettime()函数本身的耗时不小于60纳秒
    // clock_gettime(CLOCK_REALTIME, &time_before_slice);
    // nanosleep(&time_sleep_slice, NULL);

    // cout << min_send_length << " " << max_send_length << endl;

    uniform_int_distribution<> dis(min_send_length, max_send_length);

    // uniform_int_distribution<> dis(1, send_length);
    #endif

    // ===== 【修改点 3】Stats 初始化 + 回调注册 =====
    netest::Stats stats;
    stats.startClock();

    netest::TxHandler onTx =
        [&stats](const netest::PeerEndpoint& peer, std::size_t bytes) {
            stats.onTx(peer, bytes);
        };
    netest::RxHandler onRx =
        [&stats](const netest::PeerEndpoint& peer, const netest::RxDatagram& dg) {
            stats.onRx(peer, dg);
        };
    netest::ConnectHandler onConnect =
        [&stats](const netest::PeerEndpoint& peer, std::int64_t durationNs, bool ok) {
            stats.onConnect(peer, durationNs, ok);
        };

    // ===== 【修改点 4】启动孪生线程时传入 AssociatedContext =====
    AssociatedContext assocCtx;
    assocCtx.onRx = onRx;
    assocCtx.onTx = onTx;
    assocCtx.respondProtocol = &respondSpecificProtocol;

    pthread_t associatedServerPthread;
    bool associatedThreadStarted = false;

    if (isAssociatedThread) {
        // 【修改点 P2】检查 pthread_create 返回值
        int createRet = pthread_create(&associatedServerPthread, NULL,
                                       associatedServer, &assocCtx);
        if (createRet != 0) {
            printf("[NetEvaluationClient] in [%s] pthread_create failed, ret [%d], errstr [%s], in [%s] line [%d]\n",
                   __func__, createRet, strerror(createRet), __FILE__, __LINE__);
            isAssociatedThread = false;
        } else {
            associatedThreadStarted = true;
        }
    }

    // ===== 【修改点 5】CST 测试接入 onConnect =====
    if (connectionPerSecond > 0) {
        // 关闭启动时建立的连接，CST 测试从干净状态开始
        close(clientSocketFileDescriptor);

        netest::PeerEndpoint peer(TCPTargetIPAddress, "",
                                  static_cast<std::uint16_t>(targetPort));

        #ifdef _CPLUSPLUS11_
        clock_gettime(CLOCK_REALTIME, &time_begin);
        #endif

        long done = 0;
        while (g_stop == 0) {
            std::int64_t t0 = netest::nowMonotonicNs();

            clientSocketFileDescriptor = TCPClientInitialization(TCPTargetIPAddress, targetPort);

            std::int64_t dt = netest::nowMonotonicNs() - t0;

            if (clientSocketFileDescriptor >= 0) {
                onConnect(peer, dt, true);
                close(clientSocketFileDescriptor);
            } else {
                onConnect(peer, dt, false);
            }

            done++;
            if (timeout > 0 && done >= prospectSetupAmount) {
                break;
            }
        }

        g_stop = 1;
    }

    #ifdef _MESSAGE_
    Message message;
    bzero(&message, sizeof(message));
    memset(message.Msg_buf, '*', send_length);
    message.header.serv = 44;
    message.header.len = send_length;
    #else
    char recvline[MAX_RECV_LENGTH];
    char sendline[MAX_SEND_LENGTH];
    bzero(recvline, sizeof(recvline));
    bzero(sendline,  sizeof(sendline));
    #endif

    // ===== 【修改点 6】UDP 主循环接入 onTx =====
    if (!g_stop && executeMode == Protocol::UDP) {
        netest::PeerEndpoint peer(UDPTargetIPAddress, "",
                                  static_cast<std::uint16_t>(targetPort));

        while (g_stop == 0) {
            // 流量控制（保持原样）
            if (isStableFlow) {
                #ifdef _CPLUSPLUS11_
                clock_gettime(CLOCK_REALTIME, &time_before_slice);
                #endif
            } else if (total_send_num % send_speed == 0) {
                #ifdef _CPLUSPLUS11_
                clock_gettime(CLOCK_REALTIME, &time_before_slice);
                #endif
            }

            #ifdef _MESSAGE_
            // 【修改点】恢复 _MESSAGE_ 分支的 sendto 逻辑
            if (isSequenceLoop) {
                message.header.seq = send_seq;
            } else {
                message.header.remain3 = send_seq;
            }

            if (isRandomLength) {
                bzero(&message.Msg_buf, sizeof(message.Msg_buf));
                #ifdef _CPLUSPLUS11_
                send_length = dis(gen);
                #else
                send_length = randomGeneration(1, send_length);
                #endif
                memset(message.Msg_buf, '*', send_length);
                message.header.len = send_length;
            }

            ssize_t n = 0;
            if (isSplitMessage) {
                n = sendto(clientSocketFileDescriptor, &message.header,
                           sizeof(MessageHeader), 0,
                           (struct sockaddr*)&multicastSendSocketAddressIn,
                           multicastSendSocketAddressInLength);
                if (n > 0) {
                    // 【修改点 P1-A】header 发送成功，立即上报
                    onTx(peer, static_cast<std::size_t>(n));

                    ssize_t n2 = sendto(clientSocketFileDescriptor, &message.Msg_buf,
                                        message.header.len, 0,
                                        (struct sockaddr*)&multicastSendSocketAddressIn,
                                        multicastSendSocketAddressInLength);
                    if (n2 > 0) {
                        // 【修改点 P1-A】body 发送成功，再上报
                        onTx(peer, static_cast<std::size_t>(n2));

                        total_send_num++;
                        total_send_length += sizeof(MessageHeader) + message.header.len;
                    } else if (n2 < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
                        printf("[NetEvaluationClient] in [%s] sendto Msg_buf failed, errno [%d], errstr [%s]\n",
                               __func__, errno, strerror(errno));
                    }
                } else if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
                    printf("[NetEvaluationClient] in [%s] sendto header failed, errno [%d], errstr [%s]\n",
                           __func__, errno, strerror(errno));
                }
            } else {
                n = sendto(clientSocketFileDescriptor, &message,
                           sizeof(MessageHeader) + message.header.len, 0,
                           (struct sockaddr*)&multicastSendSocketAddressIn,
                           multicastSendSocketAddressInLength);
                if (n > 0) {
                    total_send_num++;
                    total_send_length += sizeof(MessageHeader) + message.header.len;
                    onTx(peer, sizeof(MessageHeader) + message.header.len);
                } else if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) {
                    printf("[NetEvaluationClient] in [%s] sendto failed, errno [%d], errstr [%s]\n",
                           __func__, errno, strerror(errno));
                }
            }
            #else
            // 【修改点】非 _MESSAGE_ 分支保持原 sendline 逻辑，接 onTx
            memset(sendline, '1', sizeof(sendline));

            ssize_t n = sendto(clientSocketFileDescriptor, sendline, send_length, 0,
                               (struct sockaddr*)&multicastSendSocketAddressIn,
                               multicastSendSocketAddressInLength);
            if (n > 0) {
                total_send_num++;
                total_send_length += n;
                onTx(peer, static_cast<std::size_t>(n));
            } else if (n < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    continue;
                }
                printf("[NetEvaluationClient] in [%s] sendto failed, errno [%d], errstr [%s]\n",
                       __func__, errno, strerror(errno));
            }
            #endif

            // 稳定流量：每包后休眠剩余时间片（保持原样）
            if (isStableFlow) {
                #ifdef _CPLUSPLUS11_
                clock_gettime(CLOCK_REALTIME, &time_after_slice);
                time_consumption_slice =
                    (time_after_slice.tv_sec - time_before_slice.tv_sec) * TIME_ACCURACY_SECOND_TO_NANOSECOND +
                    time_after_slice.tv_nsec - time_before_slice.tv_nsec;
                total_time_consumption_slice += time_consumption_slice;
                time_left_slice = time_slice - time_consumption_slice;
                if (time_left_slice > 0) {
                    accuracyNanoSleepInOneSecond(time_left_slice);
                }
                #endif
            }

            // 结束条件
            if (timeout > 0 && total_send_num >= prospectSendAmount) {
                break;
            }
        }
    }
    else if (!g_stop && executeMode == Protocol::TCP)
    {
        //while循环几乎不耗时
        while (g_stop == 0)
        {
            //均匀流量
            if (isStableFlow)
            {
                #ifdef _CPLUSPLUS11_
                clock_gettime(CLOCK_REALTIME, &time_before_slice);
                //清空休眠时间
                // bzero(&time_sleep_slice, sizeof(time_sleep_slice));
                #else

                #endif 
            }
            //非均匀流量
            else
            {
                if (total_send_num % send_speed == 0)
                {
                    #ifdef _CPLUSPLUS11_
                    clock_gettime(CLOCK_REALTIME, &time_before_slice);
                    #else

                    #endif
                }
            }       

            #ifdef _MESSAGE_
            if(isSequenceLoop)
            {
                message.header.seq = send_seq;
            }
            else
            {
                message.header.remain3 = send_seq;
            }
            
            if (isRandomLength)
            {
                bzero(&message.Msg_buf, sizeof(message.Msg_buf));

                #ifdef _CPLUSPLUS11_
                send_length = dis(gen);
                #else
                send_length = randomGeneration(1, send_length);
                #endif

                memset(message.Msg_buf, '*', send_length);

                message.header.len = send_length;
            }

            if (isSplitMessage)
            {
                // 【重构】isSplitMessage 模式分两次 writeAll
                //   - 两次都必须完整写出才能算成功
                //   - 任何一次失败立即退出主循环
                ssize_t w = writeAll(clientSocketFileDescriptor, &message.header,
                                     sizeof(MessageHeader));
                if (w != static_cast<ssize_t>(sizeof(MessageHeader)) || errno != 0) {
                    printf("[NetEvaluationClient] writeAll header failed: %s (wrote %zd/%zu)\n",
                           strerror(errno), w, sizeof(MessageHeader));
                    g_stop = 1;
                    break;
                }

                w = writeAll(clientSocketFileDescriptor, &message.Msg_buf,
                             static_cast<size_t>(message.header.len));
                if (w != static_cast<ssize_t>(message.header.len) || errno != 0) {
                    printf("[NetEvaluationClient] writeAll body failed: %s (wrote %zd/%d)\n",
                           strerror(errno), w, message.header.len);
                    g_stop = 1;
                    break;
                }

                // 两次发送均完整成功，上报 onTx
                netest::PeerEndpoint txPeer(TCPTargetIPAddress, "",
                                            static_cast<std::uint16_t>(targetPort));
                onTx(txPeer, sizeof(MessageHeader) + static_cast<std::size_t>(message.header.len));

                send_seq++;
                if (isSequenceLoop && send_seq > MAX_SEQUENCE_LOOP)
                    send_seq = 0;

                total_send_num++;
                total_send_length += sizeof(MessageHeader) + message.header.len;
            }
            else
            {
                if (isRoundTripTime)
                {
                    clock_gettime(CLOCK_REALTIME, &timeBeforeRTTSend);
                }

                const size_t msgLen = sizeof(MessageHeader) + static_cast<std::size_t>(message.header.len);
                ssize_t w = writeAll(clientSocketFileDescriptor, &message, msgLen);
                if (w != static_cast<ssize_t>(msgLen) || errno != 0) {
                    printf("[NetEvaluationClient] writeAll failed: %s (wrote %zd/%zu)\n",
                           strerror(errno), w, msgLen);
                    g_stop = 1;
                    break;
                }

                // 完整写出，上报 onTx
                netest::PeerEndpoint txPeer(TCPTargetIPAddress, "",
                                            static_cast<std::uint16_t>(targetPort));
                onTx(txPeer, msgLen);

                if (isRoundTripTime)
                {
                    Message receiveMessage;

                    // 读 header
                    ssize_t n = readAll(clientSocketFileDescriptor, &receiveMessage.header,
                                        sizeof(MessageHeader));
                    if (n != static_cast<ssize_t>(sizeof(MessageHeader)) || errno != 0) {
                        printf("[NetEvaluationClient] readAll header failed: %s (read %zd/%zu)\n",
                               strerror(errno), n, sizeof(MessageHeader));
                        g_stop = 1;
                        break;
                    }

                    // 读 body
                    n = readAll(clientSocketFileDescriptor, &receiveMessage.Msg_buf,
                                static_cast<size_t>(receiveMessage.header.len));
                    clock_gettime(CLOCK_REALTIME, &timeAfterRTTReceive);

                    if (n != static_cast<ssize_t>(receiveMessage.header.len) || errno != 0) {
                        printf("[NetEvaluationClient] readAll body failed: %s (read %zd/%d)\n",
                               strerror(errno), n, receiveMessage.header.len);
                        g_stop = 1;
                        break;
                    }

                    // 完整接收，上报 onRx + RTT
                    netest::PeerEndpoint rxPeer(TCPTargetIPAddress, "",
                                                static_cast<std::uint16_t>(targetPort));
                    netest::RxDatagram dg(&receiveMessage,
                                          sizeof(MessageHeader) + static_cast<std::size_t>(receiveMessage.header.len),
                                          netest::nowMonotonicNs());
                    onRx(rxPeer, dg);

                    std::int64_t rttNs = static_cast<std::int64_t>(
                        (timeAfterRTTReceive.tv_sec - timeBeforeRTTSend.tv_sec) *
                            TIME_ACCURACY_SECOND_TO_NANOSECOND +
                        timeAfterRTTReceive.tv_nsec - timeBeforeRTTSend.tv_nsec);
                    stats.onRttSample(rttNs);

                    receiveSequence++;
                    totalReceiveAmount++;
                    totalReceiveLength += sizeof(MessageHeader) + receiveMessage.header.len;
                }

                send_seq++;
                if (isSequenceLoop && send_seq > MAX_SEQUENCE_LOOP)
                    send_seq = 0;

                total_send_num++;
                total_send_length += sizeof(MessageHeader) + message.header.len;
            }   
            #else
            // 【重构】非 _MESSAGE_ 模式下 TCP 使用 writeAll / readAll + errno 判断
            {
                ssize_t w = writeAll(clientSocketFileDescriptor, sendline,
                                     static_cast<size_t>(send_length));
                if (w != static_cast<ssize_t>(send_length) || errno != 0) {
                    printf("[NetEvaluationClient] writeAll failed: %s (wrote %zd/%d)\n",
                           strerror(errno), w, send_length);
                    g_stop = 1;
                    break;
                }

                netest::PeerEndpoint txPeer(TCPTargetIPAddress, "",
                                            static_cast<std::uint16_t>(targetPort));
                onTx(txPeer, static_cast<std::size_t>(w));

                if (isRoundTripTime)
                {
                    const size_t expectRead = static_cast<size_t>(send_length);
                    ssize_t n = readAll(clientSocketFileDescriptor, recvline, expectRead);

                    clock_gettime(CLOCK_REALTIME, &timeAfterRTTReceive);

                    if (n != static_cast<ssize_t>(expectRead) || errno != 0) {
                        printf("[NetEvaluationClient] readAll failed: %s (read %zd/%zu)\n",
                               strerror(errno), n, expectRead);
                        g_stop = 1;
                        break;
                    }

                    netest::PeerEndpoint rxPeer(TCPTargetIPAddress, "",
                                                static_cast<std::uint16_t>(targetPort));
                    netest::RxDatagram dg(recvline, static_cast<std::size_t>(n),
                                          netest::nowMonotonicNs());
                    onRx(rxPeer, dg);

                    std::int64_t rttNs = static_cast<std::int64_t>(
                        (timeAfterRTTReceive.tv_sec - timeBeforeRTTSend.tv_sec) *
                            TIME_ACCURACY_SECOND_TO_NANOSECOND +
                        timeAfterRTTReceive.tv_nsec - timeBeforeRTTSend.tv_nsec);
                    stats.onRttSample(rttNs);

                    receiveSequence++;
                    totalReceiveAmount++;
                    totalReceiveLength += static_cast<long>(n);
                }

                send_seq++;
                if (isSequenceLoop && send_seq > MAX_SEQUENCE_LOOP)
                    send_seq = 0;

                total_send_num++;
                total_send_length += send_length;
            }
            #endif
            //均匀流量
            if (isStableFlow)
            {
                #ifdef _CPLUSPLUS11_
                //时间片将要结束的时间
                clock_gettime(CLOCK_REALTIME, &time_after_slice);        
                //计算时间片内时间消耗
                time_consumption_slice = (time_after_slice.tv_sec - time_before_slice.tv_sec) * TIME_ACCURACY_SECOND_TO_NANOSECOND + time_after_slice.tv_nsec - time_before_slice.tv_nsec;
                //统计时间片内总时间消耗(不精确,因为时间片内结束时间后仍有操作执行,虽然耗时很短)
                total_time_consumption_slice += time_consumption_slice;
                //计算时间片内剩余时间
                time_left_slice = time_slice - time_consumption_slice;
                //时间片内仍有剩余时间
                if (time_left_slice > 0)
                {
                    accuracyNanoSleepInOneSecond(time_left_slice);
                }
                #else

                #endif 
            }
            else
            {
                if (total_send_num != 0 && total_send_num % send_speed == 0)
                {
                    #ifdef _CPLUSPLUS11_
                    //时间片将要结束的时间
                    clock_gettime(CLOCK_REALTIME, &time_after_slice);    
                    //计算时间片内时间消耗
                    time_consumption_slice = (time_after_slice.tv_sec - time_before_slice.tv_sec) * TIME_ACCURACY_SECOND_TO_NANOSECOND + time_after_slice.tv_nsec - time_before_slice.tv_nsec;  

                    total_time_consumption_slice += time_consumption_slice;
                    //计算时间片内剩余时间
                    time_left_slice = TIME_ACCURACY_SECOND_TO_NANOSECOND - time_consumption_slice;
                    //时间片内仍有剩余时间
                    if (time_left_slice > 0)
                    {
                        accuracyNanoSleepInOneSecond(time_left_slice);
                    }        
                    #else

                    #endif
                }
            }

            respondSpecificProtocol.totalTransportLength = total_send_length;

            respondSpecificProtocol.totalTransportAmount = total_send_num;

            //发送数量满足预期
            if (timeout >= 0 && total_send_num >= prospectSendAmount)
            {
                //停止发送
                break;
            }
        }
    }
    else if (!g_stop && executeMode == Protocol::ICMP)
    {
        //while循环几乎不耗时
        while (g_stop == 0)
        {
            //均匀流量
            if (isStableFlow)
            {
                #ifdef _CPLUSPLUS11_
                clock_gettime(CLOCK_REALTIME, &time_before_slice);
                //清空休眠时间
                // bzero(&time_sleep_slice, sizeof(time_sleep_slice));
                #else

                #endif 
            }
            //非均匀流量
            else
            {
                if (total_send_num % send_speed == 0)
                {
                    #ifdef _CPLUSPLUS11_
                    clock_gettime(CLOCK_REALTIME, &time_before_slice);
                    #else

                    #endif
                }
            }       

            #ifdef _MESSAGE_
            if(isSequenceLoop)
            {
                message.header.seq = send_seq;
            }
            else
            {
                message.header.remain3 = send_seq;
            }
            
            if (isRandomLength)
            {
                bzero(&message.Msg_buf, sizeof(message.Msg_buf));

                #ifdef _CPLUSPLUS11_
                send_length = dis(gen);
                #else
                send_length = randomGeneration(1, send_length);
                #endif

                memset(message.Msg_buf, '*', send_length);

                message.header.len = send_length;
            }

            // message.print();

            if (isRoundTripTime)
            {
                clock_gettime(CLOCK_REALTIME, &timeBeforeRTTSend);
            }

            ret = ICMPSend(clientSocketFileDescriptor, &message,
                           sizeof(MessageHeader) + message.header.len,
                           ICMPSendSocketAddressIn, ICMPSendSocketAddressInLength);

            if (ret < 0)
            {
                printf("[NetEvaluationClient] in [%s] ICMPSend failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n",
                       __func__, static_cast<int>(ret), errno, strerror(errno), __FILE__, __LINE__);
                g_stop = 1;
                break;
            }
            else
            {
                printf("[NetEvaluationClient] in [%s] ICMPSend succeed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n",
                       __func__, static_cast<int>(ret), errno, strerror(errno), __FILE__, __LINE__);

                // 【修改点 2】发送成功，接 onTx（ICMP 无端口，用 0）
                netest::PeerEndpoint txPeer(ICMPTargetIPAddress, "", 0);
                onTx(txPeer, sizeof(MessageHeader) + message.header.len);
            }

            if (isRoundTripTime)
            {
                Message receiveMessage;
                bzero(&receiveMessage, sizeof(receiveMessage));
                bzero(&ICMPReceiveSocketAddressIn, ICMPReceiveSocketAddressInLength);

                size_t receiveMessageLength = 0;

                ret = ICMPReceive(clientSocketFileDescriptor, &receiveMessage,
                                  receiveMessageLength,
                                  ICMPReceiveSocketAddressIn,
                                  ICMPReceiveSocketAddressInLength);

                clock_gettime(CLOCK_REALTIME, &timeAfterRTTReceive);

                if (ret < 0)
                {
                    printf("[NetEvaluationClient] in [%s] ICMPReceive failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n",
                           __func__, static_cast<int>(ret), errno, strerror(errno), __FILE__, __LINE__);
                    g_stop = 1;
                    break;
                }

                // 【修改点 3】接收成功，接 onRx
                netest::PeerEndpoint rxPeer(ICMPTargetIPAddress, "", 0);
                netest::RxDatagram dg(&receiveMessage, receiveMessageLength,
                                      netest::nowMonotonicNs());
                onRx(rxPeer, dg);

                // 【修改点 4】RTT 接入 stats.onRttSample
                std::int64_t rttNs = static_cast<std::int64_t>(
                    (timeAfterRTTReceive.tv_sec - timeBeforeRTTSend.tv_sec) *
                        TIME_ACCURACY_SECOND_TO_NANOSECOND +
                    timeAfterRTTReceive.tv_nsec - timeBeforeRTTSend.tv_nsec);

                stats.onRttSample(rttNs);

                receiveSequence++;
                totalReceiveAmount++;
                totalReceiveLength += sizeof(MessageHeader) + receiveMessage.header.len;
            }

            send_seq++;
            if (isSequenceLoop && send_seq > MAX_SEQUENCE_LOOP)
            {
                send_seq = 0;
            }

            total_send_num++;
            total_send_length += sizeof(MessageHeader) + message.header.len;
            #else
            // 【修改点 P0-2】非 _MESSAGE_ 模式下 ICMP 使用 ICMPSend/ICMPReceive + 回调
            {
                const size_t payloadLength = static_cast<size_t>(send_length);

                ret = ICMPSend(clientSocketFileDescriptor, sendline, payloadLength,
                               ICMPSendSocketAddressIn, ICMPSendSocketAddressInLength);

                if (ret < 0)
                {
                    printf("[NetEvaluationClient] in [%s] ICMPSend failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n",
                           __func__, static_cast<int>(ret), errno, strerror(errno), __FILE__, __LINE__);
                    g_stop = 1;
                    break;
                }

                netest::PeerEndpoint txPeer(ICMPTargetIPAddress, "", 0);
                onTx(txPeer, payloadLength);

                if (isRoundTripTime)
                {
                    char icmpPayload[MAX_SEND_LENGTH];
                    size_t receiveMessageLength = 0;

                    ret = ICMPReceive(clientSocketFileDescriptor, icmpPayload,
                                      receiveMessageLength,
                                      ICMPReceiveSocketAddressIn,
                                      ICMPReceiveSocketAddressInLength);

                    clock_gettime(CLOCK_REALTIME, &timeAfterRTTReceive);

                    if (ret < 0)
                    {
                        printf("[NetEvaluationClient] in [%s] ICMPReceive failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n",
                               __func__, static_cast<int>(ret), errno, strerror(errno), __FILE__, __LINE__);
                        g_stop = 1;
                        break;
                    }

                    netest::PeerEndpoint rxPeer(ICMPTargetIPAddress, "", 0);
                    netest::RxDatagram dg(icmpPayload, receiveMessageLength,
                                          netest::nowMonotonicNs());
                    onRx(rxPeer, dg);

                    std::int64_t rttNs = static_cast<std::int64_t>(
                        (timeAfterRTTReceive.tv_sec - timeBeforeRTTSend.tv_sec) *
                            TIME_ACCURACY_SECOND_TO_NANOSECOND +
                        timeAfterRTTReceive.tv_nsec - timeBeforeRTTSend.tv_nsec);
                    stats.onRttSample(rttNs);

                    receiveSequence++;
                    totalReceiveAmount++;
                    totalReceiveLength += static_cast<long>(receiveMessageLength);
                }

                send_seq++;
                if (isSequenceLoop && send_seq > MAX_SEQUENCE_LOOP)
                    send_seq = 0;

                total_send_num++;
                total_send_length += send_length;
            }
            #endif
            //均匀流量
            if (isStableFlow)
            {
                #ifdef _CPLUSPLUS11_
                //时间片将要结束的时间
                clock_gettime(CLOCK_REALTIME, &time_after_slice);        
                //计算时间片内时间消耗
                time_consumption_slice = (time_after_slice.tv_sec - time_before_slice.tv_sec) * TIME_ACCURACY_SECOND_TO_NANOSECOND + time_after_slice.tv_nsec - time_before_slice.tv_nsec;
                //统计时间片内总时间消耗(不精确,因为时间片内结束时间后仍有操作执行,虽然耗时很短)
                total_time_consumption_slice += time_consumption_slice;
                //计算时间片内剩余时间
                time_left_slice = time_slice - time_consumption_slice;
                //时间片内仍有剩余时间
                if (time_left_slice > 0)
                {
                    accuracyNanoSleepInOneSecond(time_left_slice);
                }
                #else

                #endif 
            }
            else
            {
                if (total_send_num != 0 && total_send_num % send_speed == 0)
                {
                    #ifdef _CPLUSPLUS11_
                    //时间片将要结束的时间
                    clock_gettime(CLOCK_REALTIME, &time_after_slice);    
                    //计算时间片内时间消耗
                    time_consumption_slice = (time_after_slice.tv_sec - time_before_slice.tv_sec) * TIME_ACCURACY_SECOND_TO_NANOSECOND + time_after_slice.tv_nsec - time_before_slice.tv_nsec;  

                    total_time_consumption_slice += time_consumption_slice;
                    //计算时间片内剩余时间
                    time_left_slice = TIME_ACCURACY_SECOND_TO_NANOSECOND - time_consumption_slice;
                    //时间片内仍有剩余时间
                    if (time_left_slice > 0)
                    {
                        accuracyNanoSleepInOneSecond(time_left_slice);
                    }        
                    #else

                    #endif
                }
            }

            respondSpecificProtocol.totalTransportLength = total_send_length;

            respondSpecificProtocol.totalTransportAmount = total_send_num;

            //发送数量满足预期
            if (timeout >= 0 && total_send_num >= prospectSendAmount)
            {
                //停止发送
                break;
            }

            // sleep(1);
        }
    }
    
    // ===== 【修改点 9】收尾：停时钟、等孪生线程、出报告 =====
    stats.stopClock();

    if (associatedThreadStarted) {
        g_stop = 1;                         // 通知孪生线程退出
        pthread_join(associatedServerPthread, NULL);
    }

    netest::StatsSnapshot snap = stats.snapshot();
    netest::Stats::report(snap, std::cout);

    return 0;
}