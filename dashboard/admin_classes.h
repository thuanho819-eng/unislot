
#ifndef ADMIN_CLASSES_H
#define ADMIN_CLASSES_H

#include <string>
#include <vector>
#include <utility>

#include "../database/database.h"


struct AdminClass {
    std::string maLHP;
    std::string maHP;
    std::string tenHP;

    std::string maGV;
    std::string tenGV;

    std::string maDot;
    std::string ngayBatDau;
    std::string ngayKetThuc;

    int siSoToiThieu = 0;
    int siSoToiDa = 0;
    int siSoHienTai = 0;

    std::string trangThai;
};

class AdminClasses {
private:
    Database& db;

public:
    explicit AdminClasses(Database& database);

    
    bool getClasses(
        const std::string& keyword,
        std::vector<AdminClass>& classes
    );

    
    bool getCourses(
        std::vector<std::pair<std::string, std::string>>& courses
    );

   
    bool getLecturers(
        std::vector<std::pair<std::string, std::string>>& lecturers
    );

   
    bool getPeriods(
        std::vector<std::pair<std::string, std::string>>& periods
    );

    
    bool addClass(const AdminClass& item);

    
    bool updateClass(const AdminClass& item);

    
    bool deleteClass(const std::string& maLHP);

    
    std::string renderHTML(
        const std::string& adminName,
        const std::string& keyword,
        const std::vector<AdminClass>& classes,
        const std::vector<std::pair<std::string, std::string>>& courses,
        const std::vector<std::pair<std::string, std::string>>& lecturers,
        const std::vector<std::pair<std::string, std::string>>& periods,
        const std::string& message = ""
    );
};

#endif
