// Copyright 2026 XinYang1065897989
// Licensed under the Apache License, Version 2.0
// See LICENSE file in the project root for full license information.

#include "timeService.h"
//获取当前时间戳并以string的类型返回
int getNowTimeStamp(string &destination)
{
    time_t nowTime = time(NULL);

    tm nowDate;

    localtime_r(&nowTime, &nowDate);

    char result[32];

    bzero(&result, sizeof(result));

    int ret = snprintf(result, sizeof(result), "%04d-%02d-%02d %02d:%02d:%02d", nowDate.tm_year + 1900, nowDate.tm_mon + 1, nowDate.tm_mday, nowDate.tm_hour, nowDate.tm_min, nowDate.tm_sec);

    destination = result;

    return ret;
}

int timevalConversion(const unsigned char &level, const time_t &source, struct timeval &destination)
{
    switch(level)
    {
        case SecondLevel::second:
        {
            destination.tv_sec = source / TIME_ACCURACY_SECOND_TO_SECOND;

            destination.tv_usec = (source % TIME_ACCURACY_SECOND_TO_SECOND) * TIME_ACCURACY_SECOND_TO_MICROSECOND;

            break;
        }
        case SecondLevel::milliSecond:
        {
            destination.tv_sec = source / TIME_ACCURACY_SECOND_TO_MILLISECOND;

            destination.tv_usec = (source % TIME_ACCURACY_SECOND_TO_MILLISECOND) * TIME_ACCURACY_MILLISECOND_TO_MICROSECOND;

            break;
        }
        case SecondLevel::microSecond:
        {
            destination.tv_sec = source / TIME_ACCURACY_SECOND_TO_MICROSECOND;

            destination.tv_usec = (source % TIME_ACCURACY_SECOND_TO_MICROSECOND);

            break;
        }
        case SecondLevel::nanoSecond:
        {
            destination.tv_sec = source / TIME_ACCURACY_SECOND_TO_NANOSECOND;

            destination.tv_usec = (source % TIME_ACCURACY_SECOND_TO_NANOSECOND) / TIME_ACCURACY_MICROSECOND_TO_NANOSECOND;

            break;
        }
        default:
        {
            break;
        }
    }

    return 1;
}