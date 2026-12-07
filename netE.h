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
    unsigned short  serv;            //消息通道号                
    unsigned short  event;           //消息事件号                 
    short           valid_time;      //消息生存周期                
    short           scn_inst_id;     //场景实例号                                 
    short           src_app_node_id; //源应用id和源节点id 复合结构                
    unsigned char   domain;        	 //内部系统分区（一/二/三区）                
    unsigned char   ver_coding;      //消息属性标识（如本地/广域/重传请求等）                 
    unsigned char   dest_node_num;   //目的节点个数,TCP发送时使用                
    unsigned char   encrypt_flag;    //加解密标志位                
    unsigned char   remain1;   		 //预留1                
    unsigned char   remain2;   		 //预留2 
    short           subscn_inst_id;  //子场景实例号		
    int             remain3;         //预留3		               
    int             scn_id;       	 //场景号
    int             subscn_id;   	 //子场景号         
    pid_t           src_proc_pid;    //消息源进程PID                
    time_t          current_time;    //时间戳

    void print() const
    {
        printf("header.len             [%d]\n", len);

        printf("header.seq             [%u]\n", seq);

        printf("header.serv            [%u]\n", serv);

        printf("header.event           [%u]\n", event);

        printf("header.valid_time      [%d]\n", valid_time);

        printf("header.scn_inst_id     [%d]\n", scn_inst_id);

        printf("header.src_app_node_id [%d]\n", src_app_node_id);

        printf("header.domain          [%u]\n", domain);

        printf("header.ver_coding      [%u]\n", ver_coding);

        printf("header.dest_node_num   [%u]\n", dest_node_num);

        printf("header.encrypt_flag    [%u]\n", encrypt_flag);

        printf("header.remain1         [%u]\n", remain1);

        printf("header.remain2         [%u]\n", remain2);

        printf("header.subscn_inst_id  [%d]\n", subscn_inst_id);

        printf("header.remain3         [%d]\n", remain3);

        printf("header.scn_id          [%d]\n", scn_id);

        printf("header.subscn_id       [%d]\n", subscn_id);

        printf("header.src_proc_pid    [%d]\n", src_proc_pid);

        printf("header.current_time    [%ld]\n", current_time);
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