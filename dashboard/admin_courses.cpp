
#include <iostream>
#include "admin_courses.h"

#include <sql.h>
#include <sqlext.h>
#include <windows.h>

#include <sstream>
#include <iomanip>
#include <algorithm>
#include <vector>
#include <string>

using namespace std;

static string escapeHTML(const string& value) {
    string result;

    for (char c : value) {
        switch (c) {
        case '&': result += "&amp;"; break;
        case '<': result += "&lt;"; break;
        case '>': result += "&gt;"; break;
        case '"': result += "&quot;"; break;
        case '\'': result += "&#39;"; break;
        default: result += c; break;
        }
    }

    return result;
}

static vector<SQLWCHAR> utf8ToSqlWchar(const string& value) {
    if (value.empty()) {
        return vector<SQLWCHAR>(1, 0);
    }

    int length = MultiByteToWideChar(
        CP_UTF8,
        MB_ERR_INVALID_CHARS,
        value.c_str(),
        -1,
        nullptr,
        0
    );

    if (length <= 0) {
        return vector<SQLWCHAR>(1, 0);
    }

    vector<wchar_t> wideBuffer(length);

    MultiByteToWideChar(
        CP_UTF8,
        MB_ERR_INVALID_CHARS,
        value.c_str(),
        -1,
        wideBuffer.data(),
        length
    );

    vector<SQLWCHAR> result(length);

    for (int i = 0; i < length; ++i) {
        result[i] = static_cast<SQLWCHAR>(wideBuffer[i]);
    }

    return result;
}

static string sqlWcharToUtf8(const SQLWCHAR* value) {
    if (value == nullptr || value[0] == 0) {
        return "";
    }

    vector<wchar_t> wideBuffer;

    for (size_t i = 0; value[i] != 0; ++i) {
        wideBuffer.push_back(
            static_cast<wchar_t>(value[i])
        );
    }

    wideBuffer.push_back(L'\0');

    int length = WideCharToMultiByte(
        CP_UTF8,
        0,
        wideBuffer.data(),
        -1,
        nullptr,
        0,
        nullptr,
        nullptr
    );

    if (length <= 1) {
        return "";
    }

    vector<char> utf8Buffer(length);

    WideCharToMultiByte(
        CP_UTF8,
        0,
        wideBuffer.data(),
        -1,
        utf8Buffer.data(),
        length,
        nullptr,
        nullptr
    );

    return string(utf8Buffer.data());
}

static bool validCourse(const AdminCourse& course) {
    return !course.maHP.empty()
        && !course.tenHP.empty()
        && !course.maKhoa.empty()
        && course.soTinChi > 0
        && course.soTinChi <= 10
        && course.maHP.size() <= 20;
}

static bool bindString(
    SQLHSTMT stmt,
    SQLUSMALLINT index,
    const string& value,
    SQLSMALLINT sqlType,
    SQLULEN columnSize,
    SQLLEN& indicator
) {
    indicator = static_cast<SQLLEN>(value.size());

    return SQL_SUCCEEDED(SQLBindParameter(
        stmt,
        index,
        SQL_PARAM_INPUT,
        SQL_C_CHAR,
        sqlType,
        columnSize,
        0,
        (SQLPOINTER)value.c_str(),
        static_cast<SQLLEN>(value.size() + 1),
        &indicator
    ));
}

static bool bindUnicodeString(
    SQLHSTMT stmt,
    SQLUSMALLINT index,
    const string& value,
    SQLULEN columnSize,
    vector<SQLWCHAR>& buffer,
    SQLLEN& indicator
) {
    buffer = utf8ToSqlWchar(value);

    indicator = static_cast<SQLLEN>(
        (buffer.size() - 1) * sizeof(SQLWCHAR)
    );

    return SQL_SUCCEEDED(SQLBindParameter(
        stmt,
        index,
        SQL_PARAM_INPUT,
        SQL_C_WCHAR,
        SQL_WVARCHAR,
        columnSize,
        0,
        buffer.data(),
        static_cast<SQLLEN>(
            buffer.size() * sizeof(SQLWCHAR)
        ),
        &indicator
    ));
}


AdminCourses::AdminCourses(Database& database)
    : db(database) {
}

bool AdminCourses::getCourses(
    const string& keyword,
    vector<AdminCourse>& courses
) {
    courses.clear();

    SQLHDBC connection = db.getConnectionHandle();

    if (connection == SQL_NULL_HDBC) {
        return false;
    }

    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!SQL_SUCCEEDED(SQLAllocHandle(
        SQL_HANDLE_STMT,
        connection,
        &stmt
    ))) {
        return false;
    }

    const char* sql =
        "SELECT "
        "HP.MaHP, "
        "HP.TenHP, "
        "HP.SoTinChi, "
        "HP.MaKhoa, "
        "K.TenKhoa "
        "FROM dbo.HOC_PHAN HP "
        "INNER JOIN dbo.KHOA K "
        "ON HP.MaKhoa = K.MaKhoa "
        "WHERE HP.MaHP LIKE ? "
        "OR HP.TenHP LIKE ? "
        "OR HP.MaKhoa LIKE ? "
        "OR K.TenKhoa LIKE ? "
        "ORDER BY HP.MaHP";

    if (!SQL_SUCCEEDED(SQLPrepareA(
        stmt,
        (SQLCHAR*)sql,
        SQL_NTS
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    string search = "%" + keyword + "%";

    vector<SQLWCHAR> searchBuffer =
        utf8ToSqlWchar(search);

    SQLLEN searchLength = static_cast<SQLLEN>(
        (searchBuffer.size() - 1) * sizeof(SQLWCHAR)
    );

    for (SQLUSMALLINT i = 1; i <= 4; ++i) {
        SQLRETURN result = SQLBindParameter(
            stmt,
            i,
            SQL_PARAM_INPUT,
            SQL_C_WCHAR,
            SQL_WVARCHAR,
            300,
            0,
            searchBuffer.data(),
            static_cast<SQLLEN>(
                searchBuffer.size() * sizeof(SQLWCHAR)
            ),
            &searchLength
        );

        if (!SQL_SUCCEEDED(result)) {
            SQLFreeHandle(SQL_HANDLE_STMT, stmt);
            return false;
        }
    }

    if (!SQL_SUCCEEDED(SQLExecute(stmt))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    while (true) {
        SQLRETURN ret = SQLFetch(stmt);

        if (ret == SQL_NO_DATA) {
            break;
        }

        if (!SQL_SUCCEEDED(ret)) {
            SQLFreeHandle(SQL_HANDLE_STMT, stmt);
            return false;
        }

        char maHP[25] = {};
        char maKhoa[20] = {};

        SQLWCHAR tenHP[400] = {};
        SQLWCHAR tenKhoa[300] = {};

        SQLINTEGER soTinChi = 0;

        SQLLEN indicators[5] = {};

        SQLGetData(
            stmt, 1, SQL_C_CHAR,
            maHP, sizeof(maHP), &indicators[0]
        );

        SQLGetData(
            stmt, 2, SQL_C_WCHAR,
            tenHP, sizeof(tenHP), &indicators[1]
        );

        SQLGetData(
            stmt, 3, SQL_C_SLONG,
            &soTinChi, sizeof(soTinChi), &indicators[2]
        );

        SQLGetData(
            stmt, 4, SQL_C_CHAR,
            maKhoa, sizeof(maKhoa), &indicators[3]
        );

        SQLGetData(
            stmt, 5, SQL_C_WCHAR,
            tenKhoa, sizeof(tenKhoa), &indicators[4]
        );

        AdminCourse course;

        course.maHP = maHP;
        course.tenHP = sqlWcharToUtf8(tenHP);
        course.soTinChi = soTinChi;
        course.maKhoa = maKhoa;
        course.tenKhoa = sqlWcharToUtf8(tenKhoa);

        courses.push_back(course);
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    cerr << "[ADMIN COURSES] So hoc phan lay duoc: "
         << courses.size() << endl;

    return true;
}


bool AdminCourses::getDepartments(
    vector<pair<string, string>>& departments
) {
    departments.clear();

    SQLHDBC connection = db.getConnectionHandle();

    if (connection == SQL_NULL_HDBC) {
        return false;
    }

    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!SQL_SUCCEEDED(SQLAllocHandle(
        SQL_HANDLE_STMT,
        connection,
        &stmt
    ))) {
        return false;
    }

    const char* sql =
        "SELECT MaKhoa, TenKhoa "
        "FROM dbo.KHOA "
        "ORDER BY MaKhoa";

    if (!SQL_SUCCEEDED(SQLExecDirectA(
        stmt,
        (SQLCHAR*)sql,
        SQL_NTS
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    while (true) {
        SQLRETURN ret = SQLFetch(stmt);

        if (ret == SQL_NO_DATA) {
            break;
        }

        if (!SQL_SUCCEEDED(ret)) {
            SQLFreeHandle(SQL_HANDLE_STMT, stmt);
            return false;
        }

        char maKhoa[20] = {};
        SQLWCHAR tenKhoa[300] = {};

        SQLLEN len1 = 0;
        SQLLEN len2 = 0;

        SQLGetData(
            stmt, 1, SQL_C_CHAR,
            maKhoa, sizeof(maKhoa), &len1
        );

        SQLGetData(
            stmt, 2, SQL_C_WCHAR,
            tenKhoa, sizeof(tenKhoa), &len2
        );

        departments.push_back({
            maKhoa,
            sqlWcharToUtf8(tenKhoa)
        });
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    return true;
}


bool AdminCourses::addCourse(const AdminCourse& course) {
    if (!validCourse(course)) {
        return false;
    }

    SQLHDBC connection = db.getConnectionHandle();

    if (connection == SQL_NULL_HDBC) {
        return false;
    }

    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!SQL_SUCCEEDED(SQLAllocHandle(
        SQL_HANDLE_STMT,
        connection,
        &stmt
    ))) {
        return false;
    }

    const char* sql =
        "INSERT INTO dbo.HOC_PHAN "
        "(MaHP, TenHP, SoTinChi, MaKhoa) "
        "VALUES (?, ?, ?, ?)";

    if (!SQL_SUCCEEDED(SQLPrepareA(
        stmt,
        (SQLCHAR*)sql,
        SQL_NTS
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    SQLINTEGER credits = course.soTinChi;
    SQLLEN creditsLength = 0;

    SQLLEN maHPLength = 0;
    SQLLEN maKhoaLength = 0;
    SQLLEN tenHPLength = 0;

    vector<SQLWCHAR> tenHPBuffer;

    bool bound =
        bindString(
            stmt, 1, course.maHP,
            SQL_VARCHAR, 20, maHPLength
        )
        &&
        bindUnicodeString(
            stmt, 2, course.tenHP,
            150, tenHPBuffer, tenHPLength
        )
        &&
        SQL_SUCCEEDED(SQLBindParameter(
            stmt,
            3,
            SQL_PARAM_INPUT,
            SQL_C_SLONG,
            SQL_INTEGER,
            10,
            0,
            &credits,
            sizeof(credits),
            &creditsLength
        ))
        &&
        bindString(
            stmt, 4, course.maKhoa,
            SQL_VARCHAR, 10, maKhoaLength
        );

    if (!bound) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    bool success = SQL_SUCCEEDED(SQLExecute(stmt));

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    return success;
}


bool AdminCourses::updateCourse(const AdminCourse& course) {
    if (!validCourse(course)) {
        return false;
    }

    SQLHDBC connection = db.getConnectionHandle();

    if (connection == SQL_NULL_HDBC) {
        return false;
    }

    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!SQL_SUCCEEDED(SQLAllocHandle(
        SQL_HANDLE_STMT,
        connection,
        &stmt
    ))) {
        return false;
    }

    const char* sql =
        "UPDATE dbo.HOC_PHAN "
        "SET TenHP = ?, SoTinChi = ?, MaKhoa = ? "
        "WHERE MaHP = ?";

    if (!SQL_SUCCEEDED(SQLPrepareA(
        stmt,
        (SQLCHAR*)sql,
        SQL_NTS
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    SQLINTEGER credits = course.soTinChi;
    SQLLEN creditsLength = 0;

    SQLLEN tenHPLength = 0;
    SQLLEN maKhoaLength = 0;
    SQLLEN maHPLength = 0;

    vector<SQLWCHAR> tenHPBuffer;

    bool bound =
        bindUnicodeString(
            stmt, 1, course.tenHP,
            150, tenHPBuffer, tenHPLength
        )
        &&
        SQL_SUCCEEDED(SQLBindParameter(
            stmt,
            2,
            SQL_PARAM_INPUT,
            SQL_C_SLONG,
            SQL_INTEGER,
            10,
            0,
            &credits,
            sizeof(credits),
            &creditsLength
        ))
        &&
        bindString(
            stmt, 3, course.maKhoa,
            SQL_VARCHAR, 10, maKhoaLength
        )
        &&
        bindString(
            stmt, 4, course.maHP,
            SQL_VARCHAR, 20, maHPLength
        );

    if (!bound) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    bool success = SQL_SUCCEEDED(SQLExecute(stmt));

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    return success;
}


bool AdminCourses::deleteCourse(const string& maHP) {
    if (maHP.empty() || maHP.size() > 20) {
        return false;
    }

    SQLHDBC connection = db.getConnectionHandle();

    if (connection == SQL_NULL_HDBC) {
        return false;
    }

    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!SQL_SUCCEEDED(SQLAllocHandle(
        SQL_HANDLE_STMT,
        connection,
        &stmt
    ))) {
        return false;
    }

    const char* sql =
        "DELETE FROM dbo.HOC_PHAN "
        "WHERE MaHP = ? "
        "AND NOT EXISTS ("
        "    SELECT 1 "
        "    FROM dbo.LOP_HOC_PHAN "
        "    WHERE dbo.LOP_HOC_PHAN.MaHP = dbo.HOC_PHAN.MaHP"
        ") "
        "AND NOT EXISTS ("
        "    SELECT 1 "
        "    FROM dbo.TIEN_QUYET "
        "    WHERE dbo.TIEN_QUYET.MaHP = dbo.HOC_PHAN.MaHP "
        "       OR dbo.TIEN_QUYET.MaHPTienQuyet = dbo.HOC_PHAN.MaHP"
        ")";

    if (!SQL_SUCCEEDED(SQLPrepareA(
        stmt,
        (SQLCHAR*)sql,
        SQL_NTS
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    SQLLEN maHPLength = 0;

    if (!bindString(
        stmt, 1, maHP,
        SQL_VARCHAR, 20, maHPLength
    )) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    bool success = SQL_SUCCEEDED(SQLExecute(stmt));

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    return success;
}


string AdminCourses::renderHTML(
    const string& adminName,
    const string& keyword,
    const vector<AdminCourse>& courses,
    const vector<pair<string, string>>& departments,
    const string& message
) {
    ostringstream html;

    html << R"HTML(
<!DOCTYPE html>
<html lang="vi">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>UniSlot - Quản lý học phần</title>

<style>
* {
    box-sizing: border-box;
    margin: 0;
    padding: 0;
    font-family: Arial, sans-serif;
}

body {
    background: #f4f6fb;
    color: #243047;
}

.sidebar {
    position: fixed;
    width: 245px;
    height: 100vh;
    background: #172554;
    color: white;
    padding: 28px 18px;
}

.logo {
    font-size: 25px;
    font-weight: bold;
    margin: 0 12px 40px;
}

.menu-title {
    color: #a5b4fc;
    font-size: 12px;
    margin: 20px 12px 12px;
}

.menu a {
    display: block;
    color: #dbeafe;
    text-decoration: none;
    padding: 13px 14px;
    border-radius: 8px;
    margin-bottom: 7px;
}

.menu a.active,
.menu a:hover {
    background: #334b85;
    color: white;
}

.logout {
    display: block;
    margin-top: 35px;
    color: #fecaca;
    text-decoration: none;
}

.main {
    margin-left: 245px;
    padding: 30px 36px;
}

.topbar {
    display: flex;
    justify-content: space-between;
    align-items: center;
    margin-bottom: 30px;
}

.user-info {
    background: white;
    padding: 12px 18px;
    border-radius: 10px;
}

.panel {
    background: white;
    padding: 25px;
    border-radius: 13px;
    box-shadow: 0 3px 12px #00000008;
    margin-bottom: 22px;
}

.panel h2 {
    margin-bottom: 8px;
}

.description {
    color: #64748b;
    margin-bottom: 22px;
}

.message {
    padding: 13px 16px;
    border-radius: 8px;
    background: #eff6ff;
    color: #1d4ed8;
    margin-bottom: 18px;
}

.search-form {
    display: flex;
    gap: 10px;
    margin-bottom: 22px;
}

.search-form input {
    flex: 1;
    min-width: 0;
    padding: 12px 14px;
    border: 1px solid #dbe2ee;
    border-radius: 8px;
    font-size: 14px;
}

button, .reset-btn {
    padding: 11px 16px;
    border: none;
    border-radius: 8px;
    cursor: pointer;
    text-decoration: none;
    font-size: 14px;
}

.primary-btn {
    background: #1d4ed8;
    color: white;
}

.reset-btn {
    background: #e2e8f0;
    color: #334155;
}

.table-wrap {
    overflow-x: auto;
}

table {
    width: 100%;
    border-collapse: collapse;
    min-width: 700px;
}

th, td {
    padding: 15px 12px;
    text-align: left;
    border-bottom: 1px solid #edf0f5;
    font-size: 14px;
}

th {
    background: #f8fafc;
    color: #475569;
}

.code {
    color: #1d4ed8;
    font-weight: bold;
}

.action-form {
    display: flex;
    gap: 6px;
    flex-wrap: wrap;
}

.edit-btn {
    background: #dbeafe;
    color: #1d4ed8;
}

.delete-btn {
    background: #fee2e2;
    color: #b91c1c;
}

.form-grid {
    display: grid;
    grid-template-columns: repeat(2, minmax(0, 1fr));
    gap: 16px;
}

.field {
    display: flex;
    flex-direction: column;
    gap: 7px;
}

.field label {
    font-size: 14px;
    font-weight: 600;
    color: #475569;
}

.field input, .field select {
    width: 100%;
    padding: 12px;
    border: 1px solid #dbe2ee;
    border-radius: 8px;
    font-size: 14px;
    background: white;
}

.form-actions {
    margin-top: 18px;
    display: flex;
    gap: 10px;
}

.empty {
    text-align: center;
    color: #64748b;
    padding: 30px;
}

@media(max-width: 700px) {
    .sidebar {
        position: static;
        width: 100%;
        height: auto;
    }

    .main {
        margin-left: 0;
        padding: 20px;
    }

    .topbar {
        align-items: flex-start;
        flex-direction: column;
        gap: 15px;
    }

    .form-grid {
        grid-template-columns: 1fr;
    }
}
</style>
</head>

<body>

<aside class="sidebar">
    <div class="logo">UniSlot</div>
    <div class="menu-title">Quản trị hệ thống</div>

    <nav class="menu">
        <a href="/admin">Tổng quan</a>
        <a href="/admin/accounts">Quản lý tài khoản</a>
        <a class="active" href="/admin/courses">Quản lý học phần</a>
        <a href="/admin/classes">Quản lý lớp học phần</a>
        <a href="/admin/registration-periods">Đợt đăng ký</a>
    </nav>

    <a class="logout" href="/logout">Đăng xuất</a>
</aside>

<main class="main">

<header class="topbar">
    <h1>Quản lý học phần</h1>
    <div class="user-info">Quản trị viên: )HTML";

    html << escapeHTML(adminName);

    html << R"HTML(</div>
</header>
)HTML";

    if (!message.empty()) {
        html << "<div class='message'>"
             << escapeHTML(message)
             << "</div>";
    }

    html << R"HTML(
<section class="panel">
    <h2>Thêm học phần</h2>
    <p class="description">
        Nhập thông tin học phần mới vào hệ thống.
    </p>

    <form method="POST" action="/admin/courses/add">
        <div class="form-grid">
            <div class="field">
                <label>Mã học phần</label>
                <input name="maHP" maxlength="20"
                    placeholder="Ví dụ: IT207" required>
            </div>

            <div class="field">
                <label>Tên học phần</label>
                <input name="tenHP" maxlength="150"
                    placeholder="Nhập tên học phần" required>
            </div>

            <div class="field">
                <label>Số tín chỉ</label>
                <input type="number" name="soTinChi"
                    min="1" max="10" required>
            </div>

            <div class="field">
                <label>Khoa</label>
                <select name="maKhoa" required>
                    <option value="">-- Chọn khoa --</option>
)HTML";

    for (const auto& department : departments) {
        html << "<option value='"
             << escapeHTML(department.first)
             << "'>"
             << escapeHTML(department.second)
             << " (" << escapeHTML(department.first) << ")"
             << "</option>";
    }

    html << R"HTML(
                </select>
            </div>
        </div>

        <div class="form-actions">
            <button class="primary-btn" type="submit">
                Thêm học phần
            </button>
        </div>
    </form>
</section>

<section class="panel">
    <h2>Danh sách học phần</h2>
    <p class="description">
        Tra cứu, chỉnh sửa và xóa thông tin học phần.
    </p>

    <form class="search-form" method="GET"
        action="/admin/courses">

        <input type="text" name="keyword"
            placeholder="Nhập mã, tên học phần hoặc khoa..."
            value=")HTML";

    html << escapeHTML(keyword);

    html << R"HTML(">

        <button class="primary-btn" type="submit">
            Tìm kiếm
        </button>

        <a class="reset-btn" href="/admin/courses">
            Làm mới
        </a>
    </form>

    <div class="table-wrap">
    <table>
        <thead>
            <tr>
                <th>Mã học phần</th>
                <th>Tên học phần</th>
                <th>Tín chỉ</th>
                <th>Mã khoa</th>
                <th>Tên khoa</th>
                <th>Thao tác</th>
            </tr>
        </thead>
        <tbody>
)HTML";

    if (courses.empty()) {
        html << R"HTML(
            <tr>
                <td colspan="6" class="empty">
                    Không tìm thấy học phần phù hợp.
                </td>
            </tr>
)HTML";
    } else {
        for (const auto& course : courses) {
            html << "<tr>";

            html << "<td class='code'>"
                 << escapeHTML(course.maHP)
                 << "</td>";

            html << "<td>"
                 << escapeHTML(course.tenHP)
                 << "</td>";

            html << "<td>"
                 << course.soTinChi
                 << "</td>";

            html << "<td>"
                 << escapeHTML(course.maKhoa)
                 << "</td>";

            html << "<td>"
                 << escapeHTML(course.tenKhoa)
                 << "</td>";

            html << "<td><div class='action-form'>";

            html << "<button type='button' class='edit-btn' "
                 << "onclick=\"document.getElementById('edit-"
                 << escapeHTML(course.maHP)
                 << "').style.display='block'\">Sửa</button>";

            html << "<form method='POST' "
                 << "action='/admin/courses/delete' "
                 << "onsubmit=\"return confirm('Bạn có chắc muốn xóa học phần này?')\">";

            html << "<input type='hidden' name='maHP' value='"
                 << escapeHTML(course.maHP)
                 << "'>";

            html << "<button class='delete-btn' type='submit'>Xóa</button>";
            html << "</form>";

            html << "</div></td>";
            html << "</tr>";

            // FORM SUA HOC PHAN
            html << "<tr id='edit-"
                 << escapeHTML(course.maHP)
                 << "' style='display:none'>";

            html << "<td colspan='6'>";

            html << "<form method='POST' "
                 << "action='/admin/courses/update'>";

            html << "<input type='hidden' name='maHP' value='"
                 << escapeHTML(course.maHP)
                 << "'>";

            html << "<div class='form-grid'>";

            html << "<div class='field'><label>Tên học phần</label>"
                 << "<input name='tenHP' maxlength='150' required value='"
                 << escapeHTML(course.tenHP)
                 << "'></div>";

            html << "<div class='field'><label>Số tín chỉ</label>"
                 << "<input type='number' name='soTinChi' min='1' max='10' required value='"
                 << course.soTinChi
                 << "'></div>";

            html << "<div class='field'><label>Khoa</label>"
                 << "<select name='maKhoa' required>";

            for (const auto& department : departments) {
                html << "<option value='"
                     << escapeHTML(department.first)
                     << "'"
                     << (department.first == course.maKhoa
                         ? " selected" : "")
                     << ">"
                     << escapeHTML(department.second)
                     << " (" << escapeHTML(department.first) << ")"
                     << "</option>";
            }

            html << "</select></div></div>";

            html << "<div class='form-actions'>"
                 << "<button class='primary-btn' type='submit'>Lưu thay đổi</button>"
                 << "<button class='reset-btn' type='button' "
                 << "onclick=\"this.closest('tr').style.display='none'\">Hủy</button>"
                 << "</div>";

            html << "</form></td></tr>";
        }
    }

    html << R"HTML(
        </tbody>
    </table>
    </div>
</section>

</main>
</body>
</html>
)HTML";

    return html.str();
}
