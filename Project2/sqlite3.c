/* sqlite3.c placeholder
   You must replace this file with the real SQLite amalgamation (sqlite3.c)
   downloaded from https://sqlite.org/download.html to get a working build.
   This placeholder provides minimal stubs so the project can link for testing
   in environments where SQLite is not available.
*/

#include "sqlite3.h"
#include <stdio.h>

// Provide C linkage so this stub can be linked from C++ code when compiled as C++.
#ifdef __cplusplus
extern "C" {
#endif

int sqlite3_open(const char *filename, sqlite3 **ppDb) { (void)filename; if (ppDb) *ppDb = NULL; return -1; }
int sqlite3_close(sqlite3* db) { (void)db; return -1; }
const char *sqlite3_errmsg(sqlite3* db) { (void)db; return "sqlite stub"; }
int sqlite3_exec(sqlite3* db, const char *sql, int (*callback)(void*,int,char**,char**), void* a, char **errmsg) { (void)db; (void)sql; (void)callback; (void)a; if (errmsg) *errmsg = NULL; return -1; }
int sqlite3_prepare_v2(sqlite3* db, const char *zSql, int nByte, sqlite3_stmt **ppStmt, const char **pzTail) { (void)db; (void)zSql; (void)nByte; if (ppStmt) *ppStmt = NULL; if (pzTail) *pzTail = NULL; return -1; }
int sqlite3_step(sqlite3_stmt* s) { (void)s; return -1; }
int sqlite3_finalize(sqlite3_stmt* s) { (void)s; return -1; }
int sqlite3_bind_text(sqlite3_stmt* s, int idx, const char* txt, int n, void(*destructor)(void*)) { (void)s; (void)idx; (void)txt; (void)n; (void)destructor; return -1; }
int sqlite3_bind_int(sqlite3_stmt* s, int idx, int v) { (void)s; (void)idx; (void)v; return -1; }
int sqlite3_reset(sqlite3_stmt* s) { (void)s; return -1; }
long sqlite3_last_insert_rowid(sqlite3* db) { (void)db; return 0; }
int sqlite3_column_type(sqlite3_stmt* s, int iCol) { (void)s; (void)iCol; return SQLITE_NULL; }
int sqlite3_column_int(sqlite3_stmt* s, int iCol) { (void)s; (void)iCol; return 0; }
const unsigned char* sqlite3_column_text(sqlite3_stmt* s, int iCol) { (void)s; (void)iCol; return (const unsigned char*)""; }

#ifdef __cplusplus
}
#endif
