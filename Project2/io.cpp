#include "io.h"
#include <fstream>
#include <sstream>
#include <filesystem>

std::string read_all(const std::filesystem::path &p) {
	std::ifstream ifs(p, std::ios::binary);
	if (!ifs) return std::string();
	std::ostringstream ss; ss << ifs.rdbuf();
	return ss.str();
}

void write_text_file(const std::filesystem::path &p, const std::string &content) {
	std::filesystem::create_directories(p.parent_path());
	std::ofstream ofs(p, std::ios::binary);
	ofs << content;
}
