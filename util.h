// Copyright 2026 XinYang1065897989
// Licensed under the Apache License, Version 2.0
// See LICENSE file in the project root for full license information.

#pragma once
#include <cstdint>
#include <cstddef>
#include <string>
#include <set>

namespace netest {

std::int64_t nowMonotonicNs();

std::string doubleToString(double v, int digits = 3);

std::string autoTimeUnitTrans(double ns);

std::string autoTrafficUnitTrans(double bytes);

bool parseTimeWithUnit(const std::string& src, int& level, std::int64_t& value);

void parseCpuList(const std::string& src, std::set<int>& out);

bool inetNtoP(std::uint32_t networkSequence, char* buf, std::size_t bufLen);

bool inetPtoN(const std::string& ip, std::uint32_t& out);

} // namespace netest