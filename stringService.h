// Copyright 2026 XinYang1065897989
// Licensed under the Apache License, Version 2.0
// See LICENSE file in the project root for full license information.

#pragma once
#include <regex>
#include <string.h>
#include <iostream>
using namespace std;

extern bool isNumber(const char& source);

extern bool isNumber(const string& source);

extern int intToString(const int &source, string &destination);

extern int longToString(const long &source, string &destination);

extern int stringToInt(const string& source);

extern int stringToChars(const string& source, char *__restrict__ &destination);

extern bool startsWith(const string &source, const string &destination);

extern bool endsWith(const string &source, const string &destination);