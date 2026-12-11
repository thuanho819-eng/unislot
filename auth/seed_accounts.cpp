
#include <cstdio>
#include "password.h"
#include "../database/database.h"

#include <iostream>
#include <string>
#include <vector>

using namespace std;


bool insertAccount(
    SQLHDBC connection,
    const string& id,
    const string& username,
    const string& role,
    const string& maSV,
    const string& maGV,
    const vector<unsigned char>& hash
) {
    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!SQL_SUCCEEDED(
        SQLAllocHandle(SQL_HANDLE_STMT, connection, &stmt)
    )) {
        cout << "Khong tao duoc SQL statement!\n";
        return false;
    }

    auto showError = [&]() {
        SQLCHAR state[6] = {};
        SQLCHAR message[1024] = {};
        SQLINTEGER nativeError = 0;
        SQLSMALLINT messageLength = 0;

        SQLSMALLINT record = 1;

        while (SQLGetDiagRecA(
            SQL_HANDLE_STMT,
            stmt,
            record,
            state,
            &nativeError,
            message,
            sizeof(message),
            &messageLength
        ) != SQL_NO_DATA) {
            cout << "SQLSTATE: " << state << "\n";
            cout << "Loi SQL: " << message << "\n";
            record++;
        }
    };

    const char* query =
        "IF NOT EXISTS (SELECT 1 FROM dbo.TAI_KHOAN "
        "WHERE TenDangNhap = ?) "
        "INSERT INTO dbo.TAI_KHOAN "
        "(MaTaiKhoan, TenDangNhap, MatKhauHash, "
        "TrangThai, MaVaiTro, MaSV, MaGV) "
        "VALUES (?, ?, ?, DEFAULT, ?, ?, ?)";

    if (!SQL_SUCCEEDED(
        SQLPrepareA(stmt, (SQLCHAR*)query, SQL_NTS)
    )) {
        showError();
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    SQLLEN usernameLen = (SQLLEN)username.size();
    SQLLEN idLen = (SQLLEN)id.size();
    SQLLEN roleLen = (SQLLEN)role.size();
    SQLLEN hashLen = (SQLLEN)hash.size();

    SQLLEN svLen = maSV.empty()
        ? SQL_NULL_DATA
        : (SQLLEN)maSV.size();

    SQLLEN gvLen = maGV.empty()
        ? SQL_NULL_DATA
        : (SQLLEN)maGV.size();

    bool ok = true;

    ok &= SQL_SUCCEEDED(SQLBindParameter(
        stmt, 1, SQL_PARAM_INPUT,
        SQL_C_CHAR, SQL_VARCHAR,
        150, 0,
        (SQLPOINTER)username.c_str(),
        (SQLLEN)username.size() + 1,
        &usernameLen
    ));

    ok &= SQL_SUCCEEDED(SQLBindParameter(
        stmt, 2, SQL_PARAM_INPUT,
        SQL_C_CHAR, SQL_VARCHAR,
        15, 0,
        (SQLPOINTER)id.c_str(),
        (SQLLEN)id.size() + 1,
        &idLen
    ));

    ok &= SQL_SUCCEEDED(SQLBindParameter(
        stmt, 3, SQL_PARAM_INPUT,
        SQL_C_CHAR, SQL_VARCHAR,
        150, 0,
        (SQLPOINTER)username.c_str(),
        (SQLLEN)username.size() + 1,
        &usernameLen
    ));

    ok &= SQL_SUCCEEDED(SQLBindParameter(
        stmt, 4, SQL_PARAM_INPUT,
        SQL_C_BINARY, SQL_VARBINARY,
        48, 0,
        (SQLPOINTER)hash.data(),
        (SQLLEN)hash.size(),
        &hashLen
    ));

    ok &= SQL_SUCCEEDED(SQLBindParameter(
        stmt, 5, SQL_PARAM_INPUT,
        SQL_C_CHAR, SQL_VARCHAR,
        15, 0,
        (SQLPOINTER)role.c_str(),
        (SQLLEN)role.size() + 1,
        &roleLen
    ));

    ok &= SQL_SUCCEEDED(SQLBindParameter(
        stmt, 6, SQL_PARAM_INPUT,
        SQL_C_CHAR, SQL_VARCHAR,
        15, 0,
        maSV.empty() ? nullptr : (SQLPOINTER)maSV.c_str(),
        (SQLLEN)maSV.size() + 1,
        &svLen
    ));

    ok &= SQL_SUCCEEDED(SQLBindParameter(
        stmt, 7, SQL_PARAM_INPUT,
        SQL_C_CHAR, SQL_VARCHAR,
        15, 0,
        maGV.empty() ? nullptr : (SQLPOINTER)maGV.c_str(),
        (SQLLEN)maGV.size() + 1,
        &gvLen
    ));

    if (!ok) {
        cout << "Loi gan tham so SQL!\n";
        showError();
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    SQLRETURN result = SQLExecute(stmt);

    if (!SQL_SUCCEEDED(result)) {
        showError();
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return true;
}

bool updateAdminPassword(
    SQLHDBC connection,
    const vector<unsigned char>& hash
) {
    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!SQL_SUCCEEDED(
        SQLAllocHandle(SQL_HANDLE_STMT, connection, &stmt)
    )) {
        cout << "Khong tao duoc SQL statement!\n";
        return false;
    }

    const char* query =
        "UPDATE dbo.TAI_KHOAN "
        "SET MatKhauHash = ? "
        "WHERE TenDangNhap = 'admin' "
        "AND MaVaiTro = 'ADMIN'";

    if (!SQL_SUCCEEDED(
        SQLPrepareA(stmt, (SQLCHAR*)query, SQL_NTS)
    )) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    SQLLEN hashLen = (SQLLEN)hash.size();

    if (!SQL_SUCCEEDED(SQLBindParameter(
        stmt, 1, SQL_PARAM_INPUT,
        SQL_C_BINARY, SQL_VARBINARY,
        48, 0,
        (SQLPOINTER)hash.data(),
        (SQLLEN)hash.size(),
        &hashLen
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    SQLRETURN result = SQLExecute(stmt);

    if (!SQL_SUCCEEDED(result)) {
        cout << "Cap nhat mat khau admin that bai!\n";
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    SQLLEN affectedRows = 0;
    SQLRowCount(stmt, &affectedRows);

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    if (affectedRows != 1) {
        cout << "Khong tim thay dung mot tai khoan admin!\n";
        return false;
    }

    cout << "Da dat lai mat khau admin thanh cong!\n";
    return true;
}

int main() {
    Database db;

    cout << "===== TAO TAI KHOAN UNISLOT =====\n";

    if (!db.connect()) {
        cout << "Khong ket noi duoc SQL Server!\n";
        return 1;
    }

    cout << "Ket noi SQL Server thanh cong!\n";

    vector<unsigned char> hash = hashPassword("123456");

    if (hash.empty()) {
        cout << "Khong the ma hoa mat khau!\n";
        db.disconnect();
        return 1;
    }
    struct Account {
        string id;
        string username;
        string role;
        string maSV;
        string maGV;
    };

    vector<Account> accounts = {
        {"TK001", "sv001", "SV", "49.01.104.001", ""},
        {"TK002", "sv002", "SV", "49.01.104.002", ""},
        {"TK003", "sv003", "SV", "49.01.104.003", ""},
        {"TK004", "sv004", "SV", "49.01.104.004", ""},
        {"TK005", "sv005", "SV", "49.01.104.005", ""},
        {"TK006", "gv001", "GV", "", "GV001"},
        {"TK007", "gv002", "GV", "", "GV002"},
        {"TK008", "gv003", "GV", "", "GV003"},
        {"TK009", "admin", "ADMIN", "", ""}
    };

    int nextId = 10;
    auto fmt = [](const char* pattern, int n) {
        char buf[32];
        snprintf(buf, sizeof(buf), pattern, n);
        return string(buf);
    };
    for (int i = 6; i <= 30; ++i)
        accounts.push_back({fmt("TK%03d", nextId++), fmt("sv%03d", i), "SV", fmt("49.01.104.%03d", i), ""});
    for (int i = 1; i <= 5; ++i)
        accounts.push_back({fmt("TK%03d", nextId++), fmt("sv%03d", 30 + i), "SV", fmt("49.01.101.%03d", i), ""});
    for (int i = 4; i <= 12; ++i)
        accounts.push_back({fmt("TK%03d", nextId++), fmt("gv%03d", i), "GV", "", fmt("GV%03d", i)});

    int successCount = 0;

    for (const auto& account : accounts) {
        if (insertAccount(
            db.getConnectionHandle(),
            account.id,
            account.username,
            account.role,
            account.maSV,
            account.maGV,
            hash
        )) {
            cout << "Xu ly thanh cong: "
                 << account.username << "\n";
            successCount++;
        } else {
            cout << "That bai: "
                 << account.username << "\n";
        }
    }

    cout << "\nTong so tai khoan xu ly thanh cong: "
         << successCount << "/" << accounts.size() << "\n";

    db.disconnect();

    return 0;
}
