
#ifndef LOGIN_H
#define LOGIN_H

#include <string>
#include "../database/database.h"

struct User {
    std::string maTaiKhoan;
    std::string tenDangNhap;
    std::string maVaiTro;
    std::string maSV;
    std::string maGV;

    bool loggedIn = false;
};

class Login {
private:
    Database& db;

public:
    explicit Login(Database& database);

    bool authenticate(
        const std::string& username,
        const std::string& password,
        User& user
    );
};

#endif
