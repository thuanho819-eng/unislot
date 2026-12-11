
#ifndef ADMIN_COURSES_H
#define ADMIN_COURSES_H

#include <string>
#include <vector>
#include <utility>
#include "../database/database.h"

struct AdminCourse {
    std::string maHP;
    std::string tenHP;
    int soTinChi;
    std::string maKhoa;
    std::string tenKhoa;
};

class AdminCourses {
private:
    Database& db;

public:
    explicit AdminCourses(Database& database);

    bool getCourses(
        const std::string& keyword,
        std::vector<AdminCourse>& courses
    );

    bool getDepartments(
        std::vector<std::pair<std::string, std::string>>& departments
    );

    bool addCourse(const AdminCourse& course);

    bool updateCourse(const AdminCourse& course);

    bool deleteCourse(const std::string& maHP);

    std::string renderHTML(
    const std::string& adminName,
    const std::string& keyword,
    const std::vector<AdminCourse>& courses,
    const std::vector<std::pair<std::string, std::string>>& departments,
    const std::string& message = ""
);
};

#endif
