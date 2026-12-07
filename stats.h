// Copyright 2026 XinYang1065897989
// Licensed under the Apache License, Version 2.0
// See LICENSE file in the project root for full license information.

#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <mutex>
#include <vector>

#include "event.h"

namespace netest {

// 快照：一次读取得到的一致视图
struct StatsSnapshot {
    // 发送侧
    std::uint64_t txPackets;
    std::uint64_t txBytes;
    std::int64_t  txElapsedNs;

    // 接收侧
    std::uint64_t rxPackets;
    std::uint64_t rxBytes;
    std::int64_t  rxElapsedNs;

    // 连接建立（CST）
    std::uint64_t connAttempt;
    std::uint64_t connOk;
    std::uint64_t connFail;
    std::vector<std::int64_t> connNs;    // 已排序

    // RTT
    std::uint64_t rttSamples;
    std::int64_t  rttMinNs;
    std::int64_t  rttMaxNs;
    std::int64_t  rttSumNs;
    std::vector<std::int64_t> rttNs;     // 已排序

    StatsSnapshot();
};

class Stats {
public:
    Stats();

    // ---- 写入侧：线程安全 ----
    void onTx(const PeerEndpoint& peer, std::size_t bytes);
    void onRx(const PeerEndpoint& peer, const RxDatagram& dg);
    void onConnect(const PeerEndpoint& peer, std::int64_t durationNs, bool ok);
    void onRttSample(std::int64_t rttNs);

    void startClock();   // 主循环开始前调
    void stopClock();    // 主循环结束后调

    // ---- 读取侧：生成快照 ----
    // 非 const：内部要 lock mtx_ 并拷贝 vector；这里正是"不愿用 mutable"的代价
    StatsSnapshot snapshot();

    // ---- 打印：纯函数，可被任何线程调用（内部不加锁） ----
    static void report(const StatsSnapshot& snap, std::ostream& os);

private:
    std::mutex mtx_;

    std::atomic<std::uint64_t> txPackets_;
    std::atomic<std::uint64_t> txBytes_;
    std::atomic<std::uint64_t> rxPackets_;
    std::atomic<std::uint64_t> rxBytes_;
    std::atomic<std::uint64_t> connAttempt_;
    std::atomic<std::uint64_t> connOk_;
    std::atomic<std::uint64_t> connFail_;
    std::atomic<std::int64_t>  rttMinNs_;
    std::atomic<std::int64_t>  rttMaxNs_;
    std::atomic<std::int64_t>  rttSumNs_;
    std::atomic<std::uint64_t> rttSamples_;

    // 由 mtx_ 保护
    std::vector<std::int64_t> connNs_;
    std::vector<std::int64_t> rttNs_;

    std::int64_t startNs_;
    std::int64_t stopNs_;

    // 禁止拷贝
    Stats(const Stats&);
    Stats& operator=(const Stats&);
};

} // namespace netest