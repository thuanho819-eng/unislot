#include "db.h"

#include <iostream>

std::basic_string<SQLWCHAR> utf8ToSqlW(const std::string& text) {
    std::basic_string<SQLWCHAR> out;
    size_t i = 0;

    while (i < text.size()) {
        unsigned char c = static_cast<unsigned char>(text[i]);
        unsigned int code = 0;
        int extra = 0;

        if (c < 0x80) { code = c; extra = 0; }
        else if ((c & 0xE0) == 0xC0) { code = c & 0x1F; extra = 1; }
        else if ((c & 0xF0) == 0xE0) { code = c & 0x0F; extra = 2; }
        else if ((c & 0xF8) == 0xF0) { code = c & 0x07; extra = 3; }
        else { i++; continue; }

        bool ok = true;
        for (int k = 1; k <= extra; k++) {
            if (i + k >= text.size()) { ok = false; break; }
            unsigned char cc = static_cast<unsigned char>(text[i + k]);
            if ((cc & 0xC0) != 0x80) { ok = false; break; }
            code = (code << 6) | (cc & 0x3F);
        }

        if (!ok) { i++; continue; }
        i += extra + 1;

        if (code >= 0x10000) {
            code -= 0x10000;
            out.push_back(static_cast<SQLWCHAR>(0xD800 + (code >> 10)));
            out.push_back(static_cast<SQLWCHAR>(0xDC00 + (code & 0x3FF)));
        } else {
            out.push_back(static_cast<SQLWCHAR>(code));
        }
    }

    return out;
}

std::string sqlWToUtf8(const SQLWCHAR* data, size_t length) {
    std::string out;

    for (size_t i = 0; i < length; i++) {
        unsigned int code = static_cast<unsigned int>(data[i]) & 0xFFFF;

        if (code >= 0xD800 && code <= 0xDBFF && i + 1 < length) {
            unsigned int low = static_cast<unsigned int>(data[i + 1]) & 0xFFFF;
            if (low >= 0xDC00 && low <= 0xDFFF) {
                code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                i++;
            }
        }

        if (code < 0x80) {
            out += static_cast<char>(code);
        } else if (code < 0x800) {
            out += static_cast<char>(0xC0 | (code >> 6));
            out += static_cast<char>(0x80 | (code & 0x3F));
        } else if (code < 0x10000) {
            out += static_cast<char>(0xE0 | (code >> 12));
            out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (code & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (code >> 18));
            out += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (code & 0x3F));
        }
    }

    return out;
}

SqlQuery::SqlQuery(Database& db, const std::string& sql)
    : sqlText(sql) {
    SQLHDBC connection = db.getConnectionHandle();

    if (connection == SQL_NULL_HDBC ||
        !SQL_SUCCEEDED(SQLAllocHandle(SQL_HANDLE_STMT, connection, &stmt))) {
        stmt = SQL_NULL_HSTMT;
        lastError = "Khong tao duoc cau lenh SQL";
    }
}

SqlQuery::~SqlQuery() {
    if (stmt != SQL_NULL_HSTMT) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    }
}

SqlQuery& SqlQuery::bind(const std::string& utf8Text) {
    Param p;
    p.isText = true;
    p.text = utf8ToSqlW(utf8Text);
    params.push_back(p);
    return *this;
}

SqlQuery& SqlQuery::bind(int value) {
    Param p;
    p.isText = false;
    p.number = value;
    params.push_back(p);
    return *this;
}

void SqlQuery::captureError() {
    if (stmt == SQL_NULL_HSTMT) return;

    SQLCHAR state[6] = {};
    SQLCHAR message[1024] = {};
    SQLINTEGER nativeError = 0;
    SQLSMALLINT length = 0;

    if (SQL_SUCCEEDED(SQLGetDiagRec(SQL_HANDLE_STMT, stmt, 1, state,
                                    &nativeError, message,
                                    sizeof(message), &length))) {
        lastError = std::string((char*)state) + ": " + (char*)message;
        std::cerr << "[SQL] " << lastError << "\n";
    }
}

bool SqlQuery::exec() {
    if (stmt == SQL_NULL_HSTMT) return false;

    if (!SQL_SUCCEEDED(SQLPrepare(stmt, (SQLCHAR*)sqlText.c_str(), SQL_NTS))) {
        captureError();
        return false;
    }

    SQLUSMALLINT index = 1;

    for (Param& p : params) {
        SQLRETURN r;

        if (p.isText) {
            SQLULEN size = p.text.empty() ? 1 : p.text.size();
            p.indicator = static_cast<SQLLEN>(p.text.size() * sizeof(SQLWCHAR));
            r = SQLBindParameter(stmt, index, SQL_PARAM_INPUT,
                                 SQL_C_WCHAR, SQL_WVARCHAR,
                                 size, 0,
                                 (SQLPOINTER)p.text.c_str(),
                                 p.indicator, &p.indicator);
        } else {
            p.indicator = 0;
            r = SQLBindParameter(stmt, index, SQL_PARAM_INPUT,
                                 SQL_C_SLONG, SQL_INTEGER,
                                 0, 0, &p.number, 0, &p.indicator);
        }

        if (!SQL_SUCCEEDED(r)) {
            captureError();
            return false;
        }

        index++;
    }

    SQLRETURN r = SQLExecute(stmt);

    if (r == SQL_NO_DATA) return true;

    if (!SQL_SUCCEEDED(r)) {
        captureError();
        return false;
    }

    SQLSMALLINT columns = 0;
    SQLNumResultCols(stmt, &columns);

    while (columns == 0) {
        r = SQLMoreResults(stmt);
        if (r == SQL_NO_DATA) break;
        if (!SQL_SUCCEEDED(r)) { captureError(); return false; }
        SQLNumResultCols(stmt, &columns);
    }

    return true;
}

bool SqlQuery::next() {
    if (stmt == SQL_NULL_HSTMT) return false;

    SQLRETURN r = SQLFetch(stmt);

    if (r == SQL_NO_DATA) return false;

    if (!SQL_SUCCEEDED(r)) {
        captureError();
        return false;
    }

    return true;
}

bool SqlQuery::nextResult() {
    SQLRETURN r = SQLMoreResults(stmt);
    SQLSMALLINT columns = 0;

    while (SQL_SUCCEEDED(r)) {
        SQLNumResultCols(stmt, &columns);
        if (columns > 0) return true;
        r = SQLMoreResults(stmt);
    }

    return false;
}

std::string SqlQuery::get(int column) {
    std::string result;
    SQLWCHAR buffer[1024];
    SQLLEN indicator = 0;

    while (true) {
        SQLRETURN r = SQLGetData(stmt, static_cast<SQLUSMALLINT>(column),
                                 SQL_C_WCHAR, buffer, sizeof(buffer),
                                 &indicator);

        if (r == SQL_NO_DATA) break;
        if (!SQL_SUCCEEDED(r)) { captureError(); break; }
        if (indicator == SQL_NULL_DATA) return "";

        size_t maxChars = sizeof(buffer) / sizeof(SQLWCHAR) - 1;
        size_t chars;

        if (indicator == SQL_NO_TOTAL ||
            indicator / (SQLLEN)sizeof(SQLWCHAR) > (SQLLEN)maxChars) {
            chars = maxChars;
        } else {
            chars = static_cast<size_t>(indicator) / sizeof(SQLWCHAR);
        }

        result += sqlWToUtf8(buffer, chars);

        if (r == SQL_SUCCESS) break; 
    }

    return result;
}

int SqlQuery::getInt(int column, int fallback) {
    SQLINTEGER value = 0;
    SQLLEN indicator = 0;

    SQLRETURN r = SQLGetData(stmt, static_cast<SQLUSMALLINT>(column),
                             SQL_C_SLONG, &value, 0, &indicator);

    if (!SQL_SUCCEEDED(r) || indicator == SQL_NULL_DATA) {
        return fallback;
    }

    return static_cast<int>(value);
}
