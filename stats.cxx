// Copyright 2026 XinYang1065897989
// Licensed under the Apache License, Version 2.0
// See LICENSE file in the project root for full license information.

#include "stats.h"

#include <algorithm>
#include <cstdio>
#include <ostream>
#include <sstream>
#include <iomanip>

#include "netest/util.h"

namespace netest {

StatsSnapshot::StatsSnapshot()
    : txPackets(0), txBytes(0), txElapsedNs(0),
      rxPackets(0), rxBytes(0), rxElapsedNs(0),
      connAttempt(0), connOk(0), connFail(0),
      rttSamples(0), rttMinNs(0), rttMaxNs(0), rttSumNs(0) {}

Stats::Stats()
    : txPackets_(0), txBytes_(0),
      rxPackets_(0), rxBytes_(0),
      connAttempt_(0), connOk_(0), connFail_(0),
      rttMinNs_(INT64_MAX), rttMaxNs_(INT64_MIN), rttSumNs_(0), rttSamples_(0),
      startNs_(0), stopNs_(0) {}

void Stats::onTx(const PeerEndpoint&, std::size_t bytes) {
    txPackets_.fetch_add(1, std::memory_order_relaxed);
    txBytes_.fetch_add(static_cast<std::uint64_t>(bytes), std::memory_order_relaxed);
}

void Stats::onRx(const PeerEndpoint&, const RxDatagram& dg) {
    rxPackets_.fetch_add(1, std::memory_order_relaxed);
    rxBytes_.fetch_add(static_cast<std::uint64_t>(dg.size), std::memory_order_relaxed);
}

void Stats::onConnect(const PeerEndpoint&, std::int64_t durationNs, bool ok) {
    connAttempt_.fetch_add(1, std::memory_order_relaxed);
    if (ok) {
        connOk_.fetch_add(1, std::memory_order_relaxed);
        std::lock_guard<std::mutex> lk(mtx_);
        connNs_.push_back(durationNs);
    } else {
        connFail_.fetch_add(1, std::memory_order_relaxed);
    }
}

void Stats::onRttSample(std::int64_t rttNs) {
    // min/max 用 CAS 循环保证原子
    std::int64_t cur = rttMinNs_.load(std::memory_order_relaxed);
    while (rttNs < cur && !rttMinNs_.compare_exchange_weak(cur, rttNs)) {}

    cur = rttMaxNs_.load(std::memory_order_relaxed);
    while (rttNs > cur && !rttMaxNs_.compare_exchange_weak(cur, rttNs)) {}

    rttSumNs_.fetch_add(rttNs, std::memory_order_relaxed);
    rttSamples_.fetch_add(1, std::memory_order_relaxed);

    std::lock_guard<std::mutex> lk(mtx_);
    rttNs_.push_back(rttNs);
}

void Stats::startClock() {
    startNs_ = nowMonotonicNs();
    stopNs_  = 0;
}

void Stats::stopClock() {
    stopNs_ = nowMonotonicNs();
}

StatsSnapshot Stats::snapshot() {
    StatsSnapshot s;

    s.txPackets = txPackets_.load(std::memory_order_relaxed);
    s.txBytes   = txBytes_.load(std::memory_order_relaxed);
    s.rxPackets = rxPackets_.load(std::memory_order_relaxed);
    s.rxBytes   = rxBytes_.load(std::memory_order_relaxed);

    s.connAttempt = connAttempt_.load(std::memory_order_relaxed);
    s.connOk      = connOk_.load(std::memory_order_relaxed);
    s.connFail    = connFail_.load(std::memory_order_relaxed);

    s.rttSamples = rttSamples_.load(std::memory_order_relaxed);
    s.rttSumNs   = rttSumNs_.load(std::memory_order_relaxed);
    s.rttMinNs   = rttMinNs_.load(std::memory_order_relaxed);
    s.rttMaxNs   = rttMaxNs_.load(std::memory_order_relaxed);
    if (s.rttSamples == 0) { s.rttMinNs = 0; s.rttMaxNs = 0; }

    // 锁内拷贝
    {
        std::lock_guard<std::mutex> lk(mtx_);
        s.connNs = connNs_;
        s.rttNs  = rttNs_;
    }
    // 锁外排序：排序才是 O(n log n) 的部分
    std::sort(s.connNs.begin(), s.connNs.end());
    std::sort(s.rttNs.begin(),  s.rttNs.end());

    std::int64_t endNs = (stopNs_ > 0) ? stopNs_ : nowMonotonicNs();
    s.txElapsedNs = (startNs_ > 0 && endNs > startNs_) ? (endNs - startNs_) : 0;
    s.rxElapsedNs = s.txElapsedNs;
    return s;
}

// ---------- 打印辅助（纯函数） ----------
namespace {

std::int64_t median(const std::vector<std::int64_t>& sorted) {
    if (sorted.empty()) return 0;
    std::size_t n = sorted.size();
    if (n % 2 == 1) return sorted[n / 2];
    // 防止相加溢出：使用 (a/2 + b/2) + 余数
    std::int64_t a = sorted[n / 2 - 1];
    std::int64_t b = sorted[n / 2];
    return a / 2 + b / 2 + ((a % 2 + b % 2) / 2);
}

void printMetric(std::ostream& os, const char* name, const std::string& value) {
    os << std::left << std::setw(48) << name << "[" << value << "]\n";
}

void printMetricInt(std::ostream& os, const char* name, std::int64_t value) {
    std::ostringstream oss;
    oss << value;
    printMetric(os, name, oss.str());
}

void printMetricU64(std::ostream& os, const char* name, std::uint64_t value) {
    std::ostringstream oss;
    oss << value;
    printMetric(os, name, oss.str());
}

void printPercent(std::ostream& os, const char* name, std::uint64_t part, std::uint64_t total) {
    double pct = (total > 0) ? (static_cast<double>(part) / static_cast<double>(total) * 100.0) : 0.0;
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(3) << pct << "%";
    printMetric(os, name, oss.str());
}

enum LatencyLevel { LL_NANO = 0, LL_MICRO, LL_MILLI, LL_SECOND, LL_MAX };

LatencyLevel classifyNs(std::int64_t ns) {
    if (ns < 0) return LL_NANO;                          // 防御
    if (ns < 1000LL) return LL_NANO;                     // < 1us
    if (ns < 1000LL * 1000LL) return LL_MICRO;           // [1us, 1ms)
    if (ns < 1000LL * 1000LL * 1000LL) return LL_MILLI;  // [1ms, 1s)
    return LL_SECOND;
}

const char* latencyLevelName(LatencyLevel lv) {
    switch (lv) {
        case LL_NANO:   return "Nano-second";
        case LL_MICRO:  return "Micro-second";
        case LL_MILLI:  return "Milli-second";
        case LL_SECOND: return "Second";
        default:        return "Unknown";
    }
}

} // anonymous namespace

void Stats::report(const StatsSnapshot& s, std::ostream& os) {
    os << "======================================================================================\n";

    printMetricU64(os, "Total send amount",                s.txPackets);
    printMetricU64(os, "Total send length",                s.txBytes);
    printMetric(os,    "Total time consumption of sending", autoTimeUnitTrans(static_cast<double>(s.txElapsedNs)));
    printMetricU64(os, "Total receive amount",             s.rxPackets);
    printMetricU64(os, "Total receive length",             s.rxBytes);

    // 发送速率（bytes/s）
    double seconds = static_cast<double>(s.txElapsedNs) / 1e9;
    if (seconds > 0.0) {
        double bps = static_cast<double>(s.txBytes) / seconds;
        printMetric(os, "Approximate traffic amount of sending", autoTrafficUnitTrans(bps) + "/s");
    } else {
        printMetric(os, "Approximate traffic amount of sending", "N/A");
    }

    // CST
    if (s.connAttempt > 0) {
        os << "--------------------------------------------------------------------------------------\n";
        printMetricU64(os, "Total amount of CST",  s.connAttempt);
        printMetricU64(os, "Succeed amount of CST", s.connOk);
        printMetricU64(os, "Failed amount of CST",  s.connFail);
        printPercent(os, "Succeed proportion of CST", s.connOk, s.connAttempt);
        printPercent(os, "Failed proportion of CST",  s.connFail, s.connAttempt);

        if (!s.connNs.empty()) {
            std::int64_t sum = 0;
            for (std::size_t i = 0; i < s.connNs.size(); ++i) sum += s.connNs[i];
            std::int64_t avg = sum / static_cast<std::int64_t>(s.connNs.size());
            printMetric(os, "Average time consumption of CST", autoTimeUnitTrans(static_cast<double>(avg)));
            printMetric(os, "Minimum time consumption of CST", autoTimeUnitTrans(static_cast<double>(s.connNs.front())));
            printMetric(os, "Median time consumption of CST",  autoTimeUnitTrans(static_cast<double>(median(s.connNs))));
            printMetric(os, "Maximum time consumption of CST", autoTimeUnitTrans(static_cast<double>(s.connNs.back())));

            std::uint64_t bucket[LL_MAX] = {0, 0, 0, 0};
            for (std::size_t i = 0; i < s.connNs.size(); ++i) {
                bucket[classifyNs(s.connNs[i])]++;
            }
            for (int i = 0; i < LL_MAX; ++i) {
                std::string name = std::string(latencyLevelName(static_cast<LatencyLevel>(i))) +
                                   " level time consumption amount of CST";
                printMetricU64(os, name.c_str(), bucket[i]);
                std::string pname = name + " proportion";
                printPercent(os, pname.c_str(), bucket[i], s.connNs.size());
            }
        }
    }

    // RTT
    if (s.rttSamples > 0) {
        os << "--------------------------------------------------------------------------------------\n";
        printMetricU64(os, "Total RTT samples",  s.rttSamples);
        printMetric(os, "Total time consumption of RTT",   autoTimeUnitTrans(static_cast<double>(s.rttSumNs)));
        printMetric(os, "Minimum time consumption of RTT", autoTimeUnitTrans(static_cast<double>(s.rttMinNs)));
        printMetric(os, "Average time consumption of RTT",
                    autoTimeUnitTrans(static_cast<double>(s.rttSumNs / static_cast<std::int64_t>(s.rttSamples))));
        printMetric(os, "Median time consumption of RTT",
                    autoTimeUnitTrans(static_cast<double>(median(s.rttNs))));
        printMetric(os, "Maximum time consumption of RTT", autoTimeUnitTrans(static_cast<double>(s.rttMaxNs)));
    }

    os << "======================================================================================\n";
}

} // namespace netest