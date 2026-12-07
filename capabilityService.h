// Copyright 2026 XinYang1065897989
// Licensed under the Apache License, Version 2.0
// See LICENSE file in the project root for full license information.

// 获取用户 ID 和名称
#include<set>
#include<pwd.h>
#include<errno.h>
#include<stdio.h>
#include<string.h>
#include<unistd.h>
#include<sys/syscall.h>
#include<linux/capability.h>
using namespace std;

extern int capacitySetup(const unsigned int &capability, const bool &enableFlag);