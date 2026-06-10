#include "xmlutil.h"
#include <regex>

std::string xml_extract(const std::string &xml, const std::string &tag) {
	std::regex re("<" + tag + ">\\s*([^<\\n\\r]+?)\\s*</" + tag + ">", std::regex::icase);
	std::smatch m;
	if (std::regex_search(xml, m, re)) return m[1].str();
	std::regex re2("<string\\s+name=\\\"" + tag + "\\\">\\s*([^<]+?)\\s*</string>", std::regex::icase);
	if (std::regex_search(xml, m, re2)) return m[1].str();
	return std::string();
}
