// Minimal sqlite3.h shim for local build with placeholder sqlite3.c
// This header provides declarations used by main.cpp. Replace with real
// sqlite3.h from the SQLite amalgamation for production use.

#ifndef SQLITE3_SHIM_H
#define SQLITE3_SHIM_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>

typedef struct sqlite3 sqlite3;
typedef struct sqlite3_stmt sqlite3_stmt;

#define SQLITE_OK    0
#define SQLITE_ROW    100
#define SQLITE_DONE   101

// column type codes
#define SQLITE_INTEGER 1
#define SQLITE_FLOAT 2
#define SQLITE_TEXT 3
#define SQLITE_BLOB 4
#define SQLITE_NULL 5

// sentinel values used by sqlite3_bind_* destructor parameter
#define SQLITE_STATIC ((void(*)(void*))0)
#define SQLITE_TRANSIENT ((void(*)(void*))-1)

int sqlite3_open(const char *filename, sqlite3 **ppDb);
int sqlite3_close(sqlite3*);
const char *sqlite3_errmsg(sqlite3*);
int sqlite3_exec(sqlite3*, const char *sql, int (*callback)(void*,int,char**,char**), void*, char **errmsg);
int sqlite3_prepare_v2(sqlite3*, const char *zSql, int nByte, sqlite3_stmt **ppStmt, const char **pzTail);
int sqlite3_step(sqlite3_stmt*);
int sqlite3_finalize(sqlite3_stmt*);
int sqlite3_bind_text(sqlite3_stmt*, int, const char*, int, void(*)(void*));
int sqlite3_bind_int(sqlite3_stmt*, int, int);
int sqlite3_reset(sqlite3_stmt*);
long sqlite3_last_insert_rowid(sqlite3*);
int sqlite3_column_type(sqlite3_stmt*, int iCol);
int sqlite3_column_int(sqlite3_stmt*, int iCol);
const unsigned char* sqlite3_column_text(sqlite3_stmt*, int iCol);

#ifdef __cplusplus
}
#endif

#endif // SQLITE3_SHIM_H
