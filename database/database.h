
#ifndef DATABASE_H
#define DATABASE_H

#include <windows.h>
#include <sql.h>
#include <sqlext.h>
#include <string>

class Database {
private:
    SQLHENV hEnv;
    SQLHDBC hDbc;
    bool connected;

    void showError(SQLSMALLINT handleType, SQLHANDLE handle);

public:
    Database();
    ~Database();

    bool connect();
    void disconnect();
    bool isConnected() const;
    SQLHDBC getConnectionHandle() const;
};

#endif
