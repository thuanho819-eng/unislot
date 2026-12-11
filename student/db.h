#ifndef STUDENT_DB_H
#define STUDENT_DB_H


#include <string>
#include <vector>
#include <deque>
#include "../database/database.h"

class SqlQuery {
public:
    SqlQuery(Database& db, const std::string& sql);
    ~SqlQuery();

    SqlQuery(const SqlQuery&) = delete;
    SqlQuery& operator=(const SqlQuery&) = delete;

    SqlQuery& bind(const std::string& utf8Text);
    SqlQuery& bind(int value);

    bool exec();                
    bool next();                 
    bool nextResult();           

    std::string get(int column);         
    int getInt(int column, int fallback = 0);

    const std::string& error() const { return lastError; }

private:
    struct Param {
        bool isText = true;
        std::basic_string<SQLWCHAR> text;
        SQLINTEGER number = 0;
        SQLLEN indicator = 0;
    };

    SQLHSTMT stmt = SQL_NULL_HSTMT;
    std::string sqlText;
    std::deque<Param> params;
    std::string lastError;

    void captureError();
};

std::basic_string<SQLWCHAR> utf8ToSqlW(const std::string& text);
std::string sqlWToUtf8(const SQLWCHAR* data, size_t length);

#endif
