#pragma once
#include <string>

constexpr int CHANGE_SECONDS = 15;
constexpr int VALID_SECONDS = 60;

std::string displayCode(int lesson_number, const std::string& digits);
bool correctFormat(const std::string& code);
bool codeMatches(const std::string& entered_code, const std::string& digits,
                 const std::string& token, long long age_ms);
