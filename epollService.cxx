// Copyright 2026 XinYang1065897989
// Licensed under the Apache License, Version 2.0
// See LICENSE file in the project root for full license information.

#include <string.h>
#include <fcntl.h>
#include <errno.h>
#include <stack>
#include <time.h>
#include <regex>
#include <mutex>

#include "epollService.h"
using namespace std;
// 关于 send/sendto/sendmsg 函数的 flag 标志位
// MSG_CONFIRM:
// 触发 ARP 确认:当在发送函数中设置 MSG_CONFIRM 标志时，内核会认为该数据包是对之前收到的邻居请求（如 ARP 请求）的响应。这会强制更新邻居子系统（Neighbour Subsystem）的状态，将对应的邻居缓存条目标记为“可达”（reachable），从而避免后续不必要的 ARP 广播查询。
// 适用场景‌:该标志通常用于无连接协议（如 UDP），特别是在需要显式告知内核“路径已验证”的场景中。对于 TCP 套接字，由于连接状态由协议栈自动维护，该标志通常无效或被忽略。
// 性能优化‌:在网络通信频繁或 ARP 缓存超时较短的环境中，正确使用 MSG_CONFIRM 可以减少网络中的 ARP 请求流量，降低延迟并提升吞吐量。
// MSG_DONTROUTE:
// 发送消息时不使用常规路由表
// MSG_DONTWAIT:
// 本次发送设置为非阻塞方式,与 O_NONBLOCK 区别, O_NONBLOCK 为永久设置, 该设置仅限单次.
// MSG_MORE:
// 主要应用于 ‌TCP 套接字‌。它的核心作用是告诉内核：‌当前发送的数据并不是完整的消息，后续还有更多数据需要发送，因此内核应暂缓发送 TCP 包，以便将多次写入的数据合并为一个更大的 TCP 段‌。
// 减少网络小包（Small Packets）‌：通过设置 MSG_MORE，应用程序可以将多次小的 send 调用合并，避免产生过多的 TCP 小包，从而降低网络 overhead，提高吞吐量。
// ‌触发 Nagle 算法的优化‌：虽然 TCP 默认开启 Nagle 算法（自动合并小包），但在某些场景下（如关闭了 TCP_NODELAY 或需要更精细控制），显式使用 MSG_MORE 可以更明确地控制数据合并行为。
// ‌适用场景‌：常用于构建应用层协议时，分多次填充消息头、消息体等部分，最后一次性发送完整报文。
// MSG_EOR:
// End-of-Record,适用于 SOCK_SEQPACKET 类型的套接字 (如:SCTP). 在此类套接字中，数据保持记录边界，MSG_EOR 帮助应用程序明确区分不同的数据记录。接收端接收到该标志位后, 表示当前接收到的数据完整构成了一个记录 。‌‌
// MSG_NOSIGNAL:
// SIGPIPE信号通常在尝试向一个已关闭的连接写入数据时发生。例如，如果你在一个TCP客户端中尝试向服务器发送数据，但服务器已经关闭了连接，这时客户端的写操作会触发SIGPIPE信号。默认情况下，这个信号会导致程序异常终止。
// 可以通过传递MSG_NOSIGNAL标志来避免生成SIGPIPE信号。
// MSG_OOB:
// Out-of-Band 带外数据,https://blog.csdn.net/farsight_2098/article/details/153043431
// MSG_FASTOPEN:
// 在 Linux C++ 开发中，MSG_FASTOPEN 是用于触发 ‌TCP Fast Open (TFO)‌ 的关键标志位，它允许客户端在建立连接的 SYN 包中直接携带应用数据，从而减少一个 RTT（往返时延），显著提升短连接场景下的性能。
// 核心使用条件与机制
// ‌内核与库支持‌：必须运行在 ‌Linux 内核 3.7+‌ 且 glibc 版本 ‌≥ 2.23‌，否则 MSG_FASTOPEN 宏定义或系统调用将不可用 。
// ‌替代传统连接流程‌：不能使用标准的 connect() followed by send() 序列。必须直接使用 sendto() 系统调用，并将 MSG_FASTOPEN 作为标志位传入，以此原子性地发起连接并发送数据 。
// ‌首次连接行为‌：若客户端尚未缓存服务端的 TFO Cookie，内核会自动降级为标准三次握手以获取 Cookie，后续同源连接才能真正生效 TFO 。‌‌
// 服务端与系统配置要求
// 仅客户端代码正确是不够的，全链路需满足以下条件才能生效：
// ‌系统级启用‌：执行 sysctl -w net.ipv4.tcp_fastopen=3 开启双向支持（1 为仅客户端，2 为仅服务端，3 为双向）。
// ‌服务端 Socket 配置‌：服务端代码必须在 listen() 之前调用 setsockopt() 启用 TCP_FASTOPEN 队列，例如 Nginx 需配置 fastopen=256，自研 C++ 服务需手动设置队列长度（建议 5–128）。
// ‌验证生效‌：可通过 tcpdump 抓包观察 SYN 包长度是否大于 60 字节（含数据），或在 Wireshark 中确认 TCP Options 包含 TFO Cookie 字段 。‌‌
// 若上述任一环节缺失（如内核参数为 0、服务端未设 socket 选项、或客户端仍用 connect()），TFO 功能将静默失效，退化为普通 TCP 连接 。‌‌
// recv/recvfrom/recvmsg 函数的 flag 标志位
// MSG_CMSG_CLOEXEC:
// 用于设置文件描述符标志的辅助消息选项（CMSG）。这个选项通常与 sendmsg() 或 recvmsg() 函数一起使用，用于在发送或接收消息时控制文件描述符的 FD_CLOEXEC 标志。
// 解释
// ‌FD_CLOEXEC‌ 是一个文件描述符标志，当设置时，表示在执行 exec() 函数系列（如 execve()）时，该文件描述符应该被关闭。这是为了防止在执行新程序时，由于继承了旧的打开文件描述符而导致的潜在问题。
// ‌MSG_CMSG_CLOEXEC‌ 是一个辅助消息选项，它允许你在发送或接收消息时设置 FD_CLOEXEC 标志。这对于通过套接字传递文件描述符尤其有用，因为这样可以在不直接继承这些文件描述符的情况下执行新的程序。
// MSG_DONTWAIT:
// 同上
// MSG_ERRQUEUE:
// 用于在recvmsg()或recv()函数中，从辅助队列中接收错误消息。辅助队列（error queue）是内核用于存储与特定套接字相关的各种错误消息的结构。这些错误消息通常是由于网络问题（如ICMP错误消息）或其他类型的套接字异常（例如，接收到了一个不属于当前套接字的ICMP端口不可达消息）引起的。
// 使用以下方式进行绑定
// int on = 1;
// if (setsockopt(sockfd, SOL_IP, IP_RECVERR, &on, sizeof(on)) == -1) {
//     perror("setsockopt");
//     close(sockfd);
//     return -1;
// }
// while ((ret = recvmsg(sockfd, &msg, MSG_ERRQUEUE)) >= 0) {
//     if (ret == 0) { // 处理可能的空消息（在某些系统上可能发生）
//         continue;
//     }
//     // 处理错误消息，例如打印出来或根据需要进行其他处理
//     struct sock_extended_err *err = (struct sock_extended_err *)CMSG_DATA(CMSG_FIRSTHDR(&msg));
//     perror("Error occurred"); // 或者其他错误处理方式
// }
// 使用MSG_ERRQUEUE时，通常需要处理可能的空消息返回（ret == 0），这通常发生在内核试图发送一个ICMP错误但发现没有足够的空间在套接字的接收队列中存放它时。
// 你可能需要处理不同类型的ICMP错误消息，例如目的地不可达、超时等。这可以通过检查sock_extended_err结构中的ee_origin和ee_type以及ee_code字段来实现。
// 在使用完套接字后，确保关闭它以释放资源。
// 通过上述步骤，你可以在你的C++ Linux应用程序中有效地处理网络错误消息。
// MSG_OOB:
// 同上
// MSG_PEEK:
// 用于‌查看接收缓冲区队头的数据而不将其从队列中移除‌
// MSG_TRUNC:
// 即使提供的缓冲区太小导致数据被截断，函数返回值也会返回数据包的实际完整长度‌，而不是实际拷贝到缓冲区的字节数。
// 核心特性与用途
// ‌真实长度反馈‌：当使用 MSG_TRUNC 时，如果接收到的数据包长度大于缓冲区大小，内核会丢弃超出部分，但函数的返回值是‌原始数据包的总长度‌。这使得程序可以判断是否发生了截断，并根据真实长度动态分配足够的缓冲区重新接收，避免数据丢失。
// ‌适用场景‌：该标志主要对‌数据包套接字‌（Packet Sockets）和 ‌UDP 套接字‌有效。在 TCP 流式套接字中，由于没有消息边界概念，该标志的行为可能不同或不适用。
// ‌配合使用‌：常与 MSG_PEEK 结合使用。先用 MSG_PEEK | MSG_TRUNC 探测数据包的真实长度而不消耗数据，若缓冲区足够则正式接收，若不足则扩容后再接收 。‌‌
// 典型代码逻辑
// 在处理 UDP 数据包时，利用 MSG_TRUNC 可以实现自适应缓冲区大小：
// ‌探测长度‌：调用 recvfrom 传入 MSG_PEEK | MSG_TRUNC，缓冲区指针可为 nullptr 或任意小缓冲区，返回值即为包的真实长度。
// ‌判断扩容‌：比较返回长度与当前缓冲区大小。若长度更大，则动态分配新缓冲区。
// ‌正式接收‌：使用足够大的缓冲区再次调用 recvfrom 获取完整数据。
// 告诉系统在返回之前，需要收到完整的消息。这通常用于确保接收到的数据是完整的，特别是在使用面向连接的协议（如 TCP）
// 使用 MSG_WAITALL 时，如果底层网络条件不允许一次性接收所有数据（例如，对方发送的数据量小于请求量或者连接中断），调用将阻塞直到所有数据到达或发生错误。这可能导致程序在等待数据时暂停执行。因此，在性能敏感或需要非阻塞行为的场景中，需要谨慎使用。
// 如果不使用 MSG_WAITALL，recv() 或 recvmsg() 可能在接收到部分数据后立即返回，这可能使得数据的完整性无法保证。在这种情况下，你需要自己实现数据的完整性检查或确保每次发送的数据量足够大。
// 在某些情况下，特别是在高延迟网络或非实时应用中，使用 MSG_WAITALL 可以简化编程模型，因为它减少了处理不完整数据的需要。但在实时应用中，可能需要更精细的控制来平衡延迟和可靠性。

// 协议映射关系
map<Protocol, string> protocolReflection = 
{
    {Protocol::ICMP, "ICMP"},

    {Protocol::TCP,  "TCP"},

    {Protocol::UDP,  "UDP"}
};

bool isValidIPAddress(const string &source)
{
    regex patternIP("((25[0-5]|2[0-4][0-9]|[01]?[0-9][0-9]?)\\.){3}(?:25[0-5]|2[0-4][0-9]|[01]?[0-9][0-9]?)");

    return regex_match(source, patternIP);
}

int IPAddressToNetworkSequence(const char *__restrict__ source, 
                               const size_t& scale, 
                               u_int& destination)
{
    int ret;
    //IPv4地址最短7位
    if (scale < 7)
    {
        printf("[EpollService] in [%s] input IPAddress scale [%ld] error, in [%s] line [%d]!\n", __func__, scale, __FILE__, __LINE__);

        ret = 0;
    }
    else
    {
        destination = inet_addr(source);

        ret = 1;
    }   
    
    return ret;
}

int IPAddressToNetworkSequence(const string& source, u_int& destination)
{
    int ret;

    size_t scale = source.size();
    //IPv4地址最短7位
    if (scale < 7)
    {
        printf("[EpollService] in [%s] input IPAddress scale [%ld] error, in [%s] line [%d]!\n", __func__, scale, __FILE__, __LINE__);

        ret = 0;
    }
    else
    {
        ret = IPAddressToNetworkSequence(source.c_str(), source.size(), destination);
    }

    return ret;
}

int networkSequenceToIPAddress(const u_int& source, char* destination, const size_t& scale)
{
    int ret;
    //IPv4地址最长15位
    if (scale < 15)
    {
        printf("[EpollService] in [%s] output IPAddress scale [%ld] error, in [%s] line [%d]!\n", __func__, scale, __FILE__, __LINE__);

        ret = 0;
    }
    else
    {
        struct sockaddr_in socketAddressIn;

        socketAddressIn.sin_addr.s_addr = source;
        //这里不能使用数组变量引用,会清空数组地址
        bzero(destination, scale);

        ret = snprintf(destination, scale, "%s", inet_ntoa(socketAddressIn.sin_addr));
    }

    return ret;
}

int networkSequenceToIPAddress(const u_int& source, string& destination)
{
    char IPAddressChars[16];

    int ret = networkSequenceToIPAddress(source, IPAddressChars, sizeof(IPAddressChars));

    destination = IPAddressChars;

    return ret;
}
//存储IP地址与节点名称的映射关系
map<string, string>hostNameToIPAddress;
//从/ect/hosts文件中读取DNS解析方法
int getHostsFromFile()
{
	//文件名
    string filename = "/etc/hosts",
		   //以行为单位的字符串
           line;
	//打开文件
    ifstream fileStream(filename);
    //文件打开失败
    if (!fileStream.is_open())
    {
        printf("[EpollService] in [%s] file [%s] open failed, errno [%d], errstr [%s], in [%s] line [%d]!\n", __func__, filename.c_str(), errno, strerror(errno), __FILE__, __LINE__);

        return -1;
    }
    char ch;    
	//判断当前是否为注释内容,false:注释,true:非注释
    bool isAnnotaion = false;
	//清空映射关系
	hostNameToIPAddress.clear();
	//未读至文件末尾
    while (fileStream.peek() != EOF)
    {
        ch = fileStream.get();
		//读取到字符'\0'
        if(ch == '\0')
			//退出循环
            break;
		//读取到字符'#'
        else if(ch == '#')
        {
			//将后续读取到的字符视为注释
            isAnnotaion = true;
			//继续读取下一字符
            continue;
        }
		//读取到换行符
        else if(ch == '\n')
        {
			//将后续读取到的字符视为常规文件内容
            isAnnotaion = false;
			//读取到的以行为单位的字符串内容不为空
            if(line.length() > 0)
            {                
                string IPAddress,

                       nodeName;                
				//匹配IP地址的正则表达式(连续的一个或多个数字||小数点||连续的一个或多个数字||小数点||连续的一个或多个数字||小数点||连续的一个或多个数字)
                //将【(25[0-5]|2[0-4]\d|1\d{2}|[1-9]?\d)】命名为规则A
                //25[0-5] ==> 前两位数字为2和5时,保证第三位数字为[0-5](包含)
                //2[0-4]\d ==> 第一位数字为2时,保证第二位数字为[0-4](包含),保证第三位为数字
                //1\d{2} ==> 第一位数字为1时,保证第二、三位为两位连续数字
                //[1-9]?\d ==> 第一位数字为[1-9](包含)时,保证后续只有一位数字
                //将【A\.】命名为规则B
                //规则B连续匹配三次
                //规则A匹配一次
                //至此,完整的IP地址匹配完毕
                regex patternIP("((25[0-5]|2[0-4][0-9]|[01]?[0-9][0-9]?)\\.){3}(?:25[0-5]|2[0-4][0-9]|[01]?[0-9][0-9]?)"),
					  //匹配节点名称的正则表达式(连续的一个或多个(小写字母|大写字母|数字)||小数点||连续的一个或多个(小写字母|大写字母|数字)||小数点||连续的一个或多个(小写字母|大写字母|数字)||小数点||连续的一个或多个(小写字母|大写字母|数字))
                      patternNode("[a-zA-Z0-9]+\\-[a-zA-Z0-9]+");
				//匹配成功的结构体
                smatch match;
				//匹配IP地址
                if(regex_search(line, match, patternIP))
                    IPAddress = match.str();
				//匹配节点名称
                if(regex_search(line, match, patternNode))
                    nodeName = match.str();
				//IP地址与节点名称均匹配成功
                if(IPAddress.length() > 0 && nodeName.length() > 0)                    
					//存储IP地址与节点名称的映射关系
                    hostNameToIPAddress[IPAddress] = nodeName;

                // printf("%s:%s\n", IPAddress.c_str(), nodeName.c_str());
                //清空读取的一行内容
                line.clear();
            } 
			//继续读取下一字符           
            continue;
        }
		//常规字符
        else
        {
			//该字符非注释内容
            if(!isAnnotaion)
				//写入当前以行为单位的字符串
                line.push_back(ch);
        }
    }
	//关闭文件
	fileStream.close();
	//返回解析结果
    return hostNameToIPAddress.size();
}

int getHostNamebyIPAddress(char *&hostName, const char *&IPAddress)
{
    // 目前不知道 hostName 的长度
    // bzero(hostName, sizeof(hostName));

    string hostNameString,

           IPAddressString = IPAddress;

    int ret = getHostNamebyIPAddress(hostNameString, IPAddressString);

    if (ret > 0)
    {
        ret = snprintf(hostName, hostNameString.size(), "%s", hostNameString.c_str());
    }

    return ret;
}
// 【P1-2】保护 hostNameToIPAddress 跨线程访问
//   runTcpServerLoop（主线程）和 associatedClient（子线程）都会调用
//   getHostNamebyIPAddress，必须加锁
static std::mutex g_hostNameMutex;
//根据传入的IP地址s_addr查询节点名称,查询成功则将节点名称写入hostName,查询失败返回-1
int getHostNamebyIPAddress(string &hostName, const string &IPAddress)
{
    // 【P1-2】加锁保护 hostNameToIPAddress 和懒加载
    std::lock_guard<std::mutex> lk(g_hostNameMutex);
    hostName = "";
    //未执行DNS解析
    if(hostNameToIPAddress.size() <= 0)
    {
        //清空IP地址与节点名称的映射关系
        hostNameToIPAddress.clear();
        //执行DNS解析
        getHostsFromFile();
    }
    //在IP地址与节点名称的映射关系中查找传入IP地址的映射信息
    if(hostNameToIPAddress.find(IPAddress) == hostNameToIPAddress.end())
        //查询失败
        return -1;
    //查询成功
    hostName = hostNameToIPAddress[IPAddress];
	// strncpy(hostName, hostNameToIPAddress[IPAddress].c_str(), hostNameToIPAddress[IPAddress].length());    
    return 1;
}
//根据传入的节点名称hostName查询IP地址,查询成功则将IP地址写入s_addr,查询失败返回-1
int getIPAddressbyHostName(char *s_addr, const char *hostName)
{
    // 【P1】加锁，与 getHostNamebyIPAddress 保持一致的线程安全语义
    std::lock_guard<std::mutex> lk(g_hostNameMutex);
    //未执行DNS解析
    if(hostNameToIPAddress.size() <= 0)
    {
        //清空IP地址与节点名称的映射关系
        hostNameToIPAddress.clear();
        //执行DNS解析
        getHostsFromFile();
    }
    //遍历IP地址与节点名称的映射关系
	// for(map<string, string>::iterator it = hostNameToIPAddress.begin(); it != hostNameToIPAddress.end(); it++)
    for (const auto &item : hostNameToIPAddress)
    {
        if(strcmp(hostName, item.second.c_str()) == 0)
		{
            //匹配成功,将IP地址写入s_addr
			strncpy(s_addr, item.first.c_str(), item.first.length());
            //终止函数并返回结果
			return 1;
		}
    }
        //比较传入参数hostName与节点名称是否匹配
		
    //查询失败
	return -1;
}

bool portVerification(const int &port)
{
    return (port > 0 && port < MAX_SOCKET_PORT);
}

bool portVerification(const string &source)
{
    bool ret = isNumber(source);
    if(!ret)
        return ret;
    
    int target = stringToInt(source);
    ret = portVerification(target);
    return ret;
}

bool ipVerification(const string &source)
{
    regex patternNumber("((25[0-5]|2[0-4][0-9]|[01]?[0-9][0-9]?)\\.){3}(?:25[0-5]|2[0-4][0-9]|[01]?[0-9][0-9]?)");
    //整字符串匹配
    bool ret = regex_match(source, patternNumber);
	return ret;
}

bool ipVerification(const char* source)
{
    string target = source;    
    //整字符串匹配
    bool ret = ipVerification(target);
	return ret;
}

int TCPServerInitialization(const int &port)
{
    //用于开发和调试阶段,运行阶段应该注释掉
    // assert(ip);
    //TCP套接字
    int sockFd = socket(AF_INET, SOCK_STREAM, 0);

    if(sockFd < 0)
    {
        printf("[EpollService] in [%s] socket create failed, sockFd [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, sockFd, errno, strerror(errno), __FILE__, __LINE__);
        
        return -1;
    }
 
    struct sockaddr_in sockAddrIn;

    sockAddrIn.sin_port = htons(port);
    sockAddrIn.sin_family = AF_INET;
    sockAddrIn.sin_addr.s_addr = INADDR_ANY;

    int option = 1,
    
        ret;  //设置为接口复用

    ret = setsockopt(sockFd, SOL_SOCKET, SO_REUSEADDR, &option, sizeof(option));

    if(ret < 0)
    {
        printf("[EpollService] in [%s] setsockopt [SO_REUSEADDR] sockFd [%d] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, sockFd, ret, errno, strerror(errno), __FILE__, __LINE__);
        
        return -2;
    }

    ret = bind(sockFd, (struct sockaddr*)&sockAddrIn, sizeof(sockAddrIn));

    if(ret < 0)
    {
        printf("[EpollService] in [%s] bind sockFd [%d] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, sockFd, ret, errno, strerror(errno), __FILE__, __LINE__);
        return -3;
    }

    ret = listen(sockFd, MAX_LISTEN);

    if(ret < 0)
    {
        printf("[EpollService] in [%s] listen sockFd [%d] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, sockFd, ret, errno, strerror(errno), __FILE__, __LINE__);

        return -4;
    }

    return sockFd;
}
// TCP 客户端套接字初始化[阻塞]
int TCPClientInitialization(const string &IPAddress, const int &port)
{
    //TCP套接字
    int sockFd = socket(AF_INET, SOCK_STREAM, 0);

    if(sockFd < 0)
    {
        printf("[EpollService] in [%s] socket create failed, sockFd [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, sockFd, errno, strerror(errno), __FILE__, __LINE__);
        
        return -1;
    }

    u_int IPAddressNetworkSequence = 0;

    IPAddressToNetworkSequence(IPAddress.c_str(), IPAddressNetworkSequence);

    struct sockaddr_in sockAddrIn;

    socklen_t sockAddrInLength = sizeof(sockAddrIn);

    sockAddrIn.sin_family = AF_INET;
    sockAddrIn.sin_port = htons(port);
    sockAddrIn.sin_addr.s_addr = IPAddressNetworkSequence;

    string sourceNodeName;

    getHostNamebyIPAddress(sourceNodeName, IPAddress);

    int ret = connect(sockFd, (struct sockaddr*)&sockAddrIn, sockAddrInLength);

    if(ret < 0)
    {      
        printf("[EpollService] in [%s] connect to [%s:%s] failed, fd [%d], port [%d], ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, sourceNodeName.c_str(), IPAddress.c_str(), sockFd, port, ret, errno, strerror(errno), __FILE__, __LINE__);
        //此处应该添加告警
        return ret;
    }

    return sockFd;
}

int UDPClientInitialization(const string &IPAddress, const int &port, struct sockaddr_in &sockAddrIn)
{
    // 1、创建 UDP 套接字 socket
    int sockFd = socket(AF_INET, SOCK_DGRAM, 0),
    
        ret;
        
    if(sockFd < 0)
    {
        printf("[EpollService] in [%s] socket create failed, sockFd [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, sockFd, errno, strerror(errno), __FILE__, __LINE__);

        return -2;
    }
    // 2、准备多播组地址和端口
    bzero(&sockAddrIn, sizeof(sockAddrIn));

    sockAddrIn.sin_family = AF_INET;
    //sockAddrIn.sin_addr.s_addr = inet_addr((argc == 1 ? "227.227.227.227" : argvs[1].c_str()));
    sockAddrIn.sin_port = htons(port);

    // multicastSendSocketAddressInLength = sizeof(sockAddrIn);

    ret = inet_pton(AF_INET, IPAddress.c_str(), &sockAddrIn.sin_addr);

    if (ret <= 0)
    {
        printf("[EpollService] in [%s] inet_pton failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

        return -5;
    }

    // // 客户端无需加入组播组
    // // 4、加入多播组 239.0.1.1
	// struct ip_mreq mreq;
	// mreq.imr_multiaddr.s_addr = inet_addr((argc == 1 ? "227.227.227.227" : argvs[1].c_str()));	// 多播组的IP地址
    // mreq.imr_interface.s_addr = htonl(INADDR_ANY);		// 加入的客服端主机IP地址

    // ret = setsockopt(clientSocketFileDescriptor, IPPROTO_IP, IP_ADD_MEMBERSHIP, &mreq, sizeof(mreq));

    // if (ret < 0)
    // {
    //     printf("[EpollService] in [%s] setsockopt IP_ADD_MEMBERSHIP failed, ret [%d], errno [%d], in [%s], line [%d]\n", __func__, ret, errno, __FILE__, __LINE__);

    //     return -4;
    // }

    return sockFd;
}

int ICMPInitialization(const string &IPAddress, struct sockaddr_in &sockAddrIn)
{
    int ret;

    ret = capacitySetup(CAP_NET_RAW, true);

    if (ret < 0)
    {
        printf("[EpollService] in [%s] capacitySetup [CAP_NET_RAW] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

        return ret;
    }
    // ICMP 协议与 IP 协议同属 IP 层(网络层)
    int socketFileDescriptor = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);

    if (socketFileDescriptor < 0)
    {
        printf("[EpollService] in [%s] socket create failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, socketFileDescriptor, errno, strerror(errno), __FILE__, __LINE__);

        return socketFileDescriptor;
    }
    
    ret = capacitySetup(CAP_NET_RAW, false);

    if (ret < 0)
    {
        printf("[EpollService] in [%s] capacitySetup [CAP_NET_RAW] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

        return ret;
    }
    
    sockAddrIn.sin_family = AF_INET;

    IPAddressToNetworkSequence(IPAddress, sockAddrIn.sin_addr.s_addr);
    // 本方法设置过滤器, 在内核态层面过滤 ICMP 请求包
    // 其他方法, 使用 SOCK_DGRAM, 操作系统会自动过滤 ICMP 请求包, 但无法设置 IP 头
    struct sock_filter filter[] = {
        // 加载 ICMP type 字段（偏移 20, 1 字节）
        BPF_STMT(BPF_LD | BPF_B | BPF_ABS, 20),
        // 如果 type == 0（Echo Reply），跳到接受
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, 0, 0, 1),
        // 接受（返回包长度 0xFFFF）
        BPF_STMT(BPF_RET | BPF_K, 0xFFFF),
        // 丢弃（返回 0）
        BPF_STMT(BPF_RET | BPF_K, 0),
    };

    struct sock_fprog bpf = {
        .len = sizeof(filter) / sizeof(filter[0]),
        .filter = filter,
    };

    ret = setsockopt(socketFileDescriptor, SOL_SOCKET, SO_ATTACH_FILTER, &bpf, sizeof(bpf));

    if (ret < 0)
    {
        printf("[EpollService] in [%s] setsockopt [SO_ATTACH_FILTER] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, socketFileDescriptor, errno, strerror(errno), __FILE__, __LINE__);

        close(socketFileDescriptor);

        return ret;
    }

    return socketFileDescriptor;
}
// 校验和
int ICMPPacketCheckSum(const void *__restrict__ const source, const size_t &scale, unsigned short &destination)
{
    unsigned long checkSum = 0;
    
    size_t scaleData = scale;

    unsigned short *sourcePointer = (unsigned short *) source;
    // 把 ICMP 报头二进制数据以 2 字节为单位累加
    while (scaleData > 1)
    {
        checkSum += *sourcePointer++;

        scaleData -= 2;
    }
    /*
     * 若 ICMP 报头字节数为奇数, 会剩下最后 1 字节
     * 把最后 1 个字节视为一个 2 字节数据的高字节
     * 这 2 字节数据的低字节为 0, 继续累加
     */
    if (scaleData == 1)
    {
        checkSum += *(unsigned char *) sourcePointer;
    }
    // 高低位相加
    checkSum = (checkSum >> 16) + (checkSum & 0xffff);
    // 上一步溢出时, 激昂溢出位也加入校验和
    checkSum += (checkSum >> 16);
    // 注意类型转换, 现在的校验和为 16 位
    destination = ~checkSum;

    return 1;
}

uint16_t ICMPSendSequence = 0,

         ICMPReceiveSequence = 0;

int ICMPToChars(const ICMPDatagram &source, char *__restrict__ const destination, size_t &destinationScale)
{
    char *destinationPointer = destination;

    const size_t headerScale = sizeof(source.header);

    memcpy(destinationPointer, &(source.header), headerScale);

    destinationPointer += headerScale;

    memcpy(destinationPointer, source.data.c_str(), source.header.dataScale);

    destinationScale = headerScale + source.header.dataScale;

    return 1;
}

int charsToICMP(const char *__restrict__ const source, const size_t &sourceScale, ICMPDatagram &destination)
{
    const char *sourcePointer = source;

    const size_t headerScale = sizeof(destination.header);

    memcpy(&(destination.header), sourcePointer, headerScale);

    sourcePointer += headerScale;

    destination.data = string(static_cast<const char*>(sourcePointer), sourceScale - headerScale);

    return 1;
}
// ICMP 发送[预期]内容 source
int ICMPSend(const int &socketFileDescriptor, const void *__restrict__ const source, const size_t &sourceScale, const struct sockaddr_in &destination, const size_t &destinationScale)
{
    if (sourceScale > MAX_ICMP_DATAGRAM_SCALE)
    {
        printf("[EpollService] in [%s] scale of [ICMP] out-of-range, max scale [%ld], input scale [%ld], in [%s] line [%d]\n", __func__, (size_t)MAX_ICMP_DATAGRAM_SCALE, sourceScale, __FILE__, __LINE__);

        return -1;
    }
    // struct icmp {
    //     // 1 字节
    //     uint8_t icmp_type;
    //     // 1 字节
    //     uint8_t icmp_code;
    //     // 2 字节
    //     uint16_t icmp_cksum;
    //     // 2 字节
    //     uint16_t icmp_id;
    //     // 2 字节
    //     uint16_t icmp_seq;
    // };
    // struct icmp ICMPPacket;

    ICMPDatagram ICMPDatagramObject;

    ICMPDatagramObject.header.ICMPHeader.type = ICMP_ECHO;

    ICMPDatagramObject.header.ICMPHeader.code = 0;

    ICMPDatagramObject.header.ICMPHeader.un.echo.id = getpid();

    ICMPDatagramObject.header.ICMPHeader.un.echo.sequence = ICMPSendSequence++;

    ICMPDatagramObject.header.ICMPHeader.checksum = 0;

    ICMPDatagramObject.header.dataScale = sourceScale;

    // ICMP 类型[回显]
    // 0 Echo Reply
    // 3 Destination Unreachable *
    // 4 Source Quench *
    // 5 Redirect
    // 8 Echo Request
    // B Time Exceeded *
    // C Parameter Problem *
    // D Timestamp Request
    // E Timestamp Reply
    // F Info Request
    // G Info Reply
    // H Address Mask Request
    // I Address Mask Reply
    // ICMPPacket.icmp_type = ICMP_ECHO;
    // // ICMP 编码 (如果目标地址不可达的具体原因)
    // ICMPPacket.icmp_code = 0;
    // // ICMP 校验和, 覆盖整个 ICMP 保报文
    // ICMPPacket.icmp_cksum = 0;
    // // ICMP 序号
    // ICMPPacket.icmp_seq = 0;
    // // ICMP 标志位
    // ICMPPacket.icmp_id = getpid();

    ICMPDatagramObject.data = string(static_cast<const char*>(source), sourceScale);

    char ICMPBuffer[MAX_ICMP_DATAGRAM_SCALE];

    bzero(&ICMPBuffer, sizeof(ICMPBuffer));

    size_t finalScale = 0;
    // 
    ICMPToChars(ICMPDatagramObject, ICMPBuffer, finalScale);

    unsigned short checksum = 0;

    ICMPPacketCheckSum(&ICMPBuffer, finalScale, checksum);

    ICMPDatagramObject.header.ICMPHeader.checksum = checksum;

    bzero(&ICMPBuffer, sizeof(ICMPBuffer));

    ICMPToChars(ICMPDatagramObject, ICMPBuffer, finalScale);

    // ICMPDatagramObject.header.print();

    ssize_t ret = sendto(socketFileDescriptor, &ICMPBuffer, finalScale, 0, (struct sockaddr *)&destination, destinationScale);

    if (ret < 0)
    {
        printf("[EpollService] in [%s] sendto [] failed, ret [%ld], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

        return ret;
    }
    // else
    // {
    //     printf("[EpollService] in [%s] sendto [] succeed, ret [%ld], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);
    // }

    return 1;
}

int ICMPReceive(const int &socketFileDescriptor, void *__restrict__ destination, size_t &destinationScale, struct sockaddr_in &source, socklen_t &sourceScale)
{
    //
    char IPBuffer[MAX_ICMP_DATAGRAM_SCALE + sizeof(iphdr)];

    bzero(&IPBuffer, sizeof(IPBuffer));

    ssize_t ret = recvfrom(socketFileDescriptor, &IPBuffer, sizeof(IPBuffer), 0, (struct sockaddr *)&source, &sourceScale);
    // 接收 IP 包
    if (ret < 0)
    {
        printf("[EpollService] in [%s] recvfrom [IPBuffer] failed, ret [%ld], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

        return ret;
    }
    // else
    // {
    //     printf("[EpollService] in [%s] recvfrom [IPBuffer] succeed, ret [%ld], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, ret, errno, strerror(errno), __FILE__, __LINE__);
    // }

    struct iphdr *IPHeaderPointer = (struct iphdr *)IPBuffer;

    if (IPHeaderPointer->protocol != IPPROTO_ICMP) 
    {
        printf("[EpollService] in [%s] protocol of [IP] error, expect [%d], actual [%d], in [%s] line [%d]\n", __func__, IPPROTO_ICMP, IPHeaderPointer->protocol, __FILE__, __LINE__);

        return -1;
    }
    // IP 头长度
    unsigned short IPHeaderScale = IPHeaderPointer->ihl * 4;

    char ICMPBuffer[MAX_ICMP_DATAGRAM_SCALE];

    bzero(&ICMPBuffer, sizeof(ICMPBuffer));

    size_t finalScale = ret - IPHeaderScale;

    memcpy(ICMPBuffer, IPBuffer + IPHeaderScale, finalScale);

    ICMPDatagram ICMPDatagramObject;

    charsToICMP(ICMPBuffer, finalScale, ICMPDatagramObject);

    // ICMPDatagramObject.header.print();

    if (ICMPDatagramObject.header.ICMPHeader.type != ICMP_ECHOREPLY)
    {
        printf("[EpollService] in [%s] type of [ICMP] error, expect [%d], actual [%d], in [%s] line [%d]\n", __func__, ICMP_ECHOREPLY, ICMPDatagramObject.header.ICMPHeader.type, __FILE__, __LINE__);

        return -1;
    }

    if (ICMPDatagramObject.header.ICMPHeader.un.echo.sequence != ICMPReceiveSequence)
    {
        printf("[EpollService] in [%s] sequence of [ICMP] error, expect [%d], actual [%d], in [%s] line [%d]\n", __func__, ICMPReceiveSequence, ICMPDatagramObject.header.ICMPHeader.un.echo.sequence, __FILE__, __LINE__);

        return -1;
    }

    unsigned short expectChecksum = ICMPDatagramObject.header.ICMPHeader.checksum,
    
                   actualChecksum = 0;

    ICMPDatagramObject.header.ICMPHeader.checksum = 0;

    // const size_t finalScale = sizeof(ICMPDatagramPointer->header) + ICMPDatagramPointer->header.dataScale;

    bzero(&ICMPBuffer, sizeof(ICMPBuffer));

    ICMPToChars(ICMPDatagramObject, ICMPBuffer, finalScale);

    ICMPPacketCheckSum(ICMPBuffer, finalScale, actualChecksum);

    if (expectChecksum != actualChecksum)
    {
        printf("[EpollService] in [%s] ICMPPacketCheckSum [ICMP] failed, expect [%u], actual [%u], in [%s] line [%d]\n", __func__, expectChecksum, actualChecksum, __FILE__, __LINE__);

        return -1;
    }

    ICMPReceiveSequence++;
    // // 无须赋值
    // ICMPDatagramPointer->header.ICMPHeader.checksum = expectChecksum;
    
    size_t dataScale = ICMPDatagramObject.header.dataScale;

    memcpy(destination, ICMPDatagramObject.data.c_str(), dataScale);

    destinationScale = dataScale;

    return 1;
}
//将套接字设置为非阻塞
int setNonBlock(const int &sockFd) 
{
    int oldFlag = fcntl(sockFd, F_GETFL);

    if(oldFlag < 0)
    {
        printf("[EpollService] in [%s] fcntl [F_GETFL] sockFd [%d] failed, oldFlag [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, sockFd, oldFlag, errno, strerror(errno), __FILE__, __LINE__);

        return -1;
    }

    int ret = fcntl(sockFd, F_SETFL, oldFlag | O_NONBLOCK);

    if(ret < 0)
    {
        printf("[EpollService] in [%s] fcntl [F_SETFL] [O_NONBLOCK] sockFd [%d] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, sockFd, ret, errno, strerror(errno), __FILE__, __LINE__);

        return -1;
    }

    return 1;
}
//将套接字设置为阻塞
int setBlock(const int &sockFd) //用来设置非阻塞
{
    int oldFlag = fcntl(sockFd, F_GETFL);

    if(oldFlag < 0)
    {
        printf("[EpollService] in [%s] fcntl [F_GETFL] sockFd [%d] failed, oldFlag [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, sockFd, oldFlag, errno, strerror(errno), __FILE__, __LINE__);

        return -1;
    }

    int ret = fcntl(sockFd, F_SETFL, oldFlag & ~O_NONBLOCK);

    if(ret < 0)
    {
        printf("[EpollService] in [%s] fcntl [F_SETFL] [O_BLOCK] sockFd [%d] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, sockFd, ret, errno, strerror(errno), __FILE__, __LINE__);
        return -1;
    }

    return 1;
}
//epoll事件初始化
int epollInitialization(const int &listenSockFd)
{
    //生成一个专用的epoll文件描述符
    int epollFd = epoll_create(MAX_EPOLL_FDS),
        //函数返回结果
        ret;

    if(epollFd < 0)
    {
        printf("[EpollService] in [%s] epoll_create epollFd [%d] failed listenSockFd [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, epollFd, listenSockFd, errno, strerror(errno), __FILE__, __LINE__);

        return -1;
    }
    //设置监听套接字为非阻塞
    setNonBlock(listenSockFd);

    struct epoll_event epollEvent;//用于注册事件
    //另一种是EPOLLLT
    epollEvent.events = EPOLLIN | EPOLLET;

    epollEvent.data.fd = listenSockFd;

    ret = epoll_ctl(epollFd, EPOLL_CTL_ADD, listenSockFd, &epollEvent);

    if(ret < 0)//用于控制某个文件描述符上的事件（注册，修改，删除）
    {
        printf("[EpollService] in [%s] epoll_ctl [EPOLL_CTL_ADD] epollFd [%d] listenSockFd [%d] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n", __func__, epollFd, listenSockFd, ret, errno, strerror(errno), __FILE__, __LINE__);

        return -2;
    } 

    return epollFd;
}

#include <poll.h>
#include "util.h"

// ============================================================
// readAll 实现
//   errno 语义：
//     - read() 返回 0          → errno = IO_EOF，返回已读字节数
//     - poll 超时              → errno = IO_TIMEOUT，返回已读字节数
//     - ECONNRESET             → errno = IO_RESET，返回已读字节数
//     - 完整读满               → errno = 0
//     - 系统调用失败           → 返回 -1，errno = 原始错误码
// ============================================================
ssize_t readAll(const int& sourceReadFd,
                void* __restrict__ destinationReadBuffer,
                const size_t& expectReadLength,
                const long& timeout)
{
    // 清除历史 errno，确保返回时 errno 反映本次调用状态
    errno = 0;

    if (sourceReadFd <= 0) {
        errno = IO_BADARG;
        return -1;
    }
    if (expectReadLength == 0) {
        return 0;
    }

    char* buffer = static_cast<char*>(destinationReadBuffer);
    ssize_t totalRead = 0;

    const std::int64_t beginNs = netest::nowMonotonicNs();
    const std::int64_t timeoutNs = (timeout >= 0)
                                 ? static_cast<std::int64_t>(timeout) * 1000000000LL
                                 : -1;

    while (static_cast<size_t>(totalRead) < expectReadLength) {
        ssize_t n = ::read(sourceReadFd,
                           buffer + totalRead,
                           expectReadLength - static_cast<size_t>(totalRead));
        if (n > 0) {
            totalRead += n;
            continue;
        }
        if (n == 0) {
            // 对端关闭，返回已读字节数，errno = IO_EOF
            errno = IO_EOF;
            return totalRead;
        }
        if (errno == EINTR) {
            errno = 0;
            continue;
        }
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            errno = 0;
            if (timeoutNs < 0) {
                struct pollfd pfd;
                pfd.fd = sourceReadFd;
                pfd.events = POLLIN;
                pfd.revents = 0;
                int pr = ::poll(&pfd, 1, -1);
                if (pr < 0) {
                    if (errno == EINTR) { errno = 0; continue; }
                    return -1;   // errno 已设置
                }
                continue;
            }
            std::int64_t elapsedNs = netest::nowMonotonicNs() - beginNs;
            std::int64_t remainNs = timeoutNs - elapsedNs;
            if (remainNs <= 0) {
                errno = IO_TIMEOUT;
                return totalRead;
            }
            int remainMs = static_cast<int>(remainNs / 1000000LL);
            if (remainMs <= 0) remainMs = 1;
            struct pollfd pfd;
            pfd.fd = sourceReadFd;
            pfd.events = POLLIN;
            pfd.revents = 0;
            int pr = ::poll(&pfd, 1, remainMs);
            if (pr == 0) {
                errno = IO_TIMEOUT;
                return totalRead;
            }
            if (pr < 0) {
                if (errno == EINTR) { errno = 0; continue; }
                return -1;
            }
            continue;
        }
        if (errno == ECONNRESET) {
            errno = IO_RESET;
            return totalRead;
        }
        // 其他系统错误，errno 保持原值
        return -1;
    }
    // 完整读满，errno = 0
    return totalRead;
}

// ============================================================
// writeAll 实现
//   errno 语义：
//     - write() 返回 0          → errno = IO_PIPE
//     - EPIPE / ECONNRESET      → errno = IO_PIPE / IO_RESET
//     - poll 超时               → errno = IO_TIMEOUT
//     - 完整写满                → errno = 0
//     - 系统调用失败            → 返回 -1，errno = 原始错误码
// ============================================================
ssize_t writeAll(const int& sourceWriteFd,
                 const void* __restrict__ destinationWriteBuffer,
                 const size_t& expectWriteLength,
                 const long& timeout)
{
    errno = 0;

    if (sourceWriteFd <= 0) {
        errno = IO_BADARG;
        return -1;
    }
    if (expectWriteLength == 0) {
        return 0;
    }

    const char* buffer = static_cast<const char*>(destinationWriteBuffer);
    ssize_t totalWritten = 0;

    const std::int64_t beginNs = netest::nowMonotonicNs();
    const std::int64_t timeoutNs = (timeout >= 0)
                                 ? static_cast<std::int64_t>(timeout) * 1000000000LL
                                 : -1;

    while (static_cast<size_t>(totalWritten) < expectWriteLength) {
        ssize_t n = ::write(sourceWriteFd,
                            buffer + totalWritten,
                            expectWriteLength - static_cast<size_t>(totalWritten));
        if (n > 0) {
            totalWritten += n;
            continue;
        }
        if (n == 0) {
            errno = IO_PIPE;
            return totalWritten;
        }
        if (errno == EINTR) {
            errno = 0;
            continue;
        }
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            errno = 0;
            if (timeoutNs < 0) {
                struct pollfd pfd;
                pfd.fd = sourceWriteFd;
                pfd.events = POLLOUT;
                pfd.revents = 0;
                int pr = ::poll(&pfd, 1, -1);
                if (pr < 0) {
                    if (errno == EINTR) { errno = 0; continue; }
                    return -1;
                }
                continue;
            }
            std::int64_t elapsedNs = netest::nowMonotonicNs() - beginNs;
            std::int64_t remainNs = timeoutNs - elapsedNs;
            if (remainNs <= 0) {
                errno = IO_TIMEOUT;
                return totalWritten;
            }
            int remainMs = static_cast<int>(remainNs / 1000000LL);
            if (remainMs <= 0) remainMs = 1;
            struct pollfd pfd;
            pfd.fd = sourceWriteFd;
            pfd.events = POLLOUT;
            pfd.revents = 0;
            int pr = ::poll(&pfd, 1, remainMs);
            if (pr == 0) {
                errno = IO_TIMEOUT;
                return totalWritten;
            }
            if (pr < 0) {
                if (errno == EINTR) { errno = 0; continue; }
                return -1;
            }
            continue;
        }
        if (errno == EPIPE) {
            errno = IO_PIPE;
            return totalWritten;
        }
        if (errno == ECONNRESET) {
            errno = IO_RESET;
            return totalWritten;
        }
        return -1;
    }
    return totalWritten;
}

// 【修改点】snprintf 长度用 IFNAMSIZ 而非 sizeof(ifr)；ifr 先清零
int bindInterface(const int& socketFileDescriptor, 
                  const string& destinationInterface)
{
    int ret = capacitySetup(CAP_NET_RAW, true);
    if (ret < 0) {
        printf("[EpollService] in [%s] capacitySetup [CAP_NET_RAW] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n",
               __func__, ret, errno, strerror(errno), __FILE__, __LINE__);
        return ret;
    }

    if (destinationInterface.size() >= IFNAMSIZ) {
        printf("[EpollService] in [%s] interface name too long, max [%d], actual [%zu]\n",
               __func__, IFNAMSIZ - 1, destinationInterface.size());
        capacitySetup(CAP_NET_RAW, false);
        return -6;
    }

    struct ifreq ifr;
    bzero(&ifr, sizeof(ifr));
    // 【关键修改】用 IFNAMSIZ，不是 sizeof(ifr)
    snprintf(ifr.ifr_ifrn.ifrn_name, IFNAMSIZ, "%s", destinationInterface.c_str());

    ret = setsockopt(socketFileDescriptor, SOL_SOCKET, SO_BINDTODEVICE,
                     (char*)&ifr, sizeof(ifr));
    if (ret < 0) {
        printf("[EpollService] in [%s] setsockopt SO_BINDTODEVICE failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n",
               __func__, ret, errno, strerror(errno), __FILE__, __LINE__);
        capacitySetup(CAP_NET_RAW, false);
        return -6;
    }

    ret = capacitySetup(CAP_NET_RAW, false);
    if (ret < 0) {
        printf("[EpollService] in [%s] capacitySetup [CAP_NET_RAW] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n",
               __func__, ret, errno, strerror(errno), __FILE__, __LINE__);
        return ret;
    }
    return 1;
}

// ============================================================
// runTcpServerLoop 实现
//   - 内部状态全部是函数局部，不使用全局变量
//   - 退出时清理所有剩余 fd（避免 fd 泄漏）
// ============================================================
int runTcpServerLoop(int listenFd,
                     const TcpServerCallbacks& callbacks,
                     volatile sig_atomic_t& g_stopFlag)
{
    // 1. 创建 epoll 并注册 listenFd（epollInitialization 内部会 setNonBlock）
    int epollFd = epollInitialization(listenFd);

    if (epollFd < 0)
    {
        printf("[EpollService] in [%s] epollInitialization failed, listenFd [%d], in [%s] line [%d]\n",
               __func__, listenFd, __FILE__, __LINE__);
        return -1;
    }

    // 2. 事件数组
    // 【P1-1】epoll_wait 的 events 数组不需要 MAX_EPOLL_FDS 大小
    //   每次 epoll_wait 最多返回 min(就绪事件数, maxevents)，1024 个足够
    //   放在堆上避免 768KB 栈分配
    std::vector<struct epoll_event> epollSet(MAX_EPOLL_EVENTS_PER_WAIT);
    int triggeredAmount = 0;

    // 3. fd → 对端信息（框架内部维护，业务无需关心）
    std::map<int, netest::PeerEndpoint> fdPeers;

    while (g_stopFlag == 0)
    {
        triggeredAmount = epoll_wait(epollFd, 
                                     epollSet.data(), 
                                     MAX_EPOLL_EVENTS_PER_WAIT,
                                     DEFAULT_EPOLL_WAIT_TIMEOUT);

        if (triggeredAmount == 0)
        {
            continue;
        }

        if (triggeredAmount < 0)
        {
            if (errno == EINTR) continue;

            printf("[EpollService] in [%s] epoll_wait failed, errno [%d], errstr [%s], in [%s] line [%d]\n",
                   __func__, errno, strerror(errno), __FILE__, __LINE__);
            break;
        }

        for (int i = 0; i < triggeredAmount; ++i)
        {
            int fd = epollSet[i].data.fd;
            uint32_t events = epollSet[i].events;

            // ---------- 3.1 listenFd：accept 循环 ----------
            if (fd == listenFd)
            {
                while (1)
                {
                    struct sockaddr_in peerAddr;
                    socklen_t peerLen = sizeof(peerAddr);
                    bzero(&peerAddr, sizeof(peerAddr));

                    int clientFd = accept(listenFd, (struct sockaddr*)&peerAddr, &peerLen);

                    if (clientFd < 0)
                    {
                        if (errno == EAGAIN || errno == EWOULDBLOCK) break;   // 接完了
                        if (errno == EINTR) continue;                          // 重试

                        printf("[EpollService] in [%s] accept failed, errno [%d], errstr [%s], in [%s] line [%d]\n",
                               __func__, errno, strerror(errno), __FILE__, __LINE__);

                        // 【P0-3】fd 耗尽 / 不可恢复错误：break，避免死循环
                        break;
                    }

                    if (setNonBlock(clientFd) < 0)
                    {
                        close(clientFd);
                        continue;
                    }

                    struct epoll_event ev;
                    bzero(&ev, sizeof(ev));
                    ev.events  = EPOLLIN | EPOLLET;
                    ev.data.fd = clientFd;

                    if (epoll_ctl(epollFd, EPOLL_CTL_ADD, clientFd, &ev) < 0)
                    {
                        close(clientFd);
                        continue;
                    }

                    // 构造 PeerEndpoint（inet_ntop 线程安全）
                    char ipBuf[INET_ADDRSTRLEN] = {0};
                    inet_ntop(AF_INET, &peerAddr.sin_addr, ipBuf, sizeof(ipBuf));

                    // 【P1-3】框架层填充 host，让 onError/onClose 能打印节点名
                    //   用 epollService 自己的 getHostNamebyIPAddress
                    std::string hostName;
                    getHostNamebyIPAddress(hostName, ipBuf);

                    netest::PeerEndpoint peer(ipBuf, hostName, ntohs(peerAddr.sin_port));
                    fdPeers[clientFd] = peer;

                    if (callbacks.onAccept)
                    {
                        callbacks.onAccept(clientFd, peer);
                    }
                }

                continue;
            }

            // ---------- 3.2 已连接 fd：先取 peer ----------
            netest::PeerEndpoint peer;
            std::map<int, netest::PeerEndpoint>::iterator peerIt = fdPeers.find(fd);

            if (peerIt != fdPeers.end())
            {
                peer = peerIt->second;
            }

            // ---------- 3.3 EPOLLERR：直接 close，数据无意义 ----------
            if (events & EPOLLERR)
            {
                if (callbacks.onError) callbacks.onError(fd, peer, events);

                epoll_ctl(epollFd, EPOLL_CTL_DEL, fd, NULL);
                close(fd);
                fdPeers.erase(fd);

                if (callbacks.onClose) callbacks.onClose(fd, peer);

                continue;
            }

            // ---------- 3.4 可读：先处理，即使同时有 RDHUP ----------
            if (events & EPOLLIN)
            {
                bool keepOpen = true;

                if (callbacks.onReadable)
                {
                    try
                    {
                        keepOpen = callbacks.onReadable(fd, peer);
                    }
                    catch (const std::exception& e)
                    {
                        printf("[EpollService] onReadable threw [%s], fd [%d], closing\n", e.what(), fd);
                        
                        keepOpen = false;
                    }
                }

                if (!keepOpen)
                {
                    epoll_ctl(epollFd, EPOLL_CTL_DEL, fd, NULL);
                    close(fd);
                    fdPeers.erase(fd);

                    if (callbacks.onClose) callbacks.onClose(fd, peer);

                    continue;
                }
            }

            // ---------- 3.5 可写：业务返回 false 则关闭 ----------
            if (events & EPOLLOUT)
            {
                bool keepOpen = true;

                if (callbacks.onWritable)
                {
                    keepOpen = callbacks.onWritable(fd, peer);
                }

                if (!keepOpen)
                {
                    epoll_ctl(epollFd, EPOLL_CTL_DEL, fd, NULL);
                    close(fd);
                    fdPeers.erase(fd);

                    if (callbacks.onClose) callbacks.onClose(fd, peer);

                    continue;
                }
            }

            // ---------- 3.6 EPOLLHUP / EPOLLRDHUP：读完后才关闭 ----------
            if (events & (EPOLLHUP | EPOLLRDHUP))
            {
                if (callbacks.onError) callbacks.onError(fd, peer, events);

                epoll_ctl(epollFd, EPOLL_CTL_DEL, fd, NULL);
                close(fd);
                fdPeers.erase(fd);

                if (callbacks.onClose) callbacks.onClose(fd, peer);

                continue;
            }
        }
    }

    // 4. 退出前清理所有剩余 fd（避免 fd 泄漏）
    for (std::map<int, netest::PeerEndpoint>::iterator it = fdPeers.begin();
         it != fdPeers.end(); ++it)
    {
        int fd = it->first;

        epoll_ctl(epollFd, EPOLL_CTL_DEL, fd, NULL);
        close(fd);

        if (callbacks.onClose)
        {
            callbacks.onClose(fd, it->second);
        }
    }
    fdPeers.clear();

    close(epollFd);

    return 0;
}