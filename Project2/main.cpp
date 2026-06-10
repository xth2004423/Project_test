// Simple chat package parser for the interview task
// Implements a minimal subset of the required functionality:
// - parse account_profile.xml (basic fields)
// - open source sqlite database from databases/*.sqlite
// - extract friends -> contact
// - extract single-chat messages -> event
// - extract attachments -> attlink (compute MD5 of actual file)

#define _CRT_SECURE_NO_WARNINGS
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <iomanip>
#include <vector>
#include <map>
#include <regex>
#include <filesystem>
#include <ctime>
#include <cctype>

#include "sqlite3.h"
#include "io.h"
#include "xmlutil.h"
#include "md5.h"

// sqlite3.c is compiled as a separate translation unit (sqlite3.c)
// when using the real SQLite amalgamation or the local stub.

// filesystem alias for convenience
namespace fs = std::filesystem;

void generate_test_data(const fs::path &pkgroot) {
	// create directories
	// deterministic fixture payloads for --test mode
	fs::create_directories(pkgroot / "shared_prefs");
	fs::create_directories(pkgroot / "databases");
	fs::create_directories(pkgroot / "files" / "attachments" / "ab" / "cd");

	// account_profile.xml
	std::string xml = "<profile>\n";
	xml += "<string name=\"account\">user_demo</string>\n";
	xml += "<string name=\"nickname\">Demo User</string>\n";
	xml += "<string name=\"phoneNumber\">13800000000</string>\n";
	xml += "<string name=\"email\">demo@example.com</string>\n";
	xml += "<string name=\"gender\">1</string>\n";
	xml += "<string name=\"age\">28</string>\n";
	xml += "</profile>\n";
	write_text_file(pkgroot / "shared_prefs" / "account_profile.xml", xml);

	// friends.json
	std::string friends = R"([
  {"id":10, "account":"bob", "nickname":"Bobby", "remark_name":"Bob", "gender":1, "signature":"Hi"},
  {"id":11, "account":"carol", "nickname":"Carol", "remark_name":"Caro", "gender":2, "signature":"Hello"}
])";
	write_text_file(pkgroot / "databases" / "friends.json", friends);

	// conversations.json
	std::string convs = R"([
  {"id":100, "chat_type":"single", "peer_id":10}
])";
	write_text_file(pkgroot / "databases" / "conversations.json", convs);

	// messages.json: one text, one image, one document
	std::string msgs = R"([
  {"id":1000, "conversation_id":100, "sender_id":1, "receiver_id":10, "message_type":"text", "created_at":"2026-05-28T09:29:57Z", "payload_json":"{\"text\":\"Hello Bob\"}"},
  {"id":1001, "conversation_id":100, "sender_id":10, "receiver_id":1, "message_type":"image", "created_at":"2026-05-28T09:30:10Z", "payload_json":"{\"path\":\"files/attachments/ab/cd/image.jpg\",\"text\":\"an image\"}"},
  {"id":1002, "conversation_id":100, "sender_id":1, "receiver_id":10, "message_type":"document", "created_at":"2026-05-28T09:31:00Z", "payload_json":"{\"path\":\"files/attachments/ab/cd/doc.pdf\",\"text\":\"a doc\"}"}
])";
	write_text_file(pkgroot / "databases" / "messages.json", msgs);

	// attachments.json
	std::string atts = R"([
  {"message_id":1001, "relative_path":"files/attachments/ab/cd/image.jpg", "filename":"image.jpg", "size_bytes":1234, "content_hash":"hash1", "media_kind":"image"},
  {"message_id":1002, "relative_path":"files/attachments/ab/cd/doc.pdf", "filename":"doc.pdf", "size_bytes":2345, "content_hash":"hash2", "media_kind":"document"}
])";
	write_text_file(pkgroot / "databases" / "attachments.json", atts);

	// create attachment files
	write_text_file(pkgroot / "files" / "attachments" / "ab" / "cd" / "image.jpg", "IMAGE_BINARY_CONTENT");
	write_text_file(pkgroot / "files" / "attachments" / "ab" / "cd" / "doc.pdf", "PDF_BINARY_CONTENT");
}

// naive JSON object parser for our simple generated format
std::vector<std::map<std::string,std::string>> parse_json_array_of_objects(const std::string &s) {
	std::vector<std::map<std::string,std::string>> res;
	std::regex obj_re("\\{([^}]*)\\}");
	auto it = std::sregex_iterator(s.begin(), s.end(), obj_re);
	for (; it != std::sregex_iterator(); ++it) {
		std::string body = (*it)[1].str();
		std::map<std::string,std::string> obj;
		std::regex kv_re("\"?([a-zA-Z0-9_]+)\"?\s*:\s*\"?([^,\"}]+)\"?");
		auto it2 = std::sregex_iterator(body.begin(), body.end(), kv_re);
		for (; it2 != std::sregex_iterator(); ++it2) {
			std::string k = (*it2)[1].str();
			std::string v = (*it2)[2].str();
			// trim
			while (!v.empty() && isspace((unsigned char)v.front())) v.erase(v.begin());
			while (!v.empty() && isspace((unsigned char)v.back())) v.pop_back();
			obj[k]=v;
		}
		res.push_back(obj);
	}
	return res;

}

// forward declarations
long parse_iso8601_to_unix(const std::string &s);

void run_test_mode(const fs::path &pkgroot) {
	std::cout<<"Running in test mode on "<<pkgroot.string()<<"\n";
	// parse xml
	fs::path xmlp = pkgroot / "shared_prefs" / "account_profile.xml";
	std::string account = "", nickname = "", phone="", email=""; int gender=0, age=0;
	if (fs::exists(xmlp)) {
		std::string xml = read_all(xmlp);
		account = xml_extract(xml, "account");
		nickname = xml_extract(xml, "nickname");
		phone = xml_extract(xml, "phoneNumber");
		email = xml_extract(xml, "email");
		std::string g = xml_extract(xml, "gender");
		std::string a = xml_extract(xml, "age");
		try { age = std::stoi(a); } catch(...) { age = 0; }
		if (!g.empty()) { if (g=="1") gender=1; else if (g=="2") gender=2; }
	}

	fs::path outdir = pkgroot / "output";
	fs::create_directories(outdir);

	// write userinfo.csv
	std::ofstream uf(outdir / "userinfo.csv");
	uf << "usrname,nickname,phone_number,email,gender,age\n";
	uf << account << "," << nickname << "," << phone << "," << email << "," << gender << "," << age << "\n";
	uf.close();

	// friends -> contact
	std::string friends_s = read_all(pkgroot / "databases" / "friends.json");
	auto friends = parse_json_array_of_objects(friends_s);
	std::ofstream cf(outdir / "contact.csv");
	cf << "usrname,nickname,remark_name,gender,signature\n";
	std::map<long,std::string> id2account;
	for (auto &o : friends) {
		long id = 0; try { id = std::stol(o.count("id")? o.at("id") : "0"); } catch(...) { id=0; }
		std::string acc = o.count("account")? o.at("account") : std::string();
		std::string nick = o.count("nickname")? o.at("nickname") : std::string();
		std::string remark = o.count("remark_name")? o.at("remark_name") : std::string();
		int g = 0; try { g = std::stoi(o.count("gender")? o.at("gender") : "0"); } catch(...) { g=0; }
		std::string sig = o.count("signature")? o.at("signature") : std::string();
		cf << acc << "," << nick << "," << remark << "," << g << "," << sig << "\n";
		id2account[id] = acc;
	}
	cf.close();

	// messages and conversations
	std::string convs_s = read_all(pkgroot / "databases" / "conversations.json");
	auto convs = parse_json_array_of_objects(convs_s);
	std::string msgs_s = read_all(pkgroot / "databases" / "messages.json");
	auto msgs = parse_json_array_of_objects(msgs_s);

	std::ofstream ef(outdir / "event.csv");
	ef << "eid,source_uid,ppl,ppl2,action,time,content\n";
	std::map<long,long> msgid_to_eid;
	long eid = 0;
	for (auto &m : msgs) {
		long msgid = 0; try { msgid = std::stol(m.count("id")? m.at("id") : "0"); } catch(...) { msgid=0; }
		long conv = 0; try { conv = std::stol(m.count("conversation_id")? m.at("conversation_id") : "0"); } catch(...) { conv=0; }
		long sender = 0; try { sender = std::stol(m.count("sender_id")? m.at("sender_id") : "0"); } catch(...) { sender=0; }
		std::string mtype = m.count("message_type")? m.at("message_type") : std::string();
		std::string created = m.count("created_at")? m.at("created_at") : std::string();
		std::string payload = m.count("payload_json")? m.at("payload_json") : std::string();
		long ts = parse_iso8601_to_unix(created);
		std::string ppl = account;
		std::string ppl2 = std::to_string(conv);
		// find peer from conv mapping
		for (auto &c : convs) {
			long cid = 0; try { cid = std::stol(c.count("id")? c.at("id") : "0"); } catch(...) { cid=0; }
			if (cid==conv) {
				long peer = 0; try { peer = std::stol(c.count("peer_id")? c.at("peer_id") : "0"); } catch(...) { peer=0; }
				if (id2account.count(peer)) ppl2 = id2account[peer]; else ppl2 = std::to_string(peer);
			}
		}
		bool is_sender_current = (sender == 1); // in test, current account id=1
		std::string action;
		if (mtype=="text") action = is_sender_current? "send_text" : "recv_text";
		else if (mtype=="image") action = is_sender_current? "send_image" : "recv_image";
		else if (mtype=="document") action = is_sender_current? "send_document" : "recv_document";
		else action = is_sender_current? (std::string("send(")+mtype+")") : (std::string("recv(")+mtype+")");
		// extract text
		std::smatch mm; std::regex text_re("\\\"text\\\"\\s*:\\s*\\\"([^\\\\\\\"]+)\\\"");
		std::string content="";
		if (std::regex_search(payload, mm, text_re)) content = mm[1].str();
		else content = payload;
		eid++; msgid_to_eid[msgid]=eid;
		ef << eid << "," << 1 << "," << ppl << "," << ppl2 << "," << action << "," << ts << "," << content << "\n";
	}
	ef.close();

	// attachments
	std::string atts_s = read_all(pkgroot / "databases" / "attachments.json");
	auto atts = parse_json_array_of_objects(atts_s);
	std::ofstream af(outdir / "attlink.csv");
	af << "aid,lid,filename,hash,size,type\n";
	long aid=0;
	for (auto &a : atts) {
		long msgid = 0; try { msgid = std::stol(a.count("message_id")? a.at("message_id") : "0"); } catch(...) { msgid=0; }
		std::string rel = a.count("relative_path")? a.at("relative_path") : std::string();
		std::string fn = a.count("filename")? a.at("filename") : std::string();
		std::string mk = a.count("media_kind")? a.at("media_kind") : std::string();
		fs::path ap = pkgroot / rel;
		std::string hash = ""; long size = 0;
		if (fs::exists(ap) && fs::is_regular_file(ap)) { hash = md5_of_file(ap); size = (long)fs::file_size(ap); }
		long lid = msgid_to_eid.count(msgid)? msgid_to_eid[msgid] : 0;
		aid++; af << aid << "," << lid << "," << fn << "," << hash << "," << size << "," << mk << "\n";
	}
	af.close();

	std::cout<<"Test output written to: "<< outdir.string() <<"\n";
}

long parse_iso8601_to_unix(const std::string &s) {
	// handles formats like 2026-05-28T09:29:57Z or without Z
	std::tm tm{};
	int year=0, mon=0, day=0, hour=0, min=0, sec=0;
	if (sscanf_s(s.c_str(), "%d-%d-%dT%d:%d:%d", &year,&mon,&day,&hour,&min,&sec) >= 3) {
		tm.tm_year = year - 1900; tm.tm_mon = mon - 1; tm.tm_mday = day; tm.tm_hour = hour; tm.tm_min = min; tm.tm_sec = sec; tm.tm_isdst = 0;
		time_t t = _mkgmtime(&tm); // use _mkgmtime on Windows
		return (long)t;
	}
	// fallback: try integer timestamp
	try { return std::stol(s); } catch(...) { return 0; }
}

int main(int argc, char** argv) {
	bool testMode = false;
	std::string input;
	std::string outdb;
	// support either: --input <dir> --output <db>
	// or: a single positional path (directory or file) -> produce outputs next to it
	for (int i=1;i<argc;i++){
		std::string a = argv[i];
		if (a=="--input" && i+1<argc) input = argv[++i];
		else if (a=="--output" && i+1<argc) outdb = argv[++i];
		else if (a=="--test") {
			testMode = true;
			// allow positional input for --test too
		}
		else if (!a.empty() && a[0]=='-') {
			// unknown flag -> ignore
		}
		else if (input.empty()) {
			// positional path provided
			input = a;
		}
	}

	if (input.empty()) { std::cerr<<"Missing input. Provide --input <dir> or a single input path.\n"; return 2; }
	if (testMode) {
		// generate test data under input path and run test mode
		generate_test_data(input);
		run_test_mode(input);
		return 0;
	}
	// if outdb not provided, create a default output DB next to the input
	if (outdb.empty()) {
		std::filesystem::path p(input);
		if (std::filesystem::is_directory(p)) {
			outdb = (p / "parsed_output.db").string();
		} else {
			auto parent = p.parent_path();
			std::string stem = p.stem().string();
			outdb = (parent / (stem + std::string("_parsed.db"))).string();
		}
		std::cout<<"No --output provided; defaulting to: "<< outdb <<"\n";
	}
	fs::path inroot(input);
	if (!fs::exists(inroot) || !fs::is_directory(inroot)) { std::cerr<<"Input path does not exist or is not a directory: "<<input<<"\n"; return 3; }

	// find package root which contains shared_prefs and databases
	fs::path pkgroot = inroot;
	// if input points to workspace containing multiple package dirs, try to find a child dir that contains shared_prefs
	bool found_pkg = false;
	if (fs::exists(inroot / "shared_prefs") && fs::exists(inroot / "databases")) found_pkg = true;
	else {
		for (auto &d : fs::directory_iterator(inroot)) {
			if (!d.is_directory()) continue;
			fs::path p = d.path();
			if (fs::exists(p / "shared_prefs") && fs::exists(p / "databases")) { pkgroot = p; found_pkg = true; break; }
		}
	}
	if (!found_pkg) { std::cerr<<"Cannot find app package directory (missing shared_prefs/ or databases/)\n"; return 4; }

	// parse XML
	fs::path xmlp = pkgroot / "shared_prefs" / "account_profile.xml";
	std::string account, nickname, phone, email; int gender = 0; int age = 0;
	if (fs::exists(xmlp)) {
		std::string xml = read_all(xmlp);
		account = xml_extract(xml, "account");
		nickname = xml_extract(xml, "nickname");
		phone = xml_extract(xml, "phoneNumber");
		email = xml_extract(xml, "email");
		std::string g = xml_extract(xml, "gender");
		std::string a = xml_extract(xml, "age");
		try { age = std::stoi(a); } catch(...) { age = 0; }
		if (!g.empty()) {
			std::string lg=g; for(auto &c:lg) c=std::tolower((unsigned char)c);
			if (lg=="male" || lg=="1") gender=1; else if (lg=="female"||lg=="2") gender=2; else gender=0;
		}
	} else {
		std::cerr<<"Warning: cannot find "<<xmlp.string()<<", will try reading account from database\n";
	}

	// find source sqlite in databases/
	fs::path dbdir = pkgroot / "databases";
	if (!fs::exists(dbdir) || !fs::is_directory(dbdir)) { std::cerr<<"databases directory not found\n"; return 5; }
	fs::path srcdb;
	for (auto &e : fs::directory_iterator(dbdir)) {
		if (!e.is_regular_file()) continue;
		std::string ext = e.path().extension().string();
		if (ext==".sqlite" || ext==".db" || ext==".sqlite3") { srcdb = e.path(); break; }
	}
	if (srcdb.empty()) { std::cerr<<"No source sqlite database file found\n"; return 6; }

	// open source sqlite
	sqlite3 *src = nullptr;
	if (sqlite3_open(srcdb.string().c_str(), &src) != SQLITE_OK) { std::cerr<<"Cannot open source database: "<<sqlite3_errmsg(src)<<"\n"; return 7; }

	// if account not from xml, try from accounts table
	long current_account_id = -1;
	if (account.empty()) {
		const char *sql = "SELECT id, account, nickname FROM accounts LIMIT 1";
		sqlite3_stmt *stmt=nullptr;
		if (sqlite3_prepare_v2(src, sql, -1, &stmt, nullptr)==SQLITE_OK) {
			if (sqlite3_step(stmt)==SQLITE_ROW) {
				current_account_id = sqlite3_column_int(stmt,0);
				const unsigned char* a = sqlite3_column_text(stmt,1);
				const unsigned char* n = sqlite3_column_text(stmt,2);
				if (a) account = (const char*)a; if (n) nickname = (const char*)n;
			}
			sqlite3_finalize(stmt);
		}
	} else {
		// find account id
		const char *sql = "SELECT id FROM accounts WHERE account = ? LIMIT 1";
		sqlite3_stmt *stmt=nullptr;
		if (sqlite3_prepare_v2(src, sql, -1, &stmt, nullptr)==SQLITE_OK) {
			sqlite3_bind_text(stmt,1,account.c_str(),-1,SQLITE_STATIC);
			if (sqlite3_step(stmt)==SQLITE_ROW) current_account_id = sqlite3_column_int(stmt,0);
			sqlite3_finalize(stmt);
		}
	}

	// create/prepare output database
	sqlite3 *out = nullptr;
	if (sqlite3_open(outdb.c_str(), &out) != SQLITE_OK) { std::cerr<<"Cannot open target database: "<<sqlite3_errmsg(out)<<"\n"; sqlite3_close(src); return 8; }
	char *errmsg = nullptr;
	sqlite3_exec(out, "PRAGMA foreign_keys = ON;", nullptr, nullptr, &errmsg);
	// create tables
	const char *createtables =
		"CREATE TABLE IF NOT EXISTS userinfo (iid INTEGER PRIMARY KEY AUTOINCREMENT, usrname TEXT, nickname TEXT, phone_number TEXT, email TEXT, gender INTEGER, age INTEGER);"
		"CREATE TABLE IF NOT EXISTS event (eid INTEGER PRIMARY KEY AUTOINCREMENT, source_uid INTEGER, ppl TEXT, ppl2 TEXT, action TEXT, time INTEGER, content TEXT, FOREIGN KEY(source_uid) REFERENCES userinfo(iid));"
		"CREATE TABLE IF NOT EXISTS contact (cid INTEGER PRIMARY KEY AUTOINCREMENT, source_uid INTEGER, usrname TEXT, nickname TEXT, remark_name TEXT, gender INTEGER, signature TEXT, FOREIGN KEY(source_uid) REFERENCES userinfo(iid));"
		"CREATE TABLE IF NOT EXISTS attlink (aid INTEGER PRIMARY KEY AUTOINCREMENT, lid INTEGER, filename TEXT, hash TEXT, size INTEGER, type TEXT, FOREIGN KEY(lid) REFERENCES event(eid));";
	if (sqlite3_exec(out, createtables, nullptr, nullptr, &errmsg) != SQLITE_OK) {
		std::cerr<<"Failed to create target tables: "<< (errmsg?errmsg:"") <<"\n"; sqlite3_close(src); sqlite3_close(out); return 9;
	}

	// insert userinfo
	sqlite3_stmt *ins_user = nullptr;
	const char *ins_user_sql = "INSERT INTO userinfo(usrname,nickname,phone_number,email,gender,age) VALUES(?,?,?,?,?,?)";
	if (sqlite3_prepare_v2(out, ins_user_sql, -1, &ins_user, nullptr)!=SQLITE_OK) { std::cerr<<"prepare user insert failed\n"; }
	sqlite3_bind_text(ins_user,1,account.c_str(),-1,SQLITE_TRANSIENT);
	sqlite3_bind_text(ins_user,2,nickname.c_str(),-1,SQLITE_TRANSIENT);
	sqlite3_bind_text(ins_user,3,phone.c_str(),-1,SQLITE_TRANSIENT);
	sqlite3_bind_text(ins_user,4,email.c_str(),-1,SQLITE_TRANSIENT);
	sqlite3_bind_int(ins_user,5,gender);
	sqlite3_bind_int(ins_user,6,age);
	if (sqlite3_step(ins_user) != SQLITE_DONE) { std::cerr<<"Insert userinfo failed\n"; }
	sqlite3_finalize(ins_user);
	long source_uid = (long)sqlite3_last_insert_rowid(out);

	// read friends
	const char *q_friends = "SELECT account,nickname,remark_name,gender,signature,deleted FROM friends";
	sqlite3_stmt *st = nullptr;
	if (sqlite3_prepare_v2(src, q_friends, -1, &st, nullptr) == SQLITE_OK) {
		sqlite3_stmt *ins_c = nullptr;
		const char *ins_c_sql = "INSERT INTO contact(source_uid,usrname,nickname,remark_name,gender,signature) VALUES(?,?,?,?,?,?)";
		sqlite3_prepare_v2(out, ins_c_sql, -1, &ins_c, nullptr);
		while (sqlite3_step(st) == SQLITE_ROW) {
			const unsigned char* a = sqlite3_column_text(st,0);
			const unsigned char* n = sqlite3_column_text(st,1);
			const unsigned char* r = sqlite3_column_text(st,2);
			int g = 0; if (sqlite3_column_type(st,3) != SQLITE_NULL) g = sqlite3_column_int(st,3);
			const unsigned char* s = sqlite3_column_text(st,4);
			int deleted = 0; if (sqlite3_column_type(st,5) != SQLITE_NULL) deleted = sqlite3_column_int(st,5);
			std::string acc = a? (const char*)a : std::string();
			std::string nick = n? (const char*)n : std::string();
			std::string remark = r? (const char*)r : std::string();
			std::string sig = s? (const char*)s : std::string();
			// skip deleted contacts optionally - here we keep all
			sqlite3_bind_int(ins_c,1,(int)source_uid);
			sqlite3_bind_text(ins_c,2,acc.c_str(),-1,SQLITE_TRANSIENT);
			sqlite3_bind_text(ins_c,3,nick.c_str(),-1,SQLITE_TRANSIENT);
			sqlite3_bind_text(ins_c,4,remark.c_str(),-1,SQLITE_TRANSIENT);
			sqlite3_bind_int(ins_c,5,g);
			sqlite3_bind_text(ins_c,6,sig.c_str(),-1,SQLITE_TRANSIENT);
			if (sqlite3_step(ins_c) != SQLITE_DONE) { std::cerr<<"Insert contact failed for "<<acc<<"\n"; }
			sqlite3_reset(ins_c);
		}
		sqlite3_finalize(ins_c);
		sqlite3_finalize(st);
	} else {
		std::cerr<<"friends table missing or query failed\n";
	}

	// build helper map from friends.id -> account
	std::map<long,std::string> friendIdToAccount;
	const char *q_fmap = "SELECT id,account FROM friends";
	if (sqlite3_prepare_v2(src, q_fmap, -1, &st, nullptr)==SQLITE_OK) {
		while (sqlite3_step(st) == SQLITE_ROW) {
			long id = sqlite3_column_int(st,0);
			const unsigned char* a = sqlite3_column_text(st,1);
			if (a) friendIdToAccount[id] = (const char*)a;
		}
		sqlite3_finalize(st);
	}

	// process single conversations and messages
	const char *q_convs = "SELECT id,chat_type,peer_id FROM conversations WHERE chat_type = 'single'";
	if (sqlite3_prepare_v2(src, q_convs, -1, &st, nullptr)==SQLITE_OK) {
		sqlite3_stmt *ins_e = nullptr;
		const char *ins_e_sql = "INSERT INTO event(source_uid,ppl,ppl2,action,time,content) VALUES(?,?,?,?,?,?)";
		sqlite3_prepare_v2(out, ins_e_sql, -1, &ins_e, nullptr);
		sqlite3_stmt *st_msgs = nullptr;
		const char *q_msgs = "SELECT id,conversation_id,sender_id,receiver_id,message_type,created_at,payload_json FROM messages WHERE conversation_id = ? ORDER BY created_at ASC";
		while (sqlite3_step(st) == SQLITE_ROW) {
			long conv_id = sqlite3_column_int(st,0);
			const unsigned char* peer = sqlite3_column_text(st,2);
			long peer_id = 0; if (sqlite3_column_type(st,2) != SQLITE_NULL) peer_id = sqlite3_column_int(st,2);
			std::string peer_account;
			if (!friendIdToAccount.empty() && friendIdToAccount.count(peer_id)) peer_account = friendIdToAccount[peer_id];
			// prepare messages stmt
			if (sqlite3_prepare_v2(src, q_msgs, -1, &st_msgs, nullptr)!=SQLITE_OK) continue;
			sqlite3_bind_int(st_msgs,1,(int)conv_id);
			while (sqlite3_step(st_msgs) == SQLITE_ROW) {
				long msg_id = sqlite3_column_int(st_msgs,0);
				long sender_id = sqlite3_column_int(st_msgs,2);
				const unsigned char* mtype = sqlite3_column_text(st_msgs,4);
				const unsigned char* cat = sqlite3_column_text(st_msgs,5);
				const unsigned char* payload = sqlite3_column_text(st_msgs,6);
				std::string mtype_s = mtype? (const char*)mtype : std::string();
				std::string created_at = cat? (const char*)cat : std::string();
				std::string payload_s = payload? (const char*)payload : std::string();
				long ts = parse_iso8601_to_unix(created_at);
				std::string ppl = account;
				std::string ppl2 = peer_account.empty()? std::to_string(peer_id) : peer_account;
				bool is_sender_current = (sender_id == current_account_id);
				std::string action = "";
				if (mtype_s == "text") action = is_sender_current? "send_text" : "recv_text";
				else if (mtype_s == "image") action = is_sender_current? "send_image" : "recv_image";
				else if (mtype_s == "document") action = is_sender_current? "send_document" : "recv_document";
				else action = is_sender_current? (std::string("send(")+mtype_s+")") : (std::string("recv(")+mtype_s+")");
				std::string content = "";
				// extract text content from payload_json heuristically
				std::smatch mm;
				std::regex text_re("\\\"text\\\"\\s*:\\s*\\\"([^\\\\\\\"]+)\\\"");
				if (std::regex_search(payload_s, mm, text_re)) content = mm[1].str();
				else {
					// try "content":"..."
					std::regex cont_re("\\\"content\\\"\\s*:\\s*\\\"([^\\\\\\\"]+)\\\"");
					if (std::regex_search(payload_s, mm, cont_re)) content = mm[1].str();
				}
				if (content.empty()) content = payload_s.substr(0, 512);

				// insert event
				sqlite3_bind_int(ins_e,1,(int)source_uid);
				sqlite3_bind_text(ins_e,2,ppl.c_str(),-1,SQLITE_TRANSIENT);
				sqlite3_bind_text(ins_e,3,ppl2.c_str(),-1,SQLITE_TRANSIENT);
				sqlite3_bind_text(ins_e,4,action.c_str(),-1,SQLITE_TRANSIENT);
				sqlite3_bind_int(ins_e,5,(int)ts);
				sqlite3_bind_text(ins_e,6,content.c_str(),-1,SQLITE_TRANSIENT);
				if (sqlite3_step(ins_e) != SQLITE_DONE) { std::cerr<<"Insert event failed\n"; }
				sqlite3_reset(ins_e);
				long eid = sqlite3_last_insert_rowid(out);

				// attachments: try attachments table by message_id
				sqlite3_stmt *st_att = nullptr;
				const char *q_att = "SELECT relative_path,filename,size_bytes,content_hash,media_kind FROM attachments WHERE message_id = ?";
				if (sqlite3_prepare_v2(src, q_att, -1, &st_att, nullptr)==SQLITE_OK) {
					sqlite3_bind_int(st_att,1,(int)msg_id);
					while (sqlite3_step(st_att) == SQLITE_ROW) {
						const unsigned char* rpath = sqlite3_column_text(st_att,0);
						const unsigned char* fname = sqlite3_column_text(st_att,1);
						long size = 0; if (sqlite3_column_type(st_att,2) != SQLITE_NULL) size = sqlite3_column_int(st_att,2);
						const unsigned char* cth = sqlite3_column_text(st_att,3);
						const unsigned char* mk = sqlite3_column_text(st_att,4);
						std::string rel = rpath? (const char*)rpath: std::string();
						std::string fn = fname? (const char*)fname: std::string();
						std::string mk_s = mk? (const char*)mk: std::string();
						fs::path ap = pkgroot / rel;
						std::string hash = "";
						long actual_size = size;
						if (fs::exists(ap) && fs::is_regular_file(ap)) {
							hash = md5_of_file(ap);
							actual_size = (long)fs::file_size(ap);
						}
						// insert into attlink
						sqlite3_stmt *ins_a = nullptr;
						const char *ins_a_sql = "INSERT INTO attlink(lid,filename,hash,size,type) VALUES(?,?,?,?,?)";
						if (sqlite3_prepare_v2(out, ins_a_sql, -1, &ins_a, nullptr)==SQLITE_OK) {
							sqlite3_bind_int(ins_a,1,(int)eid);
							sqlite3_bind_text(ins_a,2,fn.c_str(),-1,SQLITE_TRANSIENT);
							sqlite3_bind_text(ins_a,3,hash.c_str(),-1,SQLITE_TRANSIENT);
							sqlite3_bind_int(ins_a,4,(int)actual_size);
							sqlite3_bind_text(ins_a,5,mk_s.c_str(),-1,SQLITE_TRANSIENT);
							if (sqlite3_step(ins_a) != SQLITE_DONE) { std::cerr<<"Insert attlink failed\n"; }
							sqlite3_finalize(ins_a);
						}
					}
					sqlite3_finalize(st_att);
				}
				// also try to find attachments referenced in payload_json by "path"
				std::regex path_re("\\\"path\\\"\\s*:\\s*\\\"([^\\\\\\\"]+)\\\"");
				auto it = std::sregex_iterator(payload_s.begin(), payload_s.end(), path_re);
				for (; it != std::sregex_iterator(); ++it) {
					std::smatch m = *it; std::string rel = m[1].str();
					fs::path ap = pkgroot / rel;
					std::string fn = ap.filename().string();
					std::string hash = ""; long actual_size = 0;
					if (fs::exists(ap) && fs::is_regular_file(ap)) { hash = md5_of_file(ap); actual_size = (long)fs::file_size(ap); }
					sqlite3_stmt *ins_a = nullptr; const char *ins_a_sql = "INSERT INTO attlink(lid,filename,hash,size,type) VALUES(?,?,?,?,?)";
					if (sqlite3_prepare_v2(out, ins_a_sql, -1, &ins_a, nullptr)==SQLITE_OK) {
						sqlite3_bind_int(ins_a,1,(int)eid);
						sqlite3_bind_text(ins_a,2,fn.c_str(),-1,SQLITE_TRANSIENT);
						sqlite3_bind_text(ins_a,3,hash.c_str(),-1,SQLITE_TRANSIENT);
						sqlite3_bind_int(ins_a,4,(int)actual_size);
						sqlite3_bind_text(ins_a,5,"attachment",-1,SQLITE_TRANSIENT);
						if (sqlite3_step(ins_a) != SQLITE_DONE) { std::cerr<<"Insert attlink failed (from payload)\n"; }
						sqlite3_finalize(ins_a);
					}
				}
			}
			sqlite3_finalize(st_msgs);
		}
		sqlite3_finalize(ins_e);
		sqlite3_finalize(st);
	}

	sqlite3_close(src);
	sqlite3_close(out);
	std::cout<<"Done. Output: "<<outdb<<"\n";
	return 0;
}
