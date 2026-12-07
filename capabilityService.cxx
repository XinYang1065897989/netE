// Copyright 2026 XinYang1065897989
// Licensed under the Apache License, Version 2.0
// See LICENSE file in the project root for full license information.

#include "capabilityService.h"

set<__u32> capabilities;

// 【新增】把 capability 编号映射到 data[idx] 的 bit
static void setCapBit(struct __user_cap_data_struct data[2],
                      unsigned int capability, bool enable)
{
    unsigned int idx = capability >> 5;   // 高 27 位选哪个 32 位字
    unsigned int bit = capability & 31u;  // 低 5 位选哪个 bit
    if (idx > 1) return;                  // 超出 64 位范围，忽略
    __u32 mask = static_cast<__u32>(1u << bit);
    if (enable) {
        data[idx].effective |= mask;
    } else {
        data[idx].effective &= ~mask;
    }
}

int capabilitySetup(const unsigned int& capability, const bool& enableFlag)
{
    struct __user_cap_header_struct header;
    header.version = _LINUX_CAPABILITY_VERSION_3;
    header.pid = getpid();

    struct __user_cap_data_struct data[2];
    // 先清零，避免 garbage
    bzero(data, sizeof(data));

    int ret = syscall(SYS_capget, &header, data);
    if (ret < 0) {
        printf("[EpollService] in [%s] syscall [SYS_capget] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n",
               __func__, ret, errno, strerror(errno), __FILE__, __LINE__);
        return ret;
    }

    // 【修改点】用 setCapBit 支持 64 位 capability
    setCapBit(data, capability, enableFlag);

    ret = syscall(SYS_capset, &header, data);
    if (ret < 0) {
        int failedErrno = errno;
        printf("[EpollService] in [%s] syscall [SYS_capset] failed, ret [%d], errno [%d], errstr [%s], in [%s] line [%d]\n",
               __func__, ret, errno, strerror(errno), __FILE__, __LINE__);

        uid_t userId = getuid();
        uid_t rootId = 0;
        struct passwd* pwd = getpwuid(userId);
        if (pwd == NULL) {
            printf("[EpollService] in [%s] get current user passwd failed, errno [%d], errstr [%s], in [%s] line [%d]\n",
                   __func__, errno, strerror(errno), __FILE__, __LINE__);
            return -1;
        }
        if (userId != rootId) {
            printf("[EpollService] in [%s] sufficient permission(s) needed, expect [root], actual [%s], in [%s] line [%d]\n",
                   __func__, pwd->pw_name, __FILE__, __LINE__);
        }
        errno = failedErrno;
        return ret;
    }
    return 1;
}