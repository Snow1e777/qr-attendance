#pragma once
#include <string>

std::string randomHex(int bytes);
std::string tokenHash(const std::string &token);
std::string passwordHash(const std::string &password, const std::string &salt);
bool sameText(const std::string &a, const std::string &b);
