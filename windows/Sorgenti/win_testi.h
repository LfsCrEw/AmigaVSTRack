// win_testi.h - UTF-8 <-> UTF-16 per le API di Windows - SkIzZoLFs / LfsCrew - GPL v3
#pragma once
#include <string>
std::wstring largo(const std::string &utf8);
std::string stretto(const std::wstring &utf16);
