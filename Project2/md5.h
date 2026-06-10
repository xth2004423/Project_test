#pragma once
#include <string>
#include <filesystem>

std::string md5_of_file(const std::filesystem::path &p);

// Note: MD5 implementation provided in md5.cpp
