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

// 【新增】全局停止标志，async-signal-safe
volatile sig_atomic_t g_stop = 0;

// 【新增】保护 total_recv_msg_num / total_recv_msg_length 跨线程访问
//   主线程写（recvfrom 成功后 ++），associatedClient 子线程读（上报）
std::mutex recvStatsMutex;

// 【新增】Stats 全局实例，主线程和子线程共享
netest::Stats g_stats;

// 【新增】Stats 回调
netest::RxHandler g_onRx =
    [](const netest::PeerEndpoint& peer, const netest::RxDatagram& dg) {
        g_stats.onRx(peer, dg);
    };
netest::TxHandler g_onTx =
    [](const netest::PeerEndpoint& peer, std::size_t bytes) {
        g_stats.onTx(peer, bytes);
    };

//[以节点为单位]总接收数
map<u_int, long> total_recv_msg_num,

                 total_recv_msg_length;

#ifdef _MESSAGE_
//最后一次接收到的序号
map<u_int, int> last_seq = map<u_int, int>();
//
map<u_int, long> seq_interrupt = map<u_int, long>();
//
map<u_int, int> seq_abcense = map<u_int, int>();

map<u_int, vector<int> > seq_records = map<u_int, vector<int> >();

map<u_int, vector<time_t> > seq_interrupt_time_records = map<u_int, vector<time_t> >();

bool isPrintDetails = false,

     isSplitMessage = false;
#endif

u_int src_addr;

int targetPort = 6666;

bool isAddMembership = false,

     isAddedMembership = false,
     //是否启用伴生线程
     isAssociatedThread = false,
     
     isRoundTripTime = false;

string multicastIPAddress = "",

       TCPTargetIPAddress = "127.0.0.1",
       
       protocolName;

u_int multicastNetworkSequence = 0;

Protocol executeMode = Protocol::UDP;

// map<int, string>sourceIPAddresses = map<int, string>();

map<int, NetworkSequenceIPReflection> socketFileDescriptorInfo = map<int, NetworkSequenceIPReflection>();

set<string>solidArguments = set<string>();

struct timespec timeBeforeRTTSend,
                
                timeAfterRTTReceive;

     //总发送数目
long totalReceiveAmount = 0,
     
     totalReceiveLength = 0;

void printExecuteResult()
{
    printf("\n======================================================================================================================================================\n");

    #ifdef _MESSAGE_
    for (const auto &item : seq_records)
    {
        // 【修改点 1】用 inetNtoP 替代 networkSequenceToIPAddress 内部的 inet_ntoa
        //   inet_ntoa 返回进程级静态缓冲区，多线程不安全
        char ipBuf[INET_ADDRSTRLEN] = {0};
        netest::inetNtoP(item.first, ipBuf, sizeof(ipBuf));

        string sourceIPAddress = ipBuf;
        string sourceNodeName;
        getHostNamebyIPAddress(sourceNodeName, sourceIPAddress);

        double preRateInterrupt = 0.0,
               postRateInterrupt = 0.0,
               rateAbcense = 0.0;

        set<int> seq_statistics;

        int localMinimumAbnormalSequence = numeric_limits<int>::max(),
            localMaximumAbnormalSequence = numeric_limits<int>::min(),
            globalMinimumAbnormalSequence = numeric_limits<int>::max(),
            globalMaximumAbnormalSequence = numeric_limits<int>::min(),
            localMaximumAbnormalSequenceGap = 0,
            globalMaximumAbnormalSequenceGap = numeric_limits<int>::min();

        if (isPrintDetails && item.second.size() > 1)
        {
            cout << "recv seq abnormal:";

            bool isAbnormal = false;
            int prospectSequence = (item.second)[0] + 1;

            if (isSequenceLoop && prospectSequence > MAX_SEQUENCE_LOOP)
            {
                prospectSequence = 0;
            }

            seq_statistics.insert((item.second)[0]);

            for (size_t i = 1; i < item.second.size(); i++)
            {
                seq_statistics.insert((item.second)[i]);

                if (prospectSequence < (item.second)[i])
                {
                    if (!isAbnormal)
                    {
                        cout << "[";
                        printf("%d", (item.second)[i - 1]);
                    }
                    printf(",%d", (item.second)[i]);
                    isAbnormal = true;
                    localMaximumAbnormalSequence = max(localMaximumAbnormalSequence, (item.second)[i]);
                    localMinimumAbnormalSequence = min(localMinimumAbnormalSequence, (item.second)[i - 1]);
                    prospectSequence = (item.second)[i] + 1;
                    if (isSequenceLoop && prospectSequence > MAX_SEQUENCE_LOOP)
                    {
                        prospectSequence = 0;
                    }
                }
                else if (prospectSequence == (item.second)[i])
                {
                    if (isAbnormal)
                    {
                        localMaximumAbnormalSequenceGap = localMaximumAbnormalSequence - localMinimumAbnormalSequence;
                        if (globalMaximumAbnormalSequenceGap < localMaximumAbnormalSequenceGap)
                        {
                            globalMaximumAbnormalSequence = localMaximumAbnormalSequence;
                            globalMinimumAbnormalSequence = localMinimumAbnormalSequence;
                            globalMaximumAbnormalSequenceGap = localMaximumAbnormalSequenceGap;
                        }
                        localMinimumAbnormalSequence = numeric_limits<int>::max();
                        localMaximumAbnormalSequence = numeric_limits<int>::min();
                        cout << "]";
                    }
                    isAbnormal = false;
                    prospectSequence = (item.second)[i] + 1;
                    if (isSequenceLoop && prospectSequence > MAX_SEQUENCE_LOOP)
                    {
                        prospectSequence = 0;
                    }
                }
                else
                {
                    if (!isAbnormal)
                    {
                        cout << "[";
                        printf("%d", (item.second)[i - 1]);
                    }
                    printf(",%d", (item.second)[i]);
                    isAbnormal = true;
                    localMaximumAbnormalSequence = max(localMaximumAbnormalSequence, prospectSequence - 1);
                    localMinimumAbnormalSequence = min(localMinimumAbnormalSequence, (item.second)[i]);
                    if (isSequenceLoop && prospectSequence - (item.second)[i] > MAX_SEQUENCE_LOOP / 10)
                    {
                        prospectSequence = (item.second)[i] + 1;
                        if (isSequenceLoop && prospectSequence >= MAX_SEQUENCE_LOOP)
                        {
                            prospectSequence = 0;
                        }
                    }
                }

                if (isAbnormal)
                {
                    postRateInterrupt++;
                }
            }

            if (isAbnormal)
            {
                cout << "]";
            }

            cout << endl;
            printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");
        }

        // 【修改点 2】用 find 代替 operator[]，避免向 map 插入 0
        long totalRecv = 0, interruptCount = 0, abcenseCount = 0;
        {
            std::lock_guard<std::mutex> lk(recvStatsMutex);
            map<u_int, long>::iterator itNum = total_recv_msg_num.find(item.first);
            if (itNum != total_recv_msg_num.end())
                totalRecv = itNum->second;
        }
        {
            map<u_int, long>::iterator itInt = seq_interrupt.find(item.first);
            if (itInt != seq_interrupt.end())
                interruptCount = itInt->second;
        }
        {
            map<u_int, int>::iterator itAbs = seq_abcense.find(item.first);
            if (itAbs != seq_abcense.end())
                abcenseCount = itAbs->second;
        }

        string nowTimeStamp = "";
        getNowTimeStamp(nowTimeStamp);

        printf("[%s] netES has been completely executed\n", nowTimeStamp.c_str());
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");
        printf("recvfrom [%s:%s]:\n", sourceNodeName.c_str(), sourceIPAddress.c_str());
        printf("total recv            [%ld]\n", totalRecv);

        // 【修改点 3】除零保护：totalRecv 理论上 ≥ 1（seq_records 有记录），但显式保护
        if (totalRecv > 0)
        {
            printf("pre-interrupt amount  [%ld]\n", interruptCount);
            preRateInterrupt = (double)interruptCount / (double)totalRecv;
            printf("pre-interrupt rate    [%.6lf]%%\n", preRateInterrupt * 100);
            printf("abcense               [%ld]\n", abcenseCount);
            rateAbcense = (double)abcenseCount / (double)totalRecv;
            printf("abcense rate          [%.6lf]%%\n", rateAbcense * 100);
        }
        else
        {
            printf("pre-interrupt amount  [0]\n");
            printf("pre-interrupt rate    [0.000000]%%\n");
            printf("abcense               [0]\n");
            printf("abcense rate          [0.000000]%%\n");
        }

        if (isPrintDetails && item.second.size() > 1 && totalRecv > 0)
        {
            printf("post-interrupt amount [%ld]\n", (long)postRateInterrupt);
            postRateInterrupt = postRateInterrupt / (double)totalRecv;
            printf("post-interrupt rate   [%.6lf]%%\n", postRateInterrupt * 100);

            // 【修改点 4】postRateAbcense 加 max(0, ...) 保护
            long dedupCount = static_cast<long>(seq_statistics.size());
            long abcense = totalRecv - dedupCount;
            if (abcense < 0) abcense = 0;
            double postRateAbcense = (double)abcense / (double)totalRecv;
            printf("post-abcense rate     [%.6lf]%%\n", postRateAbcense * 100);

            if (globalMaximumAbnormalSequenceGap > 0)
            {
                printf("maximum interrupt gap [%d]\n", globalMaximumAbnormalSequenceGap);
                printf("maximum interrupt gap minimum sequence [%d]\n", globalMinimumAbnormalSequence);
                printf("maximum interrupt gap maximum sequence [%d]\n", globalMaximumAbnormalSequence);
            }
        }

        printf("======================================================================================================================================================\n");
    }
    #endif
}

// async-signal-safe
void onSignal(int /*sig*/)
{
    g_stop = 1;
}

vector<string> argvs;

void printVersion()
{
    printf("======================================================================================================================================================\n");

    printf("2025-05-06\n");

    printf("Add \"-v\" \"--v\" \"-version\" \"--version\" into main process\n");

    printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

    printf("2025-05-10\n");

    printf("Add \"timeStamp\" while starting and stoping into main process\n");

    printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

    printf("2025-06-25\n");

    printf("Add \"errstr\" to explain \"errno\" into main process\n");

    printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

    printf("2025-11-21\n");

    printf("Add \"Epoll Service\" to display transportation status of multicast into associated thread\n");

    printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

    printf("2025-12-01\n");

    printf("Add \"-at\" to make associated thread a optional switch\n");

    printf("Add \"node name\" into display info for associated thread and main process\n");

    printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

    printf("2026-01-08\n");

    printf("Add \"-am\" to add membership with indicated IPAddress into main process\n");

    printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

    printf("2026-06-05\n");

    printf("Modify default pfint style to \"refresh print\" for display transportation status of multicast at associated thread\n");

    printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

    printf("2026-07-08 18:34:xx\n");

    printf("Add [TCP:Transmission Control Protocol] [RTT:Round-Trip Time] [Packet Loss Rate] test capability into main process\n");

    printf("Add [UDP:User Data-program Protocol] [RTT:Round-Trip Time] test capability into main process\n");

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

// #include<mutex>

// mutex locker;

map<u_int, pthread_t>associatedClientPool = map<u_int, pthread_t>();

SpecificProtocol requestSpecificProtocol,

                 respondSpecificProtocol;

// 【新增】线程参数：用 uintptr_t 传值，避免全局 src_addr 竞争
//   注意：u_int（32 位）能塞进 void*，用 reinterpret_cast<uintptr_t>
void* associatedClient(void* args)
{
    // 【修改点 A】直接还原为 u_int，不再通过全局 src_addr
    u_int sourceAddressNetworkSequence =
        static_cast<u_int>(reinterpret_cast<uintptr_t>(args));

    int associatedClientSockFd = socket(AF_INET, SOCK_STREAM, 0);
    if (associatedClientSockFd < 0)
    {
        printf("[AssociatedClient] in [%s] create socket failed, fd [%d], errno [%d], errstr [%s], in [%s] line [%d]\n",
               __func__, associatedClientSockFd, errno, strerror(errno), __FILE__, __LINE__);
        // 【修改点 D】return 而非 exit
        return (void*)0;
    }

    struct sockaddr_in responseSockAddrIn;
    responseSockAddrIn.sin_family = AF_INET;
    responseSockAddrIn.sin_port = htons(executeMode == Protocol::TCP ? targetPort + 1 : targetPort);
    responseSockAddrIn.sin_addr.s_addr = sourceAddressNetworkSequence;

    // 【修改点 1】用 inetNtoP 替代 inet_ntoa（线程安全）
    char ipBuf[INET_ADDRSTRLEN] = {0};
    netest::inetNtoP(sourceAddressNetworkSequence, ipBuf, sizeof(ipBuf));

    string sourceIPAddress = ipBuf;
    string sourceNodeName;
    getHostNamebyIPAddress(sourceNodeName, sourceIPAddress);

    // 【P2-1】分段 sleep，检查 g_stop
    for (int i = 0; i < 10; ++i)
    {
        if (g_stop != 0)
        {
            close(associatedClientSockFd);
            return (void*)0;
        }
        usleep(100000);   // 100ms
    }

    int ret = connect(associatedClientSockFd, (struct sockaddr*)&responseSockAddrIn, sizeof(responseSockAddrIn));
    if (ret < 0)
    {
        printf("[AssociatedClient] in [%s] connect to [%s:%s] failed, fd [%d], port [%d], ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n",
               __func__, sourceNodeName.c_str(), sourceIPAddress.c_str(), associatedClientSockFd,
               targetPort, ret, errno, strerror(errno), __FILE__, __LINE__);
        close(associatedClientSockFd);
        return (void*)0;
    }

    // 【P0-4】connect 成功后设非阻塞，配合 readAll/writeAll 的超时参数
    //   connect 本身必须阻塞（等待三次握手），所以只能在 connect 之后设
    if (setNonBlock(associatedClientSockFd) < 0)
    {
        printf("[AssociatedClient] in [%s] setNonBlock failed, fd [%d], errno [%d], errstr [%s], in [%s] line [%d]\n",
               __func__, associatedClientSockFd, errno, strerror(errno), __FILE__, __LINE__);
        close(associatedClientSockFd);
        return (void*)0;
    }

    string nowTimeStamp = "";

    // 【修改点 P2-a】cout -> printf
    printf("\033[s");
    fflush(stdout);

    // 【修改点 E】while(1) -> while(g_stop == 0)
    while (g_stop == 0)
    {
        printf("\033[u\033[J\033[s");

        // 【修改点 B】用本地副本，避免主线程和子线程同时写全局 respondSpecificProtocol
        SpecificProtocol localRespond = respondSpecificProtocol;

        // 【修改点 C】加锁读共享 map
        {
            std::lock_guard<std::mutex> lk(recvStatsMutex);

            map<u_int, long>::iterator itNum =
                total_recv_msg_num.find(sourceAddressNetworkSequence);
            localRespond.totalTransportAmount =
                (itNum != total_recv_msg_num.end()) ? itNum->second : 0;

            map<u_int, long>::iterator itLen =
                total_recv_msg_length.find(sourceAddressNetworkSequence);
            localRespond.totalTransportLength =
                (itLen != total_recv_msg_length.end()) ? itLen->second : 0;
        }

        localRespond.timeClock = time(NULL);

        // 【重构】writeAll 使用 ssize_t + errno 语义
        //   w == sizeof(localRespond) && errno == 0  → 完整写出
        //   w >= 0 && errno == IO_TIMEOUT             → 超时
        //   w >= 0 && errno == IO_PIPE / IO_RESET      → 对端关闭
        //   w < 0                                     → 系统错误
        ssize_t w = writeAll(associatedClientSockFd, &localRespond,
                             sizeof(localRespond), 1);

        getNowTimeStamp(nowTimeStamp);

        if (w == static_cast<ssize_t>(sizeof(localRespond)) && errno == 0)
        {
            // 完整写出，上报 Stats
            netest::PeerEndpoint peer(sourceIPAddress, sourceNodeName, 0);
            g_onTx(peer, static_cast<std::size_t>(w));

            printf("[%s] [AssociatedClient] in [%s] writeAll to [%s:%s] succeed, ret [%zd], totalTransportAmount [%ld], in [%s] line [%d]\n",
                   nowTimeStamp.c_str(), __func__, sourceNodeName.c_str(), sourceIPAddress.c_str(),
                   w, localRespond.totalTransportAmount, __FILE__, __LINE__);
        }
        else if (w >= 0 && errno == IO_TIMEOUT)
        {
            // 超时：写缓冲区满，不 close，continue 重新循环
            if (g_stop != 0) break;

            printf("[%s] [AssociatedClient] in [%s] writeAll timeout to [%s:%s], continue\n",
                   nowTimeStamp.c_str(), __func__, sourceNodeName.c_str(), sourceIPAddress.c_str());

            continue;
        }
        else
        {
            // 部分写 / 对端关闭 / 系统错误
            if (g_stop != 0) break;

            printf("[%s] [AssociatedClient] in [%s] writeAll to [%s:%s] failed: %s (wrote %zd/%zu), in [%s] line [%d]\n",
                   nowTimeStamp.c_str(), __func__, sourceNodeName.c_str(), sourceIPAddress.c_str(),
                   strerror(errno), w, sizeof(localRespond), __FILE__, __LINE__);

            close(associatedClientSockFd);
            break;
        }

        printf("-------------------------------------------------------------------\n");

        SpecificProtocol localRequest;

        // 【重构】readAll 使用 ssize_t + errno 语义
        //   r == sizeof(localRequest) && errno == 0  → 完整读到
        //   r >= 0 && errno == IO_TIMEOUT             → 超时
        //   r >= 0 && errno == IO_EOF / IO_RESET       → 对端关闭
        //   r < 0                                     → 系统错误
        ssize_t r = readAll(associatedClientSockFd,
                            (char*)&localRequest,
                            sizeof(localRequest), 1);

        getNowTimeStamp(nowTimeStamp);

        if (r == static_cast<ssize_t>(sizeof(localRequest)) && errno == 0)
        {
            // 完整读到，上报 Stats
            netest::PeerEndpoint peer(sourceIPAddress, sourceNodeName, 0);
            netest::RxDatagram dg(&localRequest, sizeof(localRequest),
                                  netest::nowMonotonicNs());
            g_onRx(peer, dg);

            printf("[%s] [AssociatedClient] in [%s] readAll from [%s:%s] succeed, ret [%zd], in [%s] line [%d]\n",
                   nowTimeStamp.c_str(), __func__, sourceNodeName.c_str(), sourceIPAddress.c_str(),
                   r, __FILE__, __LINE__);

            localRequest.print();
        }
        else if (r >= 0 && errno == IO_TIMEOUT)
        {
            // 1 秒内无数据，正常，continue
            if (g_stop != 0) break;

            printf("[%s] [AssociatedClient] in [%s] readAll timeout from [%s:%s], continue\n",
                   nowTimeStamp.c_str(), __func__, sourceNodeName.c_str(), sourceIPAddress.c_str());

            continue;
        }
        else
        {
            // 部分读 / 对端关闭 / 系统错误
            if (g_stop != 0) break;

            printf("[%s] [AssociatedClient] in [%s] readAll from [%s:%s] failed: %s (read %zd/%zu), in [%s] line [%d]\n",
                   nowTimeStamp.c_str(), __func__, sourceNodeName.c_str(), sourceIPAddress.c_str(),
                   strerror(errno), r, sizeof(localRequest), __FILE__, __LINE__);

            close(associatedClientSockFd);
            printf("===========================================================\n");
            break;
        }

        printf("======================================================================================================================================================\n");
        fflush(stdout);

        // 【修改点 F】sleep(1) 前检查 g_stop（sleep 期间收到信号会被打断，返回剩余秒数，这里简单处理）
        if (g_stop != 0) break;
        sleep(1);
    }

    return (void*)0;
}

int main(int argc, char **argv)
{
    signal(SIGINT,  onSignal);
    signal(SIGTERM, onSignal);

    solidArguments.insert("-am");
    solidArguments.insert("-at");
    #ifdef _MESSAGE_
    solidArguments.insert("-dp");
    #endif
    solidArguments.insert("-ip");
    solidArguments.insert("-port");
    solidArguments.insert("-rtt");
    #ifdef _MESSAGE_
    solidArguments.insert("-sb");
    #endif
    solidArguments.insert("-tcp");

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

        if (preArgument == "-am")
        {
            //参数设置错误
            if (solidArguments.find(postArgument) != solidArguments.end())
            {
                continue;
            }

            isAddMembership = true;

            if (postArgument == "INADDR_ANY" || postArgument == "0")
            {
                multicastIPAddress = "0.0.0.0";
            }
            else
            {
                multicastIPAddress = postArgument;
            }

            i++;
        }
        else if (preArgument == "-at")
        {
            isAssociatedThread = true;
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
                TCPTargetIPAddress = postArgument;

                i++;
            }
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
        else if (preArgument == "-rtt")
        {
            isRoundTripTime = true;
        }
        #ifdef _MESSAGE_
        //details print
        else if (preArgument == "-dp")
        {
            isPrintDetails = true;
        }
        //split message
        else if (preArgument == "-sp")
        {
            isSplitMessage = true;
        }        
        #endif
        else if (preArgument == "-tcp")
        {
            executeMode = Protocol::TCP;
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

    if(argc != 5)
    {
        printf("======================================================================================================================================================\n");        
        #ifdef _MESSAGE_
        printf("using %s IP port send_length send_speed timeout [-sp] [-dp]\n", argvs[0].c_str());
        #else
        printf("using %s IP port send_length send_speed timeout\n", argvs[0].c_str());
        #endif
        printf("For input parameter(s):\n");
        printf("IP, port, send_length, send_speed, must in [permanent order]\n");
        printf("-am, can in random order, add membership with indicated IPAddress\n");
        printf("-at, can in random order, create associated thread to display info(s) during every second(s)\n");
        #ifdef _MESSAGE_
        printf("-dp, can in random order, print details of received message;\n");
        printf("-sp, can in random order, receive MessageHeader and MessageBuffer respectively;\n");
        #endif
        printf("For example:\n");
        printf("%s 227.227.227.227 6666 %d %d\n", argvs[0].c_str(), DEFAULT_RECV_LENGTH, DEFAULT_RECV_SPEED);
        printf("is legal and valid\n");
        #ifdef _MESSAGE_
        printf("%s 227.227.227.227 6666 %d %d -at -dp -sp\n", argvs[0].c_str(), DEFAULT_RECV_LENGTH, DEFAULT_RECV_SPEED);
        printf("is legal and valid\n");
        printf("%s 227.227.227.227 -at -dp -sp 6666 %d %d\n", argvs[0].c_str(), DEFAULT_RECV_LENGTH, DEFAULT_RECV_SPEED);
        printf("is legal and valid\n");
        #endif
        printf("%s 6666 227.227.227.227 %d %d\n", argvs[0].c_str(), DEFAULT_RECV_LENGTH, DEFAULT_RECV_SPEED);
        printf("is illegal and invalid, cause IP and port are not in correct order\n");
		//带有一个启动参数
        if(argc != 1)
		{
			exit(-1);
		}
        else
        {
            printf("======================================================================================================================================================\n");
        }			
    }

    // 【修改点 2】用 find 替代 operator[]，避免未知 key 插入空串
    //   【P0 修复】protocolReflection 的 key 类型是 Protocol，不是 unsigned char
    {
        map<Protocol, string>::const_iterator it = protocolReflection.find(executeMode);
        if (it == protocolReflection.end())
        {
            printf("[NetEvaluationServer] in [%s] invalid protocol [%u], in [%s] line [%d]\n",
                   __func__, toIpProto(executeMode), __FILE__, __LINE__);
            return -1;
        }
        protocolName = it->second;
    }

    struct protoent *protocol = getprotobyname(protocolName.c_str());

    if (protocol == NULL)
    {
        printf("[NetEvaluationServer] in [%s] invalid protocol [%u:%s], in [%s] line [%d]\n", __func__, toIpProto(executeMode), protocolName.c_str(), __FILE__, __LINE__);

        return -1;
    }

    int ret;
    //绑定本机IP地址至套接字
    char localHostName[128];

    bzero(&localHostName, sizeof(localHostName));

    ret = gethostname(localHostName, sizeof(localHostName));

    if (ret < 0 || sizeof(localHostName) <= 0)
    {
        printf("[NetEvaluationServer] in [%s] gethostname [%s] failed, ret [%d], errno [%d], errstr [%s], in [%s], line [%d]\n", __func__, localHostName, ret, errno, strerror(errno), __FILE__, __LINE__);

        exit(-1);
    }
    // 1、创建UDP套接字socket
    int serverSocketFileDescriptor;
    // 2、准备本地ip接口和多播组端口, 仅用作[绑定]套接字和[发送]组播
    struct sockaddr_in bindSocketFileDescriptorSocketAddressIn;
    bzero(&bindSocketFileDescriptorSocketAddressIn, sizeof(bindSocketFileDescriptorSocketAddressIn));

    if (executeMode == Protocol::UDP)
    {
        serverSocketFileDescriptor = socket(AF_INET, SOCK_DGRAM, 0);

        if(serverSocketFileDescriptor < 0)
        {
            printf("[NetEvaluationServer] in [%s] create [%s] socket failed, serverSocketFileDescriptor [%d], errno [%d], errstr [%s], in [%s], line [%d]\n", __func__, protocolName.c_str(), serverSocketFileDescriptor, errno, strerror(errno), __FILE__, __LINE__);

            exit(-1);
        }
        
        targetPort = argc == 1 ? 6666 : stringToInt(argvs[2]);
        
        bindSocketFileDescriptorSocketAddressIn.sin_family = AF_INET;
        bindSocketFileDescriptorSocketAddressIn.sin_port = htons(targetPort);
        // 指定ip地址为 INADDR_ANY，这样要是服务器主机有多个网络接口，服务器进程就可以在任一网络接口上接受客户端的连接
        bindSocketFileDescriptorSocketAddressIn.sin_addr.s_addr = INADDR_ANY;
        // 3、绑定多播组端口 bind
        ret = bind(serverSocketFileDescriptor, (struct sockaddr*)&bindSocketFileDescriptorSocketAddressIn, sizeof(bindSocketFileDescriptorSocketAddressIn));

        if (ret < 0)
        {
            printf("[NetEvaluationServer] in [%s] bind failed, ret [%d], errno [%d], errstr [%s], in [%s], line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

            exit(-1);
        }

        struct hostent *hostentPointer;

        hostentPointer = gethostbyname(localHostName);

        if (hostentPointer == NULL)
        {
            printf("[NetEvaluationServer] in [%s] gethostbyname [%s] failed, ret [NULL], errno [%d], errstr [%s], in [%s], line [%d]\n", __func__, localHostName, errno, strerror(errno), __FILE__, __LINE__);

            exit(-1);
        }

        u_int localHostNetworkSequence;

        bcopy((char*)hostentPointer->h_addr, (char*)&localHostNetworkSequence, hostentPointer->h_length);
        // 4、加入多播组 239.0.1.1
        struct ip_mreq mreq;

        mreq.imr_multiaddr.s_addr = inet_addr((argc == 1 ? "227.227.227.227" : argvs[1].c_str()));	// 多播组的IP地址
        // 指定 -am 参数, 绑定指定 IP 地址
        if (isAddMembership)
        {
            if (multicastIPAddress == "localhost")
            {
                multicastNetworkSequence = localHostNetworkSequence;
            }
            else
            {  
                ret = IPAddressToNetworkSequence(multicastIPAddress, multicastNetworkSequence);        
            }

            if (ret > 0)
            {
                //暂时不做修改或查明原因后修改
                mreq.imr_interface.s_addr = multicastNetworkSequence;

                ret = setsockopt(serverSocketFileDescriptor, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq));

                if (ret < 0)
                {
                    string failedIPAddress = "";

                    networkSequenceToIPAddress(multicastNetworkSequence, failedIPAddress);

                    printf("[NetEvaluationServer] in [%s] setsockopt IP_ADD_MEMBERSHIP with [%u:%s] failed, ret [%d], errno [%d], errstr [%s], in [%s], line [%d]\n", __func__, multicastNetworkSequence, failedIPAddress.c_str(), ret, errno, strerror(errno), __FILE__, __LINE__);

                    isAddedMembership = false;
                }
                else
                {
                    isAddedMembership = true;
                }
            }
            else
            {
                printf("[NetEvaluationServer] in [%s] [%u:%s] IPAddressToNetworkSequence failed, ret [%d], in [%s], line [%d]\n", __func__, multicastIPAddress == "" ? 0 : multicastNetworkSequence, multicastIPAddress == "" ? "NULL" : multicastIPAddress.c_str(), ret, __FILE__, __LINE__);
            }
        }
        // -am 指定地址未生效或未指定 -am 参数
        if (!isAddedMembership)
        {
            // 使用本机 IP 地址
            multicastNetworkSequence = localHostNetworkSequence;
            // 使用本机 IP 地址
            mreq.imr_interface.s_addr = multicastNetworkSequence;
            // 加入组播组
            ret = setsockopt(serverSocketFileDescriptor, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq));
            // 加入组播组失败
            if (ret < 0)
            {
                //
                string failedIPAddress = "";
                // 加入组播组失败的 IP
                networkSequenceToIPAddress(multicastNetworkSequence, failedIPAddress);
                // 打印错误
                printf("[NetEvaluationServer] in [%s] setsockopt IP_ADD_MEMBERSHIP with [%u:%s] failed, ret [%d], errno [%d], errstr [%s], in [%s], line [%d]\n", __func__, multicastNetworkSequence, failedIPAddress.c_str(), ret, errno, strerror(errno), __FILE__, __LINE__);
                // 使用 0.0.0.0 地址
                multicastNetworkSequence = htonl(INADDR_ANY);
                // 使用 0.0.0.0 地址
                mreq.imr_interface.s_addr = multicastNetworkSequence;
                // 加入组播组
                ret = setsockopt(serverSocketFileDescriptor, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq));
                // 加入组播组失败
                if (ret < 0)
                {
                    failedIPAddress = "";

                    networkSequenceToIPAddress(multicastNetworkSequence, failedIPAddress);

                    printf("[NetEvaluationServer] in [%s] setsockopt IP_ADD_MEMBERSHIP with [%u:%s] failed, ret [%d], errno [%d], errstr [%s], in [%s], line [%d]\n", __func__, multicastNetworkSequence, failedIPAddress.c_str(), ret, errno, strerror(errno), __FILE__, __LINE__);

                    exit(-1);
                }
            }
        }

        int opt = 1;

        ret = setsockopt(serverSocketFileDescriptor, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        if (ret < 0)
        {
            printf("[NetEvaluationServer] in [%s] setsockopt SO_REUSEADDR failed, ret [%d], errno [%d], errstr [%s], in [%s], line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

            exit(-1);
        }
    }
    else if (executeMode == Protocol::TCP)
    {
        serverSocketFileDescriptor = TCPServerInitialization(targetPort);

        if(serverSocketFileDescriptor < 0)
        {
            printf("[NetEvaluationServer] in [%s] create [%s] socket failed, serverSocketFileDescriptor [%d], errno [%d], errstr [%s], in [%s], line [%d]\n", __func__, protocolName.c_str(), serverSocketFileDescriptor, errno, strerror(errno), __FILE__, __LINE__);

            exit(-1);
        }
    }
    
    int send_buffer_size = 16 * 1024 * 1024,

        recv_buffer_size = 16 * 1024 * 1024;

    ret = setsockopt(serverSocketFileDescriptor, SOL_SOCKET, SO_SNDBUF, &send_buffer_size, sizeof(send_buffer_size));

    if (ret < 0)
    {
        printf("[NetEvaluationServer] in [%s] setsockopt SO_SNDBUF failed, ret [%d], errno [%d], errstr [%s], in [%s], line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

        exit(-1);
    }

    ret = setsockopt(serverSocketFileDescriptor, SOL_SOCKET, SO_RCVBUF, &recv_buffer_size, sizeof(recv_buffer_size));

    if (ret < 0)
    {
        printf("[NetEvaluationServer] in [%s] setsockopt SO_RCVBUF failed, ret [%d], errno [%d], errstr [%s], in [%s], line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

        exit(-1);
    }
	
    // mreq.imr_interface.s_addr = htonl(INADDR_ANY);		// 加入的客服端主机IP地址

    // ret = setsockopt(serverSocketFileDescriptor, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq));

    // if (ret < 0)
    // {
    //     printf("[NetEvaluationServer] in [%s] setsockopt IP_ADD_MEMBERSHIP failed, ret [%d], errno [%d], errstr [%s], in [%s], line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

    //     exit(-1);
    // }
	
    int send_speed = argc == 1 ? DEFAULT_SEND_SPEED : atoi(argvs[4].c_str());

	if(send_speed <= 0)
	{
		printf("send_speed [%d] error, has been corrected as '1'\n", send_speed);
		send_speed = 1;
	}
		
    printf("======================================================================================================================================================\n");
    
    string nowTimeStamp = "";

    getNowTimeStamp(nowTimeStamp);

    sockaddr_in multicastSocketAddressIn;

    multicastSocketAddressIn.sin_addr.s_addr = multicastNetworkSequence;

    printf("[%s] %s start with IP address [%s] broadcast address [%s] bind [%s] port [%d] send_length [%d] send_speed [%d]\n", 
            nowTimeStamp.c_str(),
            argvs[0].c_str(),
            inet_ntoa(multicastSocketAddressIn.sin_addr),
		    (argc == 1 ? "227.227.227.227" : argvs[1].c_str()),
            inet_ntoa(bindSocketFileDescriptorSocketAddressIn.sin_addr),
		    targetPort,
		    (argc == 1 ? DEFAULT_RECV_LENGTH : atoi(argvs[3].c_str())),
		    send_speed);

    if (isAddMembership)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");
        printf("-am, [AddMembership] add membership with indicated IPAddress [%s] %s\n", multicastIPAddress == "" ? "NULL" : multicastIPAddress.c_str(), isAddedMembership ? "" : "failed, using [LocalHost or 0.0.0.0] instead");
    }

    if (isAssociatedThread)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");
        printf("-at, [AssociatedThread] create associated thread to display info(s) during every second(s)\n");
    }

    #ifdef _MESSAGE_
    if (isPrintDetails)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");
        printf("-dp, [DetailsPrint] print details of received message\n");
    }
    #endif

    if (isRoundTripTime)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");

        printf("-rtt, [RoundTripTime] test round trip time with [%s]\n", executeMode == Protocol::UDP ? "UDP" : "TCP");
    }    

    #ifdef _MESSAGE_
    if (isSplitMessage)
    {
        printf("------------------------------------------------------------------------------------------------------------------------------------------------------\n");
        printf("-sp, [SplitMessage] receive MessageHeader and MessageBuffer respectively\n");
    }
    #endif

	printf("======================================================================================================================================================\n");

	#ifdef _MESSAGE_
	Message receiveMessage;
    #else
    int send_seq = 0,

        recv_seq = 0;
    // 5、使用 sendto、recvfrom 交互数据
	char recvline[(argc == 1 ? DEFAULT_RECV_LENGTH : atoi(argvs[3].c_str()))],

		 sendline[(argc == 1 ? DEFAULT_SEND_LENGTH : atoi(argvs[3].c_str()))];
	#endif

    string IPAddress = "";

    g_stats.startClock();

    if (executeMode == Protocol::UDP)
    {
        // recvfrom 接收发送方的消息后的源节点信息
        struct sockaddr_in multicastReceiveSocketAddressIn;

        bzero(&multicastReceiveSocketAddressIn, sizeof(multicastReceiveSocketAddressIn));

        socklen_t multicastReceiveSocketAddressInLength = sizeof(multicastReceiveSocketAddressIn);

        while (g_stop == 0)
        {		
            #ifdef _MESSAGE_
            bzero(&receiveMessage, sizeof(Message));

            if (isSplitMessage)
            {
                ret = recvfrom(serverSocketFileDescriptor, (char*)&receiveMessage.header, sizeof(MessageHeader), 0, (struct sockaddr *)&multicastReceiveSocketAddressIn, &multicastReceiveSocketAddressInLength);

                if (ret <= 0)
                {
                    // 【修改点 2】EINTR 静默跳过，其他错误打日志
                    if (errno == EINTR) continue;

                    printf("[NetEvaluationServer] in [%s] recvfrom failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);
                    
                    continue;
                }
                else
                {			
                    src_addr = multicastReceiveSocketAddressIn.sin_addr.s_addr;

                    // 【修改点 3】主循环里不直接读 total_recv_msg_num，加锁
                    {
                        std::lock_guard<std::mutex> lk(recvStatsMutex);
                        if (total_recv_msg_num.find(src_addr) == total_recv_msg_num.end())
                            total_recv_msg_num[src_addr] = 0;
                        total_recv_msg_num[src_addr]++;
                    }

                    // 【修改点 4】控制面回调：UDP 收到包也算 rx
                    {
                        char ipBuf[INET_ADDRSTRLEN] = {0};
                        netest::inetNtoP(src_addr, ipBuf, sizeof(ipBuf));
                        netest::PeerEndpoint peer(ipBuf, "", ntohs(multicastReceiveSocketAddressIn.sin_port));
                        netest::RxDatagram dg(&receiveMessage.header, sizeof(MessageHeader),
                                              netest::nowMonotonicNs());
                        g_onRx(peer, dg);
                    }

                    // 【修改点 A】src_addr 通过 uintptr_t 传给线程，不再传全局地址
                    if (isAssociatedThread && associatedClientPool.find(src_addr) == associatedClientPool.end())
                    {
                        pthread_t associatedClientPthread;
                        int createRet = pthread_create(&associatedClientPthread, NULL,
                                                       associatedClient,
                                                       reinterpret_cast<void*>(static_cast<uintptr_t>(src_addr)));
                        if (createRet != 0)
                        {
                            printf("[NetEvaluationServer] in [%s] pthread_create failed, ret [%d], errstr [%s], in [%s] line [%d]\n",
                                   __func__, createRet, strerror(createRet), __FILE__, __LINE__);
                        }
                        else
                        {
                            associatedClientPool[src_addr] = associatedClientPthread;
                        }
                    }

                    // if (total_recv_msg_num.find(src_addr) == total_recv_msg_num.end())
                    // {
                    //     total_recv_msg_num[src_addr] = 0;
                    // }

                    // total_recv_msg_num[src_addr]++;

                    if (seq_records.find(src_addr) == seq_records.end())
                    {
                        vector<int> seq_record;
                        seq_records[src_addr] = seq_record;
                    }
                    //序号中断时间
                    if (seq_interrupt_time_records.find(src_addr) == seq_interrupt_time_records.end())
                    {
                        vector<time_t> seq_interrupt_time_record;
                        seq_interrupt_time_records[src_addr] = seq_interrupt_time_record;
                    }
                    //存储序号清零
                    // if (receiveMessage.header.remain3 == 0)
                    // {
                    // 	seq_records[src_addr].clear();
                    // }
                    //序号中断结构
                    if(seq_interrupt.find(src_addr) == seq_interrupt.end() || seq_abcense.find(src_addr) == seq_abcense.end())
                    {
                        seq_interrupt[src_addr] = 0;
                        seq_abcense[src_addr] = 0;
                    }

                    if(last_seq.find(src_addr) != last_seq.end())
                    {				
                    
                        if (isSequenceLoop)
                        {
                            if (last_seq[src_addr] != receiveMessage.header.seq)
                            {
                                seq_interrupt[src_addr]++;

                                seq_abcense[src_addr] += abs(receiveMessage.header.seq - last_seq[src_addr]);
                            }
                        }
                        else
                        {
                            if (last_seq[src_addr] != receiveMessage.header.remain3)
                            {
                                seq_interrupt[src_addr]++;

                                seq_abcense[src_addr] += abs(receiveMessage.header.remain3 - last_seq[src_addr]);
                            }
                        }
                    }						
                    
                    if (isSequenceLoop)
                    {
                        last_seq[src_addr] = receiveMessage.header.seq;
                    }
                    else
                    {
                        last_seq[src_addr] = receiveMessage.header.remain3;
                    }

                    last_seq[src_addr]++;

                    if(isSequenceLoop && last_seq[src_addr] > MAX_SEQUENCE_LOOP)
                        last_seq[src_addr] = 0;

                    if (isSequenceLoop)
                    {
                        seq_records[src_addr].push_back(receiveMessage.header.seq);
                    }
                    else
                    {
                        seq_records[src_addr].push_back(receiveMessage.header.remain3);
                    }
                    
                    //printf("receiveMessage.header.remain3: %d\n", receiveMessage.header.remain3);
                }

                ret = recvfrom(serverSocketFileDescriptor, 
                               (char*)&receiveMessage.Msg_buf, 
                               receiveMessage.header.len, 
                               0, 
                               (struct sockaddr *)&multicastReceiveSocketAddressIn, 
                               &multicastReceiveSocketAddressInLength);
                
                if (ret <= 0)
                {
                    if (errno == EINTR) continue;

                    printf("[NetEvaluationServer] in [%s] recvfrom failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);
                    
                    continue;
                }
                else
                {
                    // 【P1-2】split 模式下 body 长度也累加
                    {
                        std::lock_guard<std::mutex> lk(recvStatsMutex);

                        total_recv_msg_length[src_addr] += ret;
                    }
                }
            }		
            //----------------------------------------------------------------------------------------------------
            else
            {
                ret = recvfrom(serverSocketFileDescriptor, (char*)&receiveMessage, sizeof(Message), 0, (struct sockaddr *)&multicastReceiveSocketAddressIn, &multicastReceiveSocketAddressInLength);

                if (ret <= 0)
                {
                    // 【修改点 5】exit(-1) -> break，走主循环收尾
                    if (errno == EINTR) continue;

                    printf("[NetEvaluationServer] in [%s] recvfrom failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);
                    
                    g_stop = 1;

                    break;
                }
                else
                {	
                    // 【修改点 4】rx 回调
                    {
                        char ipBuf[INET_ADDRSTRLEN] = {0};
                        netest::inetNtoP(multicastReceiveSocketAddressIn.sin_addr.s_addr, ipBuf, sizeof(ipBuf));
                        netest::PeerEndpoint peer(ipBuf, "", ntohs(multicastReceiveSocketAddressIn.sin_port));
                        netest::RxDatagram dg(&receiveMessage, static_cast<std::size_t>(ret),
                                              netest::nowMonotonicNs());
                        g_onRx(peer, dg);
                    }

                    if (isRoundTripTime)
                    {
                        ret = sendto(serverSocketFileDescriptor, 
                                     (char*)&receiveMessage, 
                                     sizeof(MessageHeader) + receiveMessage.header.len, 
                                     0, 
                                     (struct sockaddr *)&multicastReceiveSocketAddressIn, 
                                     multicastReceiveSocketAddressInLength);

                        if (ret > 0)
                        {
                            // 【修改点 6】RTT 回发也算 tx
                            char ipBuf[INET_ADDRSTRLEN] = {0};
                            netest::inetNtoP(multicastReceiveSocketAddressIn.sin_addr.s_addr, ipBuf, sizeof(ipBuf));
                            netest::PeerEndpoint peer(ipBuf, "", ntohs(multicastReceiveSocketAddressIn.sin_port));
                            g_onTx(peer, static_cast<std::size_t>(ret));
                        }
                        else if (ret < 0 && errno != EAGAIN && errno != EWOULDBLOCK)
                        {
                            printf("[NetEvaluationServer] in [%s] sendto RTT failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n",
                                   __func__, static_cast<int>(ret), errno, strerror(errno), __FILE__, __LINE__);
                        }
                    }
        
                    src_addr = multicastReceiveSocketAddressIn.sin_addr.s_addr;

                    // 【修改点 3】加锁写共享 map
                    {
                        std::lock_guard<std::mutex> lk(recvStatsMutex);
                        if (total_recv_msg_num.find(src_addr) == total_recv_msg_num.end())
                        {
                            total_recv_msg_num[src_addr] = 0;
                            total_recv_msg_length[src_addr] = 0;
                        }
                        total_recv_msg_num[src_addr]++;
                        total_recv_msg_length[src_addr] += ret;
                    }

                    // 【修改点 A】线程参数传值
                    if (isAssociatedThread && associatedClientPool.find(src_addr) == associatedClientPool.end())
                    {
                        pthread_t associatedClientPthread;
                        int createRet = pthread_create(&associatedClientPthread, NULL,
                                                       associatedClient,
                                                       reinterpret_cast<void*>(static_cast<uintptr_t>(src_addr)));
                        if (createRet != 0)
                        {
                            printf("[NetEvaluationServer] in [%s] pthread_create failed, ret [%d], errstr [%s], in [%s] line [%d]\n",
                                   __func__, createRet, strerror(createRet), __FILE__, __LINE__);
                        }
                        else
                        {
                            associatedClientPool[src_addr] = associatedClientPthread;
                        }
                    }

                    // if (total_recv_msg_num.find(src_addr) == total_recv_msg_num.end())
                    // {
                    //     total_recv_msg_num[src_addr] = 0;

                    //     total_recv_msg_length[src_addr] = 0;
                    // }
                    
                    // total_recv_msg_num[src_addr]++;

                    // total_recv_msg_length[src_addr] += ret;

                    if (seq_records.find(src_addr) == seq_records.end())
                    {
                        vector<int> seq_record;

                        seq_records[src_addr] = seq_record;
                    }
                    //序号中断时间
                    if (seq_interrupt_time_records.find(src_addr) == seq_interrupt_time_records.end())
                    {
                        vector<time_t> seq_interrupt_time_record;
                        seq_interrupt_time_records[src_addr] = seq_interrupt_time_record;
                    }
                    //存储序号清零
                    // if (receiveMessage.header.remain3 == 0)
                    // {
                    // 	seq_records[src_addr].clear();
                    // }
                    //序号中断结构
                    if(seq_interrupt.find(src_addr) == seq_interrupt.end() || seq_abcense.find(src_addr) == seq_abcense.end())
                    {
                        seq_interrupt[src_addr] = 0;
                        seq_abcense[src_addr] = 0;
                    }

                    if(last_seq.find(src_addr) != last_seq.end())
                    {		
                        if (isSequenceLoop)
                        {
                            if (last_seq[src_addr] != receiveMessage.header.seq)
                            {
                                seq_interrupt[src_addr]++;

                                seq_interrupt_time_records[src_addr].push_back(time(NULL));
                                // seq_abcense[src_addr] += abs(receiveMessage.header.remain3 - last_seq[src_addr]);
                                int now_seq = receiveMessage.header.seq;
                                long msg_abcense = now_seq - last_seq[src_addr];
                                if (msg_abcense < 0)
                                    msg_abcense += MAX_SEQUENCE_LOOP;
                                seq_abcense[src_addr] += msg_abcense;
                            }
                        }	
                        else
                        {
                            if (last_seq[src_addr] != receiveMessage.header.remain3)
                            {
                                seq_interrupt[src_addr]++;

                                seq_interrupt_time_records[src_addr].push_back(time(NULL));
                                // seq_abcense[src_addr] += abs(receiveMessage.header.remain3 - last_seq[src_addr]);
                                int now_seq = receiveMessage.header.remain3;
                                long msg_abcense = now_seq - last_seq[src_addr];
                                if (msg_abcense < 0)
                                    msg_abcense += MAX_SEQUENCE_LOOP;
                                seq_abcense[src_addr] += msg_abcense;
                            }
                        }
                    }						
                    
                    if (isSequenceLoop)
                    {
                        last_seq[src_addr] = receiveMessage.header.seq;
                    }
                    else
                    {
                        last_seq[src_addr] = receiveMessage.header.remain3;
                    }

                    last_seq[src_addr]++;

                    //if(last_seq[src_addr] > MAX_SEQUENCE_LOOP)
                        //last_seq[src_addr] = 0;

                    if(isSequenceLoop && last_seq[src_addr] > MAX_SEQUENCE_LOOP)
                        last_seq[src_addr] = 0;

                    if (isSequenceLoop)
                    {
                        seq_records[src_addr].push_back(receiveMessage.header.seq);
                    }
                    else
                    {
                        seq_records[src_addr].push_back(receiveMessage.header.remain3);
                    }
                }
            }        
            #else
            memset(recvline, '\0', sizeof(recvline));
            ret = recvfrom(serverSocketFileDescriptor, recvline, sizeof(recvline), 0, (struct sockaddr*)&multicastReceiveSocketAddressIn, &multicastReceiveSocketAddressInLength);
            printf("[%d] recvfrom %s, ret [%d], errno [%d], errstr [%s]\n", recv_seq, ret > 0 ? "succeed" : "failed", ret, errno, strerror(errno));
            if(ret > 0)
                recv_seq++;
            //printf("recv serverSocketFileDescriptor=%d %d byte, [%s] multicastReceiveSocketAddressInLength=%d, cliIp=%s, cliPort=%d\n", serverSocketFileDescriptor, n, recvline, multicastReceiveSocketAddressInLength, inet_ntoa(multicastReceiveSocketAddressIn.sin_addr),multicastReceiveSocketAddressIn.sin_port);
            memset(sendline, '1', sizeof(sendline));
            ret = sendto(serverSocketFileDescriptor, sendline, sizeof(sendline), 0, (struct sockaddr*)&multicastReceiveSocketAddressIn, multicastReceiveSocketAddressInLength);
            printf("[%d] sendto %s, ret [%d], errno [%d], errstr [%s]\n", send_seq, ret > 0 ? "succeed" : "failed", ret, errno, strerror(errno));
            if(ret > 0)
                send_seq++;
            // usleep(1000000 / send_speed);
            #endif
        }
        // 6、离开多播组
	    // setsockopt(serverSocketFileDescriptor, IPPROTO_IP, IP_DROP_MEMBERSHIP, &mreq, sizeof(mreq));
    }
    else if (executeMode == Protocol::TCP)
    {
        // 【修改点】TCP 分支依赖 _MESSAGE_（MessageHeader / Message）
        #ifdef _MESSAGE_
        // 业务回调：只有“收到数据干什么”在这里，生命周期交给 runTcpServerLoop
        netest::TcpServerCallbacks tcpCallbacks;

        // ---------- onAccept：记录 fd → 网络序 IP ----------
        tcpCallbacks.onAccept = [](int fd, const netest::PeerEndpoint& peer)
        {
            u_int srcAddr = 0;

            if (!netest::inetPtoN(peer.ip, srcAddr))
            {
                printf("[NetEvaluationServer] in [%s] inetPtoN [%s] failed, fd [%d], in [%s] line [%d]\n",
                       __func__, peer.ip.c_str(), fd, __FILE__, __LINE__);
                return;
            }

            socketFileDescriptorInfo[fd] = NetworkSequenceIPReflection(srcAddr, peer.ip);
        };

        // ---------- onReadable：读 header + body、上报、RTT 回发、seq 统计 ----------
        tcpCallbacks.onReadable = [](int fd, const netest::PeerEndpoint& peer) -> bool
        {
            // 【重构】readAll 不再需要 realReadLength，返回值 + errno 表达状态
            MessageHeader header;
            bzero(&header, sizeof(header));

            ssize_t n = readAll(fd, &header, sizeof(header));

            if (n != static_cast<ssize_t>(sizeof(header)) || errno != 0)
            {
                printf("[NetEvaluationServer] in [%s] readAll header failed: %s (read %zd/%zu), fd [%d]\n",
                       __func__, strerror(errno), n, sizeof(header), fd);
                return false;
            }

            // 【P0-2】header.len 必须做上限检查，防恶意/错乱长度
            if (header.len < 0 || header.len > MAX_SEND_LENGTH)
            {
                printf("[NetEvaluationServer] in [%s] invalid header.len [%d], max [%d], fd [%d]\n",
                       __func__, header.len, MAX_SEND_LENGTH, fd);
                return false;
            }

            // 2. 读 body
            std::vector<char> fullMsg(sizeof(header) + static_cast<size_t>(header.len));
            memcpy(fullMsg.data(), &header, sizeof(header));

            if (header.len > 0)
            {
                n = readAll(fd, fullMsg.data() + sizeof(header),
                            static_cast<size_t>(header.len));

                if (n != static_cast<ssize_t>(header.len) || errno != 0)
                {
                    printf("[NetEvaluationServer] in [%s] readAll body failed: %s (read %zd/%d), fd [%d]\n",
                           __func__, strerror(errno), n, header.len, fd);
                    return false;
                }
            }

            // 3. 数据面 rx 上报
            {
                netest::RxDatagram dg(fullMsg.data(), fullMsg.size(),
                                      netest::nowMonotonicNs());
                g_stats.onRx(peer, dg);
            }

            // 4. RTT 回发
            if (isRoundTripTime)
            {
                // 【重构】writeAll 不再需要 realWriteLength
                //   完整写出条件：w == fullMsg.size() && errno == 0
                ssize_t w = writeAll(fd, fullMsg.data(), fullMsg.size());

                if (w != static_cast<ssize_t>(fullMsg.size()) || errno != 0)
                {
                    printf("[NetEvaluationServer] in [%s] writeAll failed: %s (wrote %zd/%zu), fd [%d]\n",
                           __func__, strerror(errno), w, fullMsg.size(), fd);
                    return false;
                }

                g_stats.onTx(peer, static_cast<std::size_t>(w));
            }

            // 5. 累加 total_recv_msg_num / total_recv_msg_length（加锁，跨线程）
            u_int srcAddr = socketFileDescriptorInfo[fd].networkSequence;
            {
                std::lock_guard<std::mutex> lk(recvStatsMutex);

                if (total_recv_msg_num.find(srcAddr) == total_recv_msg_num.end())
                {
                    total_recv_msg_num[srcAddr] = 0;
                    total_recv_msg_length[srcAddr] = 0;
                }

                total_recv_msg_num[srcAddr]++;
                total_recv_msg_length[srcAddr] += static_cast<long>(fullMsg.size());
            }

            totalReceiveAmount++;
            totalReceiveLength += static_cast<long>(fullMsg.size());

            // 6. 按源 IP 启动 associatedClient 子线程
            if (isAssociatedThread && associatedClientPool.find(srcAddr) == associatedClientPool.end())
            {
                pthread_t associatedClientPthread;

                int createRet = pthread_create(&associatedClientPthread, NULL,
                                               associatedClient,
                                               reinterpret_cast<void*>(static_cast<uintptr_t>(srcAddr)));

                if (createRet != 0)
                {
                    printf("[NetEvaluationServer] in [%s] pthread_create failed, ret [%d], errstr [%s], in [%s] line [%d]\n",
                           __func__, createRet, strerror(createRet), __FILE__, __LINE__);
                }
                else
                {
                    associatedClientPool[srcAddr] = associatedClientPthread;
                }
            }

            // 7. seq 统计（与 UDP 分支逻辑一致）
            if (seq_records.find(srcAddr) == seq_records.end())
            {
                seq_records[srcAddr] = std::vector<int>();
            }

            if (seq_interrupt_time_records.find(srcAddr) == seq_interrupt_time_records.end())
            {
                seq_interrupt_time_records[srcAddr] = std::vector<time_t>();
            }

            if (seq_interrupt.find(srcAddr) == seq_interrupt.end() || seq_abcense.find(srcAddr) == seq_abcense.end())
            {
                seq_interrupt[srcAddr] = 0;
                seq_abcense[srcAddr] = 0;
            }

            int nowSeq = isSequenceLoop ? static_cast<int>(header.seq) : static_cast<int>(header.remain3);

            if (last_seq.find(srcAddr) != last_seq.end())
            {
                if (last_seq[srcAddr] != nowSeq)
                {
                    seq_interrupt[srcAddr]++;
                    seq_interrupt_time_records[srcAddr].push_back(time(NULL));

                    long msg_abcense = static_cast<long>(nowSeq) - static_cast<long>(last_seq[srcAddr]);

                    if (msg_abcense < 0)
                    {
                        msg_abcense += MAX_SEQUENCE_LOOP;
                    }

                    seq_abcense[srcAddr] += static_cast<int>(msg_abcense);
                }
            }

            last_seq[srcAddr] = nowSeq;
            last_seq[srcAddr]++;

            if (isSequenceLoop && last_seq[srcAddr] > MAX_SEQUENCE_LOOP)
            {
                last_seq[srcAddr] = 0;
            }

            seq_records[srcAddr].push_back(nowSeq);

            return true;   // 继续
        };

        // ---------- onError：只打日志，清理交给框架 ----------
        tcpCallbacks.onError = [](int fd, const netest::PeerEndpoint& peer, uint32_t events)
        {
            printf("[NetEvaluationServer] fd [%d] from [%s:%s] events [0x%x] (ERR/HUP/RDHUP)\n",
                   fd, peer.ip.c_str(), peer.host.c_str(), events);
        };

        // ---------- onClose：清 fd → peer 映射 ----------
        tcpCallbacks.onClose = [](int fd, const netest::PeerEndpoint& peer)
        {
            printf("[NetEvaluationServer] fd [%d] from [%s:%s] closed\n",
                   fd, peer.ip.c_str(), peer.host.c_str());

            socketFileDescriptorInfo.erase(fd);
        };

        // 启动框架主循环：所有 EPOLL 生命周期由框架内部管理
        runTcpServerLoop(serverSocketFileDescriptor, tcpCallbacks, g_stop);
        #else
        printf("[NetEvaluationServer] in [%s] TCP mode requires _MESSAGE_ compilation, in [%s] line [%d]\n",
               __func__, __FILE__, __LINE__);
        #endif
    }
	// ===== 【修改点 14】收尾：停时钟、等子线程、出报告 =====
    g_stats.stopClock();

    // 【修改点 15】join 所有 associatedClient 子线程
    for (map<u_int, pthread_t>::iterator it = associatedClientPool.begin();
         it != associatedClientPool.end(); ++it)
    {
        pthread_join(it->second, NULL);
    }
    associatedClientPool.clear();

    // 7、关闭
    close(serverSocketFileDescriptor);

    // 【修改点 16】输出统计
    netest::StatsSnapshot snap = g_stats.snapshot();
    netest::Stats::report(snap, std::cout);

    // seq 统计（netES 独有）
    printExecuteResult();

    return 0;
}
