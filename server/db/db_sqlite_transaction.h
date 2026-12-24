#ifndef DB_SQLITE_TRANSACTION_H
#define DB_SQLITE_TRANSACTION_H

#include <sqlite3.h>

/* Callback runs with the shared DB mutex held. Use the supplied connection
   directly and return DB_OK to commit. Other DB APIs take the same mutex. */
int db_sqlite_transaction(int (*run)(sqlite3 *, void *), void *context);

#endif
