
#ifndef ADMIN_ACCOUNTS_H
#define ADMIN_ACCOUNTS_H

#include <string>
#include <vector>

#include "../database/database.h"

struct AdminAccount {
    std::string maTaiKhoan;
    std::string tenDangNhap;
    std::string vaiTro;
    std::string trangThai;
    std::string maDoiTuong;
};

class AdminAccounts {
private:
    Database& db;

public:
    explicit AdminAccounts(Database& database);

    bool getAccounts(
        const std::string& keyword,
        std::vector<AdminAccount>& accounts
    );

    bool updateAccountStatus(
        const std::string& maTaiKhoan,
        const std::string& trangThai
    );

    std::string renderHTML(
        const std::string& adminName,
        const std::string& keyword,
        const std::vector<AdminAccount>& accounts
    );
};

#endif
