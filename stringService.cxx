// Copyright 2026 XinYang1065897989
// Licensed under the Apache License, Version 2.0
// See LICENSE file in the project root for full license information.

#include "stringService.h"

bool isNumberStringEmpty(const string& source)
{
    return source.size() <= 0 || source == "" || (source[0] == '-' && source.size() <= 1);
}

bool isNumber(const char& source)
{
    return (source >= '0' && source <= '9');
}

bool isNumber(const string& source)
{
    regex patternNumber("\\-?\\d+");
    //整字符串匹配
    bool ret = regex_match(source, patternNumber);

	return ret;
}

int intToString(const int &source, string &destination)
{
    destination = "";

    if (source == 0)
    {
        destination.push_back('0');

        return 1;
    }
    //默认为正数
    bool sign = true;

    int sourceNumber = source;

    if (source < 0)
    {
        sign = false;

        sourceNumber *= -1;
    }

    stack<int> sourceStack;

    while(sourceNumber > 0)
    {
        sourceStack.push(sourceNumber % 10);

        sourceNumber /= 10;
    }

    if (!sign)
    {
        destination.push_back('-');
    }

    while (!sourceStack.empty())
    {
        destination.push_back(sourceStack.top() + '0');

        sourceStack.pop();
    }

    return 1;
}

int longToString(const long &source, string &destination)
{
    destination = "";

    if (source == 0)
    {
        destination.push_back('0');

        return 1;
    }
    //默认为正数
    bool sign = true;

    long sourceNumber = source;

    if (source < 0)
    {
        sign = false;

        sourceNumber *= -1;
    }

    stack<long> sourceStack;

    while(sourceNumber > 0)
    {
        sourceStack.push(sourceNumber % 10);

        sourceNumber /= 10;
    }

    if (!sign)
    {
        destination.push_back('-');
    }

    while (!sourceStack.empty())
    {
        destination.push_back(sourceStack.top() + '0');

        sourceStack.pop();
    }

    return 1;
}

int stringToInt(const string& source)
{
    if (isNumberStringEmpty(source))
    {
        return 0;
    }

    int result = 0,
        sign = 1;

    size_t index = 0;

    if(source[0] == '-')
    {
        sign *= -1;
        index = 1;
    }
        
    for(; index < source.length(); index++)
    {
        result *= 10;
        result += source[index] - '0';        
    }
    
    result *= sign;

    return result;
}
//返回转换字符串的长度
int stringToChars(const string& source, char *__restrict__ &destination)
{
    if (isNumberStringEmpty(source))
    {
        return 0;
    }

    size_t scale = source.length();

    int ret;

    char sourceChars[scale] = {0};

    bzero(&sourceChars, sizeof(sourceChars));

    ret = snprintf(sourceChars, scale + 1, "%s", source.c_str());

    destination = sourceChars;

    return ret;
}

bool startsWith(const string &source, const string &destination)
{
    if (source.length() < destination.length())
    {
        return false;
    }

    return source.find(destination) == 0;
}

bool endsWith(const string &source, const string &destination)
{
    //排除主串23,子串123
    // if (source.rfind(destination) < 0)
    if (source.length() < destination.length())
    {
        return false;
    }

    return source.rfind(destination) == source.length() - destination.length() ? true : false;
}