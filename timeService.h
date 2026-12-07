// Copyright 2026 XinYang1065897989
// Licensed under the Apache License, Version 2.0
// See LICENSE file in the project root for full license information.

#pragma once

#include <time.h>
#include <string.h>
#include <iostream>
using namespace std;
// [秒]->[纳秒]
#define TIME_ACCURACY_SECOND_TO_NANOSECOND 1000000000
// [毫秒]->[纳秒]
#define TIME_ACCURACY_MILLISECOND_TO_NANOSECOND 1000000
// [微秒]->[纳秒]
#define TIME_ACCURACY_MICROSECOND_TO_NANOSECOND 1000
// [纳秒]->[纳秒]
#define TIME_ACCURACY_NANOSECOND_TO_NANOSECOND 1
// [秒]->[微秒]
#define TIME_ACCURACY_SECOND_TO_MICROSECOND 1000000
// [毫秒]->[微秒]
#define TIME_ACCURACY_MILLISECOND_TO_MICROSECOND 1000
// [微秒]->[微秒]
#define TIME_ACCURACY_MICROSECOND_TO_MICROSECOND 1
// [秒]->[毫秒]
#define TIME_ACCURACY_SECOND_TO_MILLISECOND 1000
// [毫秒]->[毫秒]
#define TIME_ACCURACY_MILLISECOND_TO_MILLISECOND 1
// [秒]->[秒]
#define TIME_ACCURACY_SECOND_TO_SECOND 1

extern int getNowTimeStamp(string &destination);

enum SecondLevel : unsigned char
{
    nanoSecond = 0,

    milliSecond = 1,

    microSecond = 2,

    second = 3
};

extern int timevalConversion(const unsigned char &level, const time_t &source, struct timeval &destination);