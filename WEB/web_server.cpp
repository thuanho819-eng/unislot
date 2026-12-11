
#include "crow.h"
#include <windows.h>
#include <shellapi.h>

#include "../database/database.h"
#include "../auth/login.h"
#include "../student/student_pages.h"
#include "../dashboard/admin_dashboard.h"
#include "../dashboard/admin_accounts.h"
#include "../dashboard/admin_courses.h"
#include "../dashboard/admin_classes.h"
#include "../dashboard/admin_registration_periods.h"

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <mutex>
#include <random>
#include <iomanip>
#include <cctype>
#include <vector>

std::unordered_map<std::string, User> sessions;
std::mutex sessionMutex;

std::string generateSessionId() {
    static std::random_device rd;
    static std::mt19937_64 generator(rd());

    std::lock_guard<std::mutex> lock(sessionMutex);

    std::ostringstream output;
    output << std::hex << generator() << generator();

    return output.str();
}

std::string readFile(const std::string& filePath) {
    std::ifstream file(filePath);

    if (!file.is_open()) {
        return "";
    }

    std::stringstream buffer;
    buffer << file.rdbuf();

    return buffer.str();
}

int hexValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;

    return -1;
}

std::string urlDecode(const std::string& value) {
    std::string result;

    for (size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '+') {
            result += ' ';
        }
        else if (value[i] == '%' && i + 2 < value.size()) {
            int high = hexValue(value[i + 1]);
            int low = hexValue(value[i + 2]);

            if (high >= 0 && low >= 0) {
                result += static_cast<char>(high * 16 + low);
                i += 2;
            }
            else {
                result += value[i];
            }
        }
        else {
            result += value[i];
        }
    }

    return result;
}

std::unordered_map<std::string, std::string>
parseForm(const std::string& body) {
    std::unordered_map<std::string, std::string> result;

    std::stringstream stream(body);
    std::string item;

    while (std::getline(stream, item, '&')) {
        size_t pos = item.find('=');

        if (pos == std::string::npos) {
            continue;
        }

        std::string key = urlDecode(item.substr(0, pos));
        std::string value = urlDecode(item.substr(pos + 1));

        result[key] = value;
    }

    return result;
}

std::string escapeHTML(const std::string& value) {
    std::string result;

    for (char c : value) {
        switch (c) {
            case '&': result += "&amp;"; break;
            case '<': result += "&lt;"; break;
            case '>': result += "&gt;"; break;
            case '"': result += "&quot;"; break;
            case '\'': result += "&#39;"; break;
            default: result += c;
        }
    }

    return result;
}

std::string getSessionId(const crow::request& req) {
    std::string cookie = req.get_header_value("Cookie");

    std::stringstream stream(cookie);
    std::string item;

    while (std::getline(stream, item, ';')) {
        size_t start = item.find_first_not_of(" \t");

        if (start == std::string::npos) {
            continue;
        }

        item = item.substr(start);

        const std::string key = "UNISLOT_SESSION=";

        if (item.compare(0, key.size(), key) == 0) {
            return item.substr(key.size());
        }
    }

    return "";
}

bool getSessionUser(
    const crow::request& req,
    User& user
) {
    std::string sessionId = getSessionId(req);

    if (sessionId.empty()) {
        return false;
    }

    std::lock_guard<std::mutex> lock(sessionMutex);

    auto it = sessions.find(sessionId);

    if (it == sessions.end()) {
        return false;
    }

    user = it->second;

    return user.loggedIn;
}

crow::response loginPage(const std::string& error = "") {
    std::string html = readFile("templates/login.html");

    if (html.empty()) {
        return crow::response(
            500,
            "Khong the mo templates/login.html"
        );
    }

    const std::string placeholder = "{{ERROR_MESSAGE}}";
    size_t pos = html.find(placeholder);

    if (pos != std::string::npos) {
        html.replace(
            pos,
            placeholder.size(),
            escapeHTML(error)
        );
    }

    crow::response res(html);

    res.set_header(
        "Content-Type",
        "text/html; charset=utf-8"
    );

    return res;
}

void goToProjectRoot() {
    char buffer[MAX_PATH] = {};
    GetModuleFileNameA(NULL, buffer, MAX_PATH);

    std::string exeDir(buffer);
    exeDir = exeDir.substr(0, exeDir.find_last_of("\\/"));

    std::string dir = exeDir;

    for (int i = 0; i < 6; i++) {
        std::string loginFile = dir + "\\templates\\login.html";

        if (GetFileAttributesA(loginFile.c_str()) != INVALID_FILE_ATTRIBUTES) {
            SetCurrentDirectoryA(dir.c_str());
            return;
        }

        size_t pos = dir.find_last_of("\\/");
        if (pos == std::string::npos) break;
        dir = dir.substr(0, pos);
    }

    SetCurrentDirectoryA(exeDir.c_str());
}

int main() {
    goToProjectRoot();
    crow::SimpleApp app;

    CROW_ROUTE(app, "/admin/registration-periods")(
        [](const crow::request& req) {
            User user;

            if (!getSessionUser(req, user) ||
                user.maVaiTro != "ADMIN") {
                crow::response res(302);
                res.set_header("Location", "/");
                return res;
            }

            auto params = crow::query_string(req.url);

            std::string keyword = params.get("keyword")
                ? params.get("keyword") : "";

            std::string messageCode = params.get("message")
                ? params.get("message") : "";

            std::string message;

            if (messageCode == "add_success")
                message = "Them dot dang ky thanh cong.";
            else if (messageCode == "add_error")
                message = "Them dot dang ky that bai.";
            else if (messageCode == "update_success")
                message = "Cap nhat dot dang ky thanh cong.";
            else if (messageCode == "update_error")
                message = "Cap nhat dot dang ky that bai.";
            else if (messageCode == "delete_success")
                message = "Xoa dot dang ky thanh cong.";
            else if (messageCode == "delete_error")
                message = "Khong the xoa dot dang ky. Co the da co lop hoc phan tham chieu.";

            Database db;

            if (!db.connect()) {
                return crow::response(
                    500,
                    "Khong ket noi duoc database."
                );
            }

            AdminRegistrationPeriods manager(db);

            std::vector<AdminRegistrationPeriod> periods;
            std::vector<std::pair<std::string, std::string>> semesters;

            if (!manager.getPeriods(keyword, periods) ||
                !manager.getSemesters(semesters)) {
                return crow::response(
                    500,
                    "Khong the tai du lieu dot dang ky."
                );
            }

            std::string html = manager.renderHTML(
                user.tenDangNhap,
                keyword,
                periods,
                semesters,
                message
            );

            crow::response res(html);
            res.set_header(
                "Content-Type",
                "text/html; charset=utf-8"
            );

            return res;
        }
    );

    CROW_ROUTE(app, "/admin/registration-periods/add")
        .methods(crow::HTTPMethod::POST)
    ([](const crow::request& req) {
        User user;

        if (!getSessionUser(req, user) ||
            user.maVaiTro != "ADMIN") {
            crow::response res(302);
            res.set_header("Location", "/");
            return res;
        }

        auto form = parseForm(req.body);

        AdminRegistrationPeriod item;

        item.maDot = form["maDot"];
        item.ngayBatDau = form["ngayBatDau"];
        item.ngayKetThuc = form["ngayKetThuc"];
        item.trangThai = form["trangThai"];
        item.maHocKy = form["maHocKy"];

        try {
            item.tinChiToiDa = std::stoi(form["tinChiToiDa"]);
        }
        catch (...) {
            crow::response res(302);
            res.set_header(
                "Location",
                "/admin/registration-periods?message=add_error"
            );
            return res;
        }

        Database db;

        if (!db.connect()) {
            return crow::response(
                500,
                "Khong ket noi duoc database."
            );
        }

        AdminRegistrationPeriods manager(db);
        bool success = manager.addPeriod(item);

        crow::response res(302);
        res.set_header(
            "Location",
            success
                ? "/admin/registration-periods?message=add_success"
                : "/admin/registration-periods?message=add_error"
        );

        return res;
    });

    CROW_ROUTE(app, "/admin/registration-periods/update")
        .methods(crow::HTTPMethod::POST)
    ([](const crow::request& req) {
        User user;

        if (!getSessionUser(req, user) ||
            user.maVaiTro != "ADMIN") {
            crow::response res(302);
            res.set_header("Location", "/");
            return res;
        }

        auto form = parseForm(req.body);

        AdminRegistrationPeriod item;

        item.maDot = form["maDot"];
        item.ngayBatDau = form["ngayBatDau"];
        item.ngayKetThuc = form["ngayKetThuc"];
        item.trangThai = form["trangThai"];
        item.maHocKy = form["maHocKy"];

        try {
            item.tinChiToiDa = std::stoi(form["tinChiToiDa"]);
        }
        catch (...) {
            crow::response res(302);
            res.set_header(
                "Location",
                "/admin/registration-periods?message=update_error"
            );
            return res;
        }

        Database db;

        if (!db.connect()) {
            return crow::response(
                500,
                "Khong ket noi duoc database."
            );
        }

        AdminRegistrationPeriods manager(db);
        bool success = manager.updatePeriod(item);

        crow::response res(302);
        res.set_header(
            "Location",
            success
                ? "/admin/registration-periods?message=update_success"
                : "/admin/registration-periods?message=update_error"
        );

        return res;
    });

    CROW_ROUTE(app, "/admin/registration-periods/delete")
        .methods(crow::HTTPMethod::POST)
    ([](const crow::request& req) {
        User user;

        if (!getSessionUser(req, user) ||
            user.maVaiTro != "ADMIN") {
            crow::response res(302);
            res.set_header("Location", "/");
            return res;
        }

        auto form = parseForm(req.body);
        std::string maDot = form["maDot"];

        if (maDot.empty()) {
            return crow::response(
                400,
                "Ma dot dang ky khong hop le."
            );
        }

        Database db;

        if (!db.connect()) {
            return crow::response(
                500,
                "Khong ket noi duoc database."
            );
        }

        AdminRegistrationPeriods manager(db);
        bool success = manager.deletePeriod(maDot);

        crow::response res(302);
        res.set_header(
            "Location",
            success
                ? "/admin/registration-periods?message=delete_success"
                : "/admin/registration-periods?message=delete_error"
        );

        return res;
    });

    CROW_ROUTE(app, "/static/style.css")([] {
        std::string css = readFile("static/style.css");

        if (css.empty()) {
            return crow::response(
                404,
                "Khong tim thay static/style.css"
            );
        }

        crow::response res(css);
        res.set_header(
            "Content-Type",
            "text/css; charset=utf-8"
        );

        return res;
    });

    CROW_ROUTE(app, "/")([] {
        return loginPage();
    });

    CROW_ROUTE(app, "/login")
        .methods(crow::HTTPMethod::POST)
    ([](const crow::request& req) {
        auto form = parseForm(req.body);

        std::string username = form["username"];
        std::string password = form["password"];

        if (username.empty() || password.empty()) {
            return loginPage(
                "Vui long nhap day du ten dang nhap va mat khau."
            );
        }

        Database db;

        if (!db.connect()) {
            return loginPage(
                "Khong the ket noi co so du lieu."
            );
        }

        Login login(db);
        User user;

        bool authenticated = login.authenticate(
            username,
            password,
            user
        );

        if (!authenticated) {
            return loginPage(
                "Ten dang nhap hoac mat khau khong dung, hoac tai khoan khong hoat dong."
            );
        }

        if (user.maVaiTro != "SV" &&
            user.maVaiTro != "GV" &&
            user.maVaiTro != "ADMIN") {
            return loginPage(
                "Tai khoan khong co vai tro hop le."
            );
        }

        std::string sessionId = generateSessionId();

        {
            std::lock_guard<std::mutex> lock(sessionMutex);
            sessions[sessionId] = user;
        }

        crow::response res;
        res.code = 302;

        if (user.maVaiTro == "SV") {
            res.set_header("Location", "/dashboard");
        }
        else if (user.maVaiTro == "GV") {
            res.set_header("Location", "/teacher");
        }
        else {
            res.set_header("Location", "/admin");
        }

        res.set_header(
            "Set-Cookie",
            "UNISLOT_SESSION=" + sessionId +
            "; Path=/; HttpOnly; SameSite=Lax"
        );

        return res;
    });


    registerStudentRoutes(app, getSessionUser);

    CROW_ROUTE(app, "/teacher")([](
        const crow::request& req
    ) {
        User user;

        if (!getSessionUser(req, user) ||
            user.maVaiTro != "GV") {
            crow::response res(302);
            res.set_header("Location", "/");
            return res;
        }

        std::string html = readFile("templates/teacher.html");

        if (html.empty()) {
            return crow::response(
                500,
                "Khong the mo templates/teacher.html"
            );
        }

        const std::string placeholder = "{{TEN_GIANG_VIEN}}";
        size_t pos = html.find(placeholder);

        if (pos != std::string::npos) {
            html.replace(
                pos,
                placeholder.length(),
                escapeHTML(user.tenDangNhap)
            );
        }

        crow::response res(html);
        res.set_header(
            "Content-Type",
            "text/html; charset=utf-8"
        );

        return res;
    });

    CROW_ROUTE(app, "/admin")([](
        const crow::request& req
    ) {
        User user;

        if (!getSessionUser(req, user) ||
            user.maVaiTro != "ADMIN") {
            crow::response res(302);
            res.set_header("Location", "/");
            return res;
        }

        Database db;

        if (!db.connect()) {
            return crow::response(
                500,
                "Khong ket noi duoc database."
            );
        }

        AdminDashboard dashboard(db);
        AdminDashboardData data;

        if (!dashboard.getData(data)) {
            return crow::response(
                500,
                "Khong tai duoc du lieu dashboard."
            );
        }

        crow::response res(dashboard.renderHTML(user, data));
        res.set_header(
            "Content-Type",
            "text/html; charset=utf-8"
        );

        return res;
    });

    CROW_ROUTE(app, "/admin/accounts")([](
        const crow::request& req
    ) {
        User user;

        if (!getSessionUser(req, user) ||
            user.maVaiTro != "ADMIN") {
            crow::response res(302);
            res.set_header("Location", "/");
            return res;
        }

        Database db;

        if (!db.connect()) {
            return crow::response(
                500,
                "Khong ket noi duoc database."
            );
        }

        const char* rawKeyword = req.url_params.get("q");
        std::string keyword = rawKeyword ? rawKeyword : "";

        AdminAccounts manager(db);
        std::vector<AdminAccount> accounts;

        if (!manager.getAccounts(keyword, accounts)) {
            return crow::response(
                500,
                "Khong tai duoc danh sach tai khoan."
            );
        }

        std::string html = manager.renderHTML(
            user.tenDangNhap,
            keyword,
            accounts
        );

        crow::response res(html);
        res.set_header(
            "Content-Type",
            "text/html; charset=utf-8"
        );

        return res;
    });

    CROW_ROUTE(app, "/admin/accounts/toggle")
        .methods(crow::HTTPMethod::POST)
    ([](const crow::request& req) {
        User user;

        if (!getSessionUser(req, user) ||
            user.maVaiTro != "ADMIN") {
            crow::response res(302);
            res.set_header("Location", "/");
            return res;
        }

        auto form = parseForm(req.body);

        std::string maTaiKhoan = form["maTaiKhoan"];
        std::string trangThai = form["trangThai"];

        if (maTaiKhoan.empty() ||
            (trangThai != "ACTIVE" &&
             trangThai != "LOCKED")) {
            return crow::response(
                400,
                "Du lieu yeu cau khong hop le."
            );
        }

        Database db;

        if (!db.connect()) {
            return crow::response(
                500,
                "Khong ket noi duoc database."
            );
        }

        AdminAccounts manager(db);

        if (!manager.updateAccountStatus(maTaiKhoan, trangThai)) {
            return crow::response(
                500,
                "Cap nhat trang thai tai khoan that bai."
            );
        }

        crow::response res(302);
        res.set_header("Location", "/admin/accounts");

        return res;
    });

    CROW_ROUTE(app, "/admin/courses")([](
        const crow::request& req
    ) {
        User user;

        if (!getSessionUser(req, user) ||
            user.maVaiTro != "ADMIN") {
            crow::response res(302);
            res.set_header("Location", "/");
            return res;
        }

        Database db;

        if (!db.connect()) {
            return crow::response(
                500,
                "Khong ket noi duoc database."
            );
        }

        std::string keyword =
            req.url_params.get("keyword")
                ? req.url_params.get("keyword")
                : "";

        std::string message;
        const char* error = req.url_params.get("error");

        if (error && std::string(error) == "delete") {
            message =
                "Học phần đang được sử dụng trong lớp học phần "
                "hoặc dữ liệu tiên quyết. Vui lòng kiểm tra "
                "các dữ liệu liên quan trước khi xóa.";
        }

        AdminCourses manager(db);

        std::vector<AdminCourse> courses;
        std::vector<std::pair<std::string, std::string>> departments;

        if (!manager.getCourses(keyword, courses) ||
            !manager.getDepartments(departments)) {
            return crow::response(
                500,
                "Khong lay duoc danh sach hoc phan."
            );
        }

        crow::response res(
            manager.renderHTML(
                user.tenDangNhap,
                keyword,
                courses,
                departments,
                message
            )
        );

        res.set_header(
            "Content-Type",
            "text/html; charset=utf-8"
        );

        return res;
    });

    CROW_ROUTE(app, "/admin/courses/add")
        .methods(crow::HTTPMethod::POST)
    ([](const crow::request& req) {
        User user;

        if (!getSessionUser(req, user) ||
            user.maVaiTro != "ADMIN") {
            crow::response res(302);
            res.set_header("Location", "/");
            return res;
        }

        auto form = parseForm(req.body);

        AdminCourse course;

        course.maHP = form["maHP"];
        course.tenHP = form["tenHP"];
        course.maKhoa = form["maKhoa"];

        try {
            course.soTinChi = std::stoi(form["soTinChi"]);
        }
        catch (...) {
            return crow::response(
                400,
                "So tin chi khong hop le."
            );
        }

        if (course.maHP.empty() ||
            course.tenHP.empty() ||
            course.maKhoa.empty() ||
            course.soTinChi <= 0) {
            return crow::response(
                400,
                "Vui long nhap day du thong tin hoc phan."
            );
        }

        Database db;

        if (!db.connect()) {
            return crow::response(
                500,
                "Khong ket noi duoc database."
            );
        }

        AdminCourses manager(db);

        if (!manager.addCourse(course)) {
            return crow::response(
                409,
                "Them hoc phan that bai. Ma hoc phan co the da ton tai."
            );
        }

        crow::response res(302);
        res.set_header("Location", "/admin/courses");

        return res;
    });

    CROW_ROUTE(app, "/admin/courses/update")
        .methods(crow::HTTPMethod::POST)
    ([](const crow::request& req) {
        User user;

        if (!getSessionUser(req, user) ||
            user.maVaiTro != "ADMIN") {
            crow::response res(302);
            res.set_header("Location", "/");
            return res;
        }

        auto form = parseForm(req.body);

        AdminCourse course;

        course.maHP = form["maHP"];
        course.tenHP = form["tenHP"];
        course.maKhoa = form["maKhoa"];

        try {
            course.soTinChi = std::stoi(form["soTinChi"]);
        }
        catch (...) {
            return crow::response(
                400,
                "So tin chi khong hop le."
            );
        }

        if (course.maHP.empty() ||
            course.tenHP.empty() ||
            course.maKhoa.empty() ||
            course.soTinChi <= 0) {
            return crow::response(
                400,
                "Thong tin hoc phan khong hop le."
            );
        }

        Database db;

        if (!db.connect()) {
            return crow::response(
                500,
                "Khong ket noi duoc database."
            );
        }

        AdminCourses manager(db);

        if (!manager.updateCourse(course)) {
            return crow::response(
                500,
                "Cap nhat hoc phan that bai."
            );
        }

        crow::response res(302);
        res.set_header("Location", "/admin/courses");

        return res;
    });

    CROW_ROUTE(app, "/admin/courses/delete")
        .methods(crow::HTTPMethod::POST)
    ([](const crow::request& req) {
        User user;

        if (!getSessionUser(req, user) ||
            user.maVaiTro != "ADMIN") {
            crow::response res(302);
            res.set_header("Location", "/");
            return res;
        }

        auto form = parseForm(req.body);
        std::string maHP = form["maHP"];

        if (maHP.empty()) {
            return crow::response(
                400,
                "Ma hoc phan khong hop le."
            );
        }

        Database db;

        if (!db.connect()) {
            return crow::response(
                500,
                "Khong ket noi duoc database."
            );
        }

        AdminCourses manager(db);

        if (!manager.deleteCourse(maHP)) {
            crow::response res(302);
            res.set_header(
                "Location",
                "/admin/courses?error=delete"
            );
            return res;
        }

        crow::response res(302);
        res.set_header("Location", "/admin/courses");

        return res;
    });

    CROW_ROUTE(app, "/admin/classes")([](
        const crow::request& req
    ) {
        User user;

        if (!getSessionUser(req, user) ||
            user.maVaiTro != "ADMIN") {
            crow::response res(302);
            res.set_header("Location", "/");
            return res;
        }

        auto params = crow::query_string(req.url);

        std::string keyword = params.get("keyword")
            ? params.get("keyword")
            : "";

        Database db;

        if (!db.connect()) {
            return crow::response(
                500,
                "Khong ket noi duoc database."
            );
        }

        AdminClasses manager(db);

        std::vector<AdminClass> classes;
        std::vector<std::pair<std::string, std::string>> courses;
        std::vector<std::pair<std::string, std::string>> lecturers;
        std::vector<std::pair<std::string, std::string>> periods;

        if (!manager.getClasses(keyword, classes) ||
            !manager.getCourses(courses) ||
            !manager.getLecturers(lecturers) ||
            !manager.getPeriods(periods)) {
            return crow::response(
                500,
                "Khong the tai du lieu lop hoc phan."
            );
        }

        std::string html = manager.renderHTML(
            user.tenDangNhap,
            keyword,
            classes,
            courses,
            lecturers,
            periods
        );

        crow::response res(html);
        res.set_header(
            "Content-Type",
            "text/html; charset=utf-8"
        );

        return res;
    });

    CROW_ROUTE(app, "/admin/classes/add")
        .methods(crow::HTTPMethod::POST)
    ([](const crow::request& req) {
        User user;

        if (!getSessionUser(req, user) ||
            user.maVaiTro != "ADMIN") {
            crow::response res(302);
            res.set_header("Location", "/");
            return res;
        }

        auto form = parseForm(req.body);

        AdminClass item;

        item.maLHP = form["maLHP"];
        item.maHP = form["maHP"];
        item.maGV = form["maGV"];
        item.maDot = form["maDot"];
        item.trangThai = form["trangThai"];

        try {
            item.siSoToiThieu = std::stoi(form["siSoToiThieu"]);
            item.siSoToiDa = std::stoi(form["siSoToiDa"]);
        }
        catch (...) {
            return crow::response(
                400,
                "Si so khong hop le."
            );
        }

        if (item.maLHP.empty() ||
            item.maHP.empty() ||
            item.maGV.empty() ||
            item.maDot.empty() ||
            item.siSoToiThieu < 0 ||
            item.siSoToiDa <= 0 ||
            item.siSoToiThieu > item.siSoToiDa) {
            return crow::response(
                400,
                "Thong tin lop hoc phan khong hop le."
            );
        }

        Database db;

        if (!db.connect()) {
            return crow::response(
                500,
                "Khong ket noi duoc database."
            );
        }

        AdminClasses manager(db);

        if (!manager.addClass(item)) {
            return crow::response(
                500,
                "Them lop hoc phan that bai. Vui long kiem tra ma lop va du lieu lien quan."
            );
        }

        crow::response res(302);
        res.set_header("Location", "/admin/classes");

        return res;
    });

    CROW_ROUTE(app, "/admin/classes/delete")
        .methods(crow::HTTPMethod::POST)
    ([](const crow::request& req) {
        User user;

        if (!getSessionUser(req, user) ||
            user.maVaiTro != "ADMIN") {
            crow::response res(302);
            res.set_header("Location", "/");
            return res;
        }

        auto form = parseForm(req.body);
        std::string maLHP = form["maLHP"];

        if (maLHP.empty()) {
            return crow::response(
                400,
                "Ma lop hoc phan khong hop le."
            );
        }

        Database db;

        if (!db.connect()) {
            return crow::response(
                500,
                "Khong ket noi duoc database."
            );
        }

        AdminClasses manager(db);

        if (!manager.deleteClass(maLHP)) {
            crow::response res(302);
            res.set_header(
                "Location",
                "/admin/classes?error=delete"
            );
            return res;
        }

        crow::response res(302);
        res.set_header("Location", "/admin/classes");

        return res;
    });

    CROW_ROUTE(app, "/logout")([](
        const crow::request& req
    ) {
        std::string sessionId = getSessionId(req);

        if (!sessionId.empty()) {
            std::lock_guard<std::mutex> lock(sessionMutex);
            sessions.erase(sessionId);
        }

        crow::response res(302);
        res.set_header("Location", "/");
        res.set_header(
            "Set-Cookie",
            "UNISLOT_SESSION=; Path=/; HttpOnly; SameSite=Lax; Max-Age=0"
        );

        return res;
    });

    std::cout << "UniSlot Web dang khoi dong...\n";
    std::cout << "Truy cap: http://localhost:18080\n";


    ShellExecuteA(NULL, "open", "http://localhost:18080", NULL, NULL, SW_SHOWNORMAL);

    app.port(18080)
       .multithreaded()
       .run();

    return 0;
}
