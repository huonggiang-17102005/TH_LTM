#include "../server/db/castle_db.h"
#include "../server/db/db.h"
#include "../server/db/db_sqlite_transaction.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static int exec_sql(sqlite3 *db, void *sql)
{
    char *error = NULL;
    int result = sqlite3_exec(db, sql, NULL, NULL, &error);
    if (error) fprintf(stderr, "%s\n", error);
    sqlite3_free(error);
    return result == SQLITE_OK ? DB_OK : DB_ERR;
}

static unsigned pushes;

static int receive_attack(int user, const char *line)
{
    assert(user == 1);
    assert(!strcmp(line, "PUSH_CASTLE_ATTACKED|0|1|2|5|1|1\n"));
    ++pushes;
    return 0;
}

static void expect(int user, const char *line, const char *expected)
{
    char result[1024];
    assert(castle_db_handle(user, line, result, sizeof result, receive_attack));
    if (strcmp(result, expected)) fprintf(stderr, "%s => %sExpected %s", line, result, expected);
    assert(!strcmp(result, expected));
}

int main(void)
{
    assert(db_init(":memory:") == DB_OK);
    FILE *file = fopen("server/db/schema.sql", "rb");
    assert(file);
    char schema[16384];
    size_t length = fread(schema, 1, sizeof schema - 1, file);
    assert(length < sizeof schema - 1 && !ferror(file));
    fclose(file);
    schema[length] = '\0';
    assert(db_sqlite_transaction(exec_sql, schema) == DB_OK);
    assert(db_sqlite_transaction(exec_sql,
        "INSERT INTO users(id,username,password_hash) VALUES(1,'one','x'),(2,'two','x'),(3,'three','x');"
        "INSERT INTO matches(id,status) VALUES(1,'active'),(2,'finished');"
        "INSERT INTO teams(id,name,leader_id,match_id) VALUES(1,'One',1,1),(2,'Two',2,1),(3,'Three',3,2);"
        "INSERT INTO team_members(team_id,user_id) VALUES(1,1),(2,2),(3,3);"
        "INSERT INTO questions(id,category,prompt,options_json,correct_index) VALUES"
        "(1,'castle','First','[\"A\",\"B\",\"C\",\"D\"]',1),(2,'castle','Next','[\"A\",\"B\",\"C\",\"D\"]',2);"
        "INSERT INTO castles(id,match_id,name,x,y,owner_team_id,defense_item,def_value,current_question_id)"
        "VALUES(1,1,'Keep',0,0,1,'fence',200,1),(2,2,'Other',0,0,NULL,'none',0,NULL);"
        "INSERT INTO inventory(team_id,item_type,item_id,quantity) VALUES"
        "(1,'defense','fence',1),(2,'weapon','ballista',2);") == DB_OK);
    expect(3, "CASTLE_INFO|a|1", "ERR|a|FORBIDDEN|FORBIDDEN\n");
    expect(2, "CASTLE_INFO|a|2", "ERR|a|CASTLE_NOT_FOUND|CASTLE_NOT_FOUND\n");
    expect(1, "CASTLE_INFO|a|1", "OK|a|1|0|1|0|0|0\n");
    expect(1, "CASTLE_EQUIP|b|1|1", "OK|b|1|1|2|0|0|0\n");
    expect(1, "CASTLE_EQUIP|c|1|1", "ERR|c|ITEM_UNAVAILABLE|ITEM_UNAVAILABLE\n");
    assert(db_sqlite_transaction(exec_sql,
        "CREATE TRIGGER prevent_castle_save BEFORE UPDATE ON castles BEGIN "
        "SELECT raise(ABORT, 'forced rollback'); END;") == DB_OK);
    expect(2, "CASTLE_ATTACK|d|1|5|1|1", "ERR|d|STORAGE|STORAGE\n");
    assert(pushes == 0);
    assert(db_sqlite_transaction(exec_sql, "DROP TRIGGER prevent_castle_save;") == DB_OK);
    expect(2, "CASTLE_ATTACK|e|1|5|1|1", "OK|e|1\n");
    expect(2, "CASTLE_ATTACK|f|1|5|1|2", "OK|f|1\n");
    assert(pushes == 2);
    expect(2, "CASTLE_QUESTION|g|1", "OK|g|3|First|A|B|C|D\n");
    expect(2, "CASTLE_CAPTURE|h|1|3|2", "OK|h|2|4|0|0|0|0\n");
    expect(1, "CASTLE_QUESTION|i|1", "OK|i|4|Next|A|B|C|D\n");
    DbCastle shared;
    assert(db_castle_get(1, &shared) == DB_OK);
    assert(shared.owner_team_id == 2 && shared.current_question_id == 2);
    db_close();
    puts("Castle SQLite tests passed.");
    return 0;
}
