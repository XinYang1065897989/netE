// Copyright 2026 XinYang1065897989
// Licensed under the Apache License, Version 2.0
// See LICENSE file in the project root for full license information.

#pragma once

#include<map>
#include<set>
#include<vector>

using namespace std;
//inputParameterAmount|main函数入参1
//inputParameters     |main函数入参2
//pattern             |main函数入参识别模式
//invariantParameters |固定顺序
//variantParameters   |可变顺序
extern int parameterAnalysis(const int &inputParameterAmount, const char ** const inputParameters, const string &pattern, vector<string> &invariantParameters, map<string, vector<string>> &variantParameters);