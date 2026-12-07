// Copyright 2026 XinYang1065897989
// Licensed under the Apache License, Version 2.0
// See LICENSE file in the project root for full license information.

#include"parameterAnalysis.h"
//以"a|b:1|c:2|d:3"为例
//自动识别参数-a,-b,-c,-d
//同时为主参数-a识别0个副参数
//同时为主参数-b识别1个副参数
//同时为主参数-c识别2个副参数
//同时为主参数-d识别3个副参数
int parameterAnalysis(const int &inputParameterAmount, const char ** const inputParameters, const string &pattern, vector<string> &invariantParameters, map<string, vector<string>> &variantParameters)
{
    //
    if (pattern.empty() || pattern.size() <= 0)
    {
        printf("\n");

        return -1;
    }

    if (endsWith(pattern, "|"))
    {
        //在末尾添加'|',方便处理
        pattern += "|";
    }
    
    size_t postPos = 0,

           midPos = -1,

           prePos = 0;

    map<string, int>patternTable = map<string, int>();

    vector<string> templateVercor;

    string mainParameter,
           
           minorParameter,
           
           subPattern;

    do
    {
        //前索引已到达字符串末位
        if (prePos >= pattern.size() - 1)
        {
            break;
        }
        //查找参数间的分隔符
        postPos = pattern.find("|", prePos);
        //未查找到'|', 匹配结束
        if (postPos == string::npos)
        {
            break;
        }
        // 子模式: 将
        subPattern = pattern.substr(prePos, postPos - prePos);

        midPos = subPattern.find(":");
        //仅识别到主参数
        if (midPos == string::npos && prePos + 1 < postPos)
        {
            patternTable[subPattern] = 0;
        }
        //识别到主参数与副参数个数
        else if (midPos != string::npos && prePos + 1 < midPos)
        {
            mainParameter = subPattern.substr(prePos, midPos - prePos);

            if (midPos + 1 < postPos)
            {
                minorParameter = subPattern.substr(midPos + 1, postPos - midPos - 1);

                patternTable[mainParameter] = stringToInt(minorParameter);
            }
            else
            {
                patternTable[mainParameter] = -1;
            }
        }
        
        //重置副参数
        // release(templateVercor);

        prePos = postPos + 1;
    }while(1);

    string preArgument = "",

           postArgument = "";

    for(int i = 0; i < inputParameterAmount; i++)
    {
        preArgument = inputParameters[i];

        if (i + 1 < inputParameterAmount)
        {
            postArgument = inputParameters[i + 1];
        }
        else
        {
            postArgument = "";
        }

        if (patternTable.find(preArgument) == patternTable.end())
        {
            invariantParameters.push_back(preArgument);
        }
        else
        {
            variantParameters[preArgument] = templateVercor;

            for (int j = 0; j < patternTable[preArgument]; j++)
            {
                if (patternTable.find(postArgument) != patternTable.end())
                {
                    break;
                }

                variantParameters[preArgument].push_back(postArgument);

                if (i + 1 < inputParameterAmount)
                {
                    postArgument = inputParameters[i + 1];

                    i++;
                }
                else
                {
                    break;
                }
            }
        }
    }

    return inputParameterAmount;
}