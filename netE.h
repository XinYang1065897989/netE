// Copyright 2026 XinYang1065897989
// Licensed under the Apache License, Version 2.0
// See LICENSE file in the project root for full license information.

#pragma once

#include <set>
#include <map>
//取int最大值、最小值
#include <limits>
// #include <stdio.h>
#include <string.h>
//min、max函数使用
#include <algorithm>
// #include <stdlib.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <iostream>
#include <vector>
#include <time.h>
#include <netdb.h>

// #include <cstdlib>
// #include <ctime>
// #include <cmath>
//将进程绑定至指定CPU核心
#include <sched.h>
using namespace std;

#define DEFAULT_SEND_LENGTH 2000
#define DEFAULT_SEND_SPEED  5000
#define DEFAULT_RECV_LENGTH 2000
#define DEFAULT_RECV_SPEED  5000
#define DEFAULT_TIMEOUT     60

#define MAX_SEND_LENGTH     64000
#define MAX_SEND_SPEED      64000 * 9000

#define MAX_RECV_LENGTH     64000

#define ETHERNET_HEADER_LENGTH 16

#define IP_HEADER_LENGTH 20

#define UDP_HEADER_LENGTH 8

#ifdef _MESSAGE_
#define MAX_MSGBUF_LEN 64000

#define MAX_SEQUENCE_LOOP 65535

typedef struct MessageHeader
{
    int     		len;             //消息长度                 
    unsigned short  seq;             //组播消息序号（本地）/源调度机构编号（广域）         	
    int             remain3;         //预留3		               

    void print() const
    {
        printf("header.len             [%d]\n", len);

        printf("header.seq             [%u]\n", seq);

        printf("header.remain3         [%d]\n", remain3);
    }
}__attribute__((packed)) MessageHeader;

typedef struct Message
{
    MessageHeader header;
    char Msg_buf[MAX_MSGBUF_LEN];

    void print() const
    {
        header.print();
    }
}__attribute__((packed)) Message;

bool isSequenceLoop = false;
#endif

// extern bool isNumber(string source);

// template<class T>
// void swap(T &x, T &y)
// {
//     T temp = x;
//     x = y;
//     y = temp;
// }