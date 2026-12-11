
#include "database.h"
#include <iostream>

Database::Database() {
    hEnv = SQL_NULL_HENV;
    hDbc = SQL_NULL_HDBC;
    connected = false;
}

Database::~Database() {
    disconnect();
}

void Database::showError(SQLSMALLINT handleType, SQLHANDLE handle) {
    SQLCHAR state[6];
    SQLCHAR message[1024];
    SQLINTEGER nativeError;
    SQLSMALLINT messageLength;

    SQLSMALLINT index = 1;

    while (SQLGetDiagRecA(
        handleType,
        handle,
        index,
        state,
        &nativeError,
        message,
        sizeof(message),
        &messageLength
    ) == SQL_SUCCESS) {
        std::cerr << "SQL State: " << state << std::endl;
        std::cerr << "Error: " << message << std::endl;
        index++;
    }
}

bool Database::connect() {
    SQLRETURN ret;

    ret = SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &hEnv);

    if (!SQL_SUCCEEDED(ret)) {
        std::cerr << "Khong the tao ODBC Environment!\n";
        return false;
    }

    ret = SQLSetEnvAttr(
        hEnv,
        SQL_ATTR_ODBC_VERSION,
        (SQLPOINTER)SQL_OV_ODBC3,
        0
    );

    if (!SQL_SUCCEEDED(ret)) {
        showError(SQL_HANDLE_ENV, hEnv);
        disconnect();
        return false;
    }

    ret = SQLAllocHandle(SQL_HANDLE_DBC, hEnv, &hDbc);

    if (!SQL_SUCCEEDED(ret)) {
        showError(SQL_HANDLE_ENV, hEnv);
        disconnect();
        return false;
    }

    SQLCHAR connectionString[] =
        "Driver={ODBC Driver 18 for SQL Server};"
        "Server=localhost;"
        "Database=UniSlot;"
        "Trusted_Connection=yes;"
        "TrustServerCertificate=yes;";

    SQLCHAR outputString[1024];
    SQLSMALLINT outputLength;

    ret = SQLDriverConnectA(
        hDbc,
        NULL,
        connectionString,
        SQL_NTS,
        outputString,
        sizeof(outputString),
        &outputLength,
        SQL_DRIVER_NOPROMPT
    );

    if (SQL_SUCCEEDED(ret)) {
        connected = true;
        std::cout << "Ket noi SQL Server thanh cong!\n";
        std::cout << "Database: UniSlot\n";
        return true;
    }

    std::cerr << "Ket noi SQL Server that bai!\n";
    showError(SQL_HANDLE_DBC, hDbc);

    disconnect();
    return false;
}

void Database::disconnect() {
    if (hDbc != SQL_NULL_HDBC) {
        if (connected) {
            SQLDisconnect(hDbc);
        }

        SQLFreeHandle(SQL_HANDLE_DBC, hDbc);
        hDbc = SQL_NULL_HDBC;
    }

    if (hEnv != SQL_NULL_HENV) {
        SQLFreeHandle(SQL_HANDLE_ENV, hEnv);
        hEnv = SQL_NULL_HENV;
    }

    connected = false;
}

bool Database::isConnected() const {
    return connected;
}

SQLHDBC Database::getConnectionHandle() const {
    return hDbc;
}
