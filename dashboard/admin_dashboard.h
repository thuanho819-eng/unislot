
#ifndef ADMIN_DASHBOARD_H
#define ADMIN_DASHBOARD_H

#include <string>
#include "../database/database.h"
#include "../auth/login.h"

struct AdminDashboardData {
    int tongSinhVien = 0;
    int tongGiangVien = 0;
    int tongHocPhan = 0;
    int tongLopHocPhan = 0;

    std::string maDotDangKy;
    std::string maHocKy;
    int gioiHanTinChi = 0;
};

class AdminDashboard {
private:
    Database& db;

public:
    explicit AdminDashboard(Database& database);

    bool getData(AdminDashboardData& data);

    std::string renderHTML(
        const User& user,
        const AdminDashboardData& data
    );
};

#endif
