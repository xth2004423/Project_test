#pragma once

#include <string>
#include <filesystem>

std::string read_all(const std::filesystem::path &p);
void write_text_file(const std::filesystem::path &p, const std::string &content);
