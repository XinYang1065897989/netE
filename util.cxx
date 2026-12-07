// Copyright 2026 XinYang1065897989
// Licensed under the Apache License, Version 2.0
// See LICENSE file in the project root for full license information.

#include "util.h"

#include <ctime>
#include <sstream>
#include <iomanip>
#include <cstdio>
#include <cstring>
#include <arpa/inet.h>
#include <netinet/in.h>

namespace netest {

std::int64_t nowMonotonicNs() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<std::int64_t>(ts.tv_sec) * 1000000000LL
         + static_cast<std::int64_t>(ts.tv_nsec);
}

// 【修改点】用 ostringstream 替代手写小数转换，避免 decimalPart 不更新的 bug
std::string doubleToString(double v, int digits) {
    std::ostringstream oss;
    oss.setf(std::ios::fixed);
    oss.precision(digits);
    oss << v;
    return oss.str();
}

// 【修改点】用静态数组，避免 map operator[] 在越界索引时插入空元素
std::string autoTimeUnitTrans(double ns) {
    static const char* units[] = { "ns", "us", "ms", "s" };
    int idx = 0;
    while (ns >= 1000.0 && idx < 3) {
        ns /= 1000.0;
        ++idx;
    }
    return doubleToString(ns) + units[idx];
}

std::string autoTrafficUnitTrans(double bytes) {
    static const char* units[] = { "B", "KB", "MB", "GB", "TB", "PB" };
    int idx = 0;
    while (bytes >= 1024.0 && idx < 5) {
        bytes /= 1024.0;
        ++idx;
    }
    return doubleToString(bytes) + units[idx];
}

// 【修改点】erase(pos) 只删一个字符，改为 erase(pos, len)
bool parseTimeWithUnit(const std::string& src, int& level, std::int64_t& value) {
    static const char* units[] = { "ns", "us", "ms", "s" };
    for (int i = 0; i < 4; ++i) {
        std::string suffix = units[i];
        if (src.size() < suffix.size()) continue;
        if (src.compare(src.size() - suffix.size(), suffix.size(), suffix) != 0) continue;

        std::string num = src.substr(0, src.size() - suffix.size());
        if (num.empty()) return false;
        // 用 std::stoll，比手写 stringToInt 安全
        try {
            value = std::stoll(num);
        } catch (...) {
            return false;
        }
        level = i;
        return true;
    }
    return false;
}

// 【修改点】用 getline 分 token，避免原 substr 越界
void parseCpuList(const std::string& src, std::set<int>& out) {
    std::stringstream ss(src);
    std::string tok;
    while (std::getline(ss, tok, ',')) {
        if (tok.empty()) continue;
        std::string::size_type dash = tok.find('-');
        if (dash == std::string::npos) {
            try { out.insert(std::stoi(tok)); } catch (...) {}
        } else {
            try {
                int a = std::stoi(tok.substr(0, dash));
                int b = std::stoi(tok.substr(dash + 1));
                if (a > b) { int t = a; a = b; b = t; }
                for (int i = a; i <= b; ++i) out.insert(i);
            } catch (...) {}
        }
    }
}

// 【新增】inet_ntop 封装，替代不可重入的 inet_ntoa
bool inetNtoP(std::uint32_t networkSequence, char* buf, std::size_t bufLen) {
    struct in_addr addr;
    addr.s_addr = networkSequence;
    return inet_ntop(AF_INET, &addr, buf, static_cast<socklen_t>(bufLen)) != NULL;
}

// 【新增】inet_pton 封装，替代 inet_addr 的失败判断歧义
bool inetPtoN(const std::string& ip, std::uint32_t& out) {
    struct in_addr addr;
    if (inet_pton(AF_INET, ip.c_str(), &addr) != 1) return false;
    out = addr.s_addr;
    return true;
}

} // namespace netest