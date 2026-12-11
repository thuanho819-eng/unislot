
#ifndef ADMIN_REGISTRATION_PERIODS_H
#define ADMIN_REGISTRATION_PERIODS_H

#include <string>
#include <vector>
#include <utility>

#include "../database/database.h"

struct AdminRegistrationPeriod {
    std::string maDot;
    std::string ngayBatDau;
    std::string ngayKetThuc;
    std::string trangThai;
    int tinChiToiDa;
    std::string maHocKy;
    std::string tenHocKy;
    std::string namHoc;
};

class AdminRegistrationPeriods {
private:
    Database& db;

public:
    explicit AdminRegistrationPeriods(Database& database);

    bool getPeriods(
        const std::string& keyword,
        std::vector<AdminRegistrationPeriod>& periods
    );

    bool getSemesters(
        std::vector<
            std::pair<std::string, std::string>
        >& semesters
    );

    bool addPeriod(
        const AdminRegistrationPeriod& period
    );

    bool updatePeriod(
        const AdminRegistrationPeriod& period
    );

    bool deletePeriod(
        const std::string& maDot
    );

    std::string renderHTML(
        const std::string& adminName,
        const std::string& keyword,
        const std::vector<AdminRegistrationPeriod>& periods,
        const std::vector<
            std::pair<std::string, std::string>
        >& semesters,
        const std::string& message = ""
    );
};

#endif
