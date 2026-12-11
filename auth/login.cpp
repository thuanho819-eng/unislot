
#include "login.h"
#include "password.h"

#include <vector>
#include <string>

Login::Login(Database& database)
    : db(database) {
}

bool Login::authenticate(
    const std::string& username,
    const std::string& password,
    User& user
) {
    SQLHDBC connection = db.getConnectionHandle();

    if (connection == SQL_NULL_HDBC) {
        return false;
    }

    SQLHSTMT statement = SQL_NULL_HSTMT;

    if (!SQL_SUCCEEDED(SQLAllocHandle(
        SQL_HANDLE_STMT,
        connection,
        &statement
    ))) {
        return false;
    }

    const char* query =
        "SELECT MaTaiKhoan, TenDangNhap, MatKhauHash, "
        "MaVaiTro, MaSV, MaGV "
        "FROM dbo.TAI_KHOAN "
        "WHERE TenDangNhap = ? "
        "AND TrangThai = "
        "NCHAR(72)+NCHAR(111)+NCHAR(7841)+"
        "NCHAR(116)+NCHAR(32)+NCHAR(273)+"
        "NCHAR(7897)+NCHAR(110)+NCHAR(103)";

    if (!SQL_SUCCEEDED(SQLPrepareA(
        statement,
        (SQLCHAR*)query,
        SQL_NTS
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, statement);
        return false;
    }

    SQLLEN usernameLength =
        static_cast<SQLLEN>(username.size());

    if (!SQL_SUCCEEDED(SQLBindParameter(
        statement,
        1,
        SQL_PARAM_INPUT,
        SQL_C_CHAR,
        SQL_VARCHAR,
        150,
        0,
        (SQLPOINTER)username.c_str(),
        static_cast<SQLLEN>(username.size() + 1),
        &usernameLength
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, statement);
        return false;
    }

    if (!SQL_SUCCEEDED(SQLExecute(statement))) {
        SQLFreeHandle(SQL_HANDLE_STMT, statement);
        return false;
    }

    if (!SQL_SUCCEEDED(SQLFetch(statement))) {
        SQLFreeHandle(SQL_HANDLE_STMT, statement);
        return false;
    }

    char maTaiKhoan[50] = {};
    char tenDangNhap[150] = {};
    char maVaiTro[30] = {};
    char maSV[50] = {};
    char maGV[50] = {};

    unsigned char hashBuffer[64] = {};

    SQLLEN accountLength = 0;
    SQLLEN nameLength = 0;
    SQLLEN hashLength = 0;
    SQLLEN roleLength = 0;
    SQLLEN svLength = 0;
    SQLLEN gvLength = 0;

    bool readSuccess =
        SQL_SUCCEEDED(SQLGetData(
            statement, 1, SQL_C_CHAR,
            maTaiKhoan, sizeof(maTaiKhoan),
            &accountLength
        )) &&
        SQL_SUCCEEDED(SQLGetData(
            statement, 2, SQL_C_CHAR,
            tenDangNhap, sizeof(tenDangNhap),
            &nameLength
        )) &&
        SQL_SUCCEEDED(SQLGetData(
            statement, 3, SQL_C_BINARY,
            hashBuffer, sizeof(hashBuffer),
            &hashLength
        )) &&
        SQL_SUCCEEDED(SQLGetData(
            statement, 4, SQL_C_CHAR,
            maVaiTro, sizeof(maVaiTro),
            &roleLength
        )) &&
        SQL_SUCCEEDED(SQLGetData(
            statement, 5, SQL_C_CHAR,
            maSV, sizeof(maSV),
            &svLength
        )) &&
        SQL_SUCCEEDED(SQLGetData(
            statement, 6, SQL_C_CHAR,
            maGV, sizeof(maGV),
            &gvLength
        ));

    SQLFreeHandle(SQL_HANDLE_STMT, statement);

    if (!readSuccess || hashLength != 48) {
        return false;
    }

    std::vector<unsigned char> storedHash(
        hashBuffer,
        hashBuffer + hashLength
    );

    if (!verifyPassword(password, storedHash)) {
        return false;
    }

    user.maTaiKhoan = maTaiKhoan;
    user.tenDangNhap = tenDangNhap;
    user.maVaiTro = maVaiTro;

    user.maSV = (svLength == SQL_NULL_DATA)
        ? ""
        : maSV;

    user.maGV = (gvLength == SQL_NULL_DATA)
        ? ""
        : maGV;

    user.loggedIn = true;

    return true;
}
