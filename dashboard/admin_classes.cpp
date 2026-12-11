
#include "admin_classes.h"

#include <windows.h>
#include <sql.h>
#include <sqlext.h>

#include <string>
#include <vector>
#include <sstream>
#include <memory>

using namespace std;

static wstring toWide(const string& value) {
    if (value.empty()) return L"";

    int size = MultiByteToWideChar(
        CP_UTF8, 0, value.c_str(), -1, nullptr, 0
    );

    if (size <= 0) return L"";

    wstring result(size, L'\0');

    MultiByteToWideChar(
        CP_UTF8, 0, value.c_str(), -1,
        &result[0], size
    );

    result.resize(size - 1);
    return result;
}

static string toUtf8(const SQLWCHAR* value) {
    if (!value) return "";

    const wchar_t* wide =
        reinterpret_cast<const wchar_t*>(value);

    int size = WideCharToMultiByte(
        CP_UTF8, 0, wide, -1,
        nullptr, 0, nullptr, nullptr
    );

    if (size <= 0) return "";

    string result(size, '\0');

    WideCharToMultiByte(
        CP_UTF8, 0, wide, -1,
        &result[0], size, nullptr, nullptr
    );

    result.resize(size - 1);
    return result;
}

static string escapeClassHTML(const string& value) {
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

static string getColumnText(
    SQLHSTMT stmt,
    SQLUSMALLINT column,
    bool unicode = false
) {
    SQLLEN indicator = 0;

    if (unicode) {
        SQLWCHAR buffer[1024] = {};

        SQLRETURN ret = SQLGetData(
            stmt,
            column,
            SQL_C_WCHAR,
            buffer,
            sizeof(buffer),
            &indicator
        );

        if (!SQL_SUCCEEDED(ret) ||
            indicator == SQL_NULL_DATA) {
            return "";
        }

        return toUtf8(buffer);
    }

    char buffer[1024] = {};

    SQLRETURN ret = SQLGetData(
        stmt,
        column,
        SQL_C_CHAR,
        buffer,
        sizeof(buffer),
        &indicator
    );

    if (!SQL_SUCCEEDED(ret) ||
        indicator == SQL_NULL_DATA) {
        return "";
    }

    return string(buffer);
}

static bool getColumnInt(
    SQLHSTMT stmt,
    SQLUSMALLINT column,
    int& value
) {
    SQLLEN indicator = 0;

    SQLRETURN ret = SQLGetData(
        stmt,
        column,
        SQL_C_SLONG,
        &value,
        sizeof(value),
        &indicator
    );

    return SQL_SUCCEEDED(ret) &&
           indicator != SQL_NULL_DATA;
}

static bool bindText(
    SQLHSTMT stmt,
    SQLUSMALLINT index,
    const string& value
) {
    SQLLEN indicator = SQL_NTS;

    return SQL_SUCCEEDED(SQLBindParameter(
        stmt,
        index,
        SQL_PARAM_INPUT,
        SQL_C_CHAR,
        SQL_VARCHAR,
        500,
        0,
        (SQLPOINTER)value.c_str(),
        static_cast<SQLLEN>(value.size() + 1),
        &indicator
    ));
}

static bool bindWideText(
    SQLHSTMT stmt,
    SQLUSMALLINT index,
    const string& value,
    vector<unique_ptr<wstring>>& storage
) {
    auto wide = make_unique<wstring>(toWide(value));

    SQLLEN indicator = SQL_NTS;

    SQLPOINTER pointer =
        wide->empty()
        ? nullptr
        : static_cast<SQLPOINTER>(&(*wide)[0]);

    SQLLEN bufferLength =
        static_cast<SQLLEN>(
            (wide->size() + 1) * sizeof(wchar_t)
        );

    SQLRETURN ret = SQLBindParameter(
        stmt,
        index,
        SQL_PARAM_INPUT,
        SQL_C_WCHAR,
        SQL_WVARCHAR,
        500,
        0,
        pointer,
        bufferLength,
        &indicator
    );

    if (!SQL_SUCCEEDED(ret)) return false;

    storage.push_back(move(wide));
    return true;
}

static bool bindInt(
    SQLHSTMT stmt,
    SQLUSMALLINT index,
    int& value
) {
    return SQL_SUCCEEDED(SQLBindParameter(
        stmt,
        index,
        SQL_PARAM_INPUT,
        SQL_C_SLONG,
        SQL_INTEGER,
        0,
        0,
        &value,
        sizeof(value),
        nullptr
    ));
}

static bool prepareStatement(
    SQLHDBC connection,
    SQLHSTMT& stmt,
    const char* sql
) {
    if (!SQL_SUCCEEDED(SQLAllocHandle(
        SQL_HANDLE_STMT,
        connection,
        &stmt
    ))) {
        return false;
    }

    if (!SQL_SUCCEEDED(SQLPrepareA(
        stmt,
        (SQLCHAR*)sql,
        SQL_NTS
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        stmt = SQL_NULL_HSTMT;
        return false;
    }

    return true;
}

AdminClasses::AdminClasses(Database& database)
    : db(database) {
}

bool AdminClasses::getClasses(
    const string& keyword,
    vector<AdminClass>& classes
) {
    classes.clear();

    SQLHSTMT stmt = SQL_NULL_HSTMT;

    const char* sql = R"(
        SELECT
            L.MaLHP,
            L.MaHP,
            H.TenHP,
            L.MaGV,
            G.HoTen,
            L.MaDot,
            CONVERT(varchar(10), D.NgayBatDau, 23),
            CONVERT(varchar(10), D.NgayKetThuc, 23),
            L.SiSoToiThieu,
            L.SiSoToiDa,
            L.SiSoHienTai,
            L.TrangThai
        FROM LOP_HOC_PHAN L
        INNER JOIN HOC_PHAN H
            ON L.MaHP = H.MaHP
        INNER JOIN GIANG_VIEN G
            ON L.MaGV = G.MaGV
        INNER JOIN DOT_DANG_KY D
            ON L.MaDot = D.MaDot
        WHERE
            L.MaLHP LIKE ?
            OR L.MaHP LIKE ?
            OR H.TenHP LIKE ?
            OR G.HoTen LIKE ?
            OR L.MaDot LIKE ?
        ORDER BY L.MaLHP
    )";

    if (!prepareStatement(
        db.getConnectionHandle(),
        stmt,
        sql
    )) {
        return false;
    }

    string search = "%" + keyword + "%";

    SQLLEN indicators[5] = {
        SQL_NTS,
        SQL_NTS,
        SQL_NTS,
        SQL_NTS,
        SQL_NTS
    };

    bool ok = true;

    for (SQLUSMALLINT i = 1; i <= 5; ++i) {
        SQLRETURN ret = SQLBindParameter(
            stmt,
            i,
            SQL_PARAM_INPUT,
            SQL_C_CHAR,
            SQL_VARCHAR,
            500,
            0,
            (SQLPOINTER)search.c_str(),
            static_cast<SQLLEN>(search.size() + 1),
            &indicators[i - 1]
        );

        if (!SQL_SUCCEEDED(ret)) {
            ok = false;
            break;
        }
    }

    if (ok) {
        SQLRETURN ret = SQLExecute(stmt);
        ok = SQL_SUCCEEDED(ret);
    }

    if (!ok) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    SQLRETURN fetchResult;

    while ((fetchResult = SQLFetch(stmt)) != SQL_NO_DATA) {

        if (!SQL_SUCCEEDED(fetchResult)) {
            SQLFreeHandle(SQL_HANDLE_STMT, stmt);
            classes.clear();
            return false;
        }

        AdminClass item;

        item.maLHP = getColumnText(stmt, 1);
        item.maHP = getColumnText(stmt, 2);
        item.tenHP = getColumnText(stmt, 3, true);

        item.maGV = getColumnText(stmt, 4);
        item.tenGV = getColumnText(stmt, 5, true);

        item.maDot = getColumnText(stmt, 6);
        item.ngayBatDau = getColumnText(stmt, 7);
        item.ngayKetThuc = getColumnText(stmt, 8);

        getColumnInt(stmt, 9, item.siSoToiThieu);
        getColumnInt(stmt, 10, item.siSoToiDa);
        getColumnInt(stmt, 11, item.siSoHienTai);

        item.trangThai = getColumnText(stmt, 12, true);

        classes.push_back(item);
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    return true;
}

bool AdminClasses::getCourses(
    vector<pair<string, string>>& courses
) {
    courses.clear();

    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!SQL_SUCCEEDED(SQLAllocHandle(
        SQL_HANDLE_STMT,
        db.getConnectionHandle(),
        &stmt
    ))) {
        return false;
    }

    const char* sql =
        "SELECT MaHP, TenHP FROM HOC_PHAN ORDER BY MaHP";

    if (!SQL_SUCCEEDED(SQLExecDirectA(
        stmt,
        (SQLCHAR*)sql,
        SQL_NTS
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    while (SQLFetch(stmt) == SQL_SUCCESS) {
        string maHP = getColumnText(stmt, 1);
        string tenHP = getColumnText(stmt, 2, true);

        courses.push_back({ maHP, tenHP });
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return true;
}

bool AdminClasses::getLecturers(
    vector<pair<string, string>>& lecturers
) {
    lecturers.clear();

    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!SQL_SUCCEEDED(SQLAllocHandle(
        SQL_HANDLE_STMT,
        db.getConnectionHandle(),
        &stmt
    ))) {
        return false;
    }

    const char* sql =
        "SELECT MaGV, HoTen FROM GIANG_VIEN ORDER BY MaGV";

    if (!SQL_SUCCEEDED(SQLExecDirectA(
        stmt,
        (SQLCHAR*)sql,
        SQL_NTS
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    while (SQLFetch(stmt) == SQL_SUCCESS) {
        string maGV = getColumnText(stmt, 1);
        string hoTen = getColumnText(stmt, 2, true);

        lecturers.push_back({ maGV, hoTen });
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return true;
}

bool AdminClasses::getPeriods(
    vector<pair<string, string>>& periods
) {
    periods.clear();

    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!SQL_SUCCEEDED(SQLAllocHandle(
        SQL_HANDLE_STMT,
        db.getConnectionHandle(),
        &stmt
    ))) {
        return false;
    }

    const char* sql = R"(
        SELECT
            MaDot,
            CONVERT(varchar(10), NgayBatDau, 23),
            CONVERT(varchar(10), NgayKetThuc, 23),
            TrangThai
        FROM DOT_DANG_KY
        ORDER BY NgayBatDau DESC
    )";

    if (!SQL_SUCCEEDED(SQLExecDirectA(
        stmt,
        (SQLCHAR*)sql,
        SQL_NTS
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    while (SQLFetch(stmt) == SQL_SUCCESS) {
        string maDot = getColumnText(stmt, 1);
        string batDau = getColumnText(stmt, 2);
        string ketThuc = getColumnText(stmt, 3);
        string trangThai = getColumnText(stmt, 4, true);

        string label =
            maDot + " (" + batDau + " - " +
            ketThuc + ") - " + trangThai;

        periods.push_back({ maDot, label });
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return true;
}

bool AdminClasses::addClass(const AdminClass& item) {
    if (item.maLHP.empty() ||
        item.maHP.empty() ||
        item.maGV.empty() ||
        item.maDot.empty() ||
        item.siSoToiThieu < 0 ||
        item.siSoToiDa <= 0 ||
        item.siSoToiThieu > item.siSoToiDa) {
        return false;
    }

    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!prepareStatement(
        db.getConnectionHandle(),
        stmt,
        R"(
            INSERT INTO LOP_HOC_PHAN
            (
                MaLHP,
                SiSoToiDa,
                SiSoToiThieu,
                SiSoHienTai,
                TrangThai,
                MaHP,
                MaGV,
                MaDot
            )
            VALUES (?, ?, ?, 0, ?, ?, ?, ?)
        )"
    )) {
        return false;
    }

    int max = item.siSoToiDa;
    int min = item.siSoToiThieu;

    vector<unique_ptr<wstring>> wideStorage;

    bool ok =
        bindText(stmt, 1, item.maLHP) &&
        bindInt(stmt, 2, max) &&
        bindInt(stmt, 3, min) &&
        bindWideText(stmt, 4, item.trangThai, wideStorage) &&
        bindText(stmt, 5, item.maHP) &&
        bindText(stmt, 6, item.maGV) &&
        bindText(stmt, 7, item.maDot);

    if (ok) {
        ok = SQL_SUCCEEDED(SQLExecute(stmt));
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return ok;
}

bool AdminClasses::updateClass(const AdminClass& item) {
    if (item.maLHP.empty() ||
        item.maHP.empty() ||
        item.maGV.empty() ||
        item.maDot.empty() ||
        item.siSoToiThieu < 0 ||
        item.siSoToiDa <= 0 ||
        item.siSoToiThieu > item.siSoToiDa) {
        return false;
    }

    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!prepareStatement(
        db.getConnectionHandle(),
        stmt,
        R"(
            UPDATE LOP_HOC_PHAN
            SET
                SiSoToiDa = ?,
                SiSoToiThieu = ?,
                TrangThai = ?,
                MaHP = ?,
                MaGV = ?,
                MaDot = ?
            WHERE MaLHP = ?
              AND SiSoHienTai <= ?
        )"
    )) {
        return false;
    }

    int max = item.siSoToiDa;
    int min = item.siSoToiThieu;
    int currentMax = item.siSoToiDa;

    vector<unique_ptr<wstring>> wideStorage;

    bool ok =
        bindInt(stmt, 1, max) &&
        bindInt(stmt, 2, min) &&
        bindWideText(stmt, 3, item.trangThai, wideStorage) &&
        bindText(stmt, 4, item.maHP) &&
        bindText(stmt, 5, item.maGV) &&
        bindText(stmt, 6, item.maDot) &&
        bindText(stmt, 7, item.maLHP) &&
        bindInt(stmt, 8, currentMax);

    if (ok) {
        ok = SQL_SUCCEEDED(SQLExecute(stmt));
    }

    SQLLEN affectedRows = 0;

    if (ok) {
        SQLRowCount(stmt, &affectedRows);
        ok = affectedRows > 0;
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return ok;
}

bool AdminClasses::deleteClass(const string& maLHP) {
    if (maLHP.empty()) return false;

    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!prepareStatement(
        db.getConnectionHandle(),
        stmt,
        "DELETE FROM LOP_HOC_PHAN WHERE MaLHP = ?"
    )) {
        return false;
    }

    bool ok = bindText(stmt, 1, maLHP);

    if (ok) {
        ok = SQL_SUCCEEDED(SQLExecute(stmt));
    }

    SQLLEN affectedRows = 0;

    if (ok) {
        SQLRowCount(stmt, &affectedRows);
        ok = affectedRows > 0;
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return ok;
}

string AdminClasses::renderHTML(
    const string& adminName,
    const string& keyword,
    const vector<AdminClass>& classes,
    const vector<pair<string, string>>& courses,
    const vector<pair<string, string>>& lecturers,
    const vector<pair<string, string>>& periods,
    const string& message
) {
    ostringstream html;

    html << R"(
<!DOCTYPE html>
<html lang="vi">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>UniSlot - Quản lý lớp học phần</title>
    <link rel="stylesheet" href="/static/dashboard.css">

    <style>
        .class-form {
            display: grid;
            grid-template-columns: repeat(4, minmax(0, 1fr));
            gap: 18px;
            margin-top: 20px;
        }

        .class-form .form-group {
            display: flex;
            flex-direction: column;
            gap: 8px;
        }

        .class-form label {
            font-size: 13px;
            font-weight: 600;
            color: #34445c;
        }

        .class-form input,
        .class-form select {
            width: 100%;
            box-sizing: border-box;
            padding: 11px 13px;
            border: 1px solid #dce3ed;
            border-radius: 8px;
            background: #fff;
            color: #263449;
            font-size: 14px;
            outline: none;
        }

        .class-form input:focus,
        .class-form select:focus,
        .class-search input:focus {
            border-color: #3975b9;
            box-shadow: 0 0 0 3px rgba(57,117,185,.10);
        }

        .class-submit {
            margin-top: 20px;
            padding: 11px 20px;
            border: none;
            border-radius: 8px;
            background: #24558c;
            color: #fff;
            font-size: 14px;
            font-weight: 600;
            cursor: pointer;
        }

        .class-submit:hover {
            background: #173d70;
        }

        .class-search {
            display: flex;
            gap: 10px;
            margin: 18px 0;
            flex-wrap: wrap;
        }

        .class-search input {
            width: 360px;
            max-width: 100%;
            box-sizing: border-box;
            padding: 11px 13px;
            border: 1px solid #dce3ed;
            border-radius: 8px;
            outline: none;
        }

        .class-search button,
        .class-search a {
            display: inline-flex;
            align-items: center;
            justify-content: center;
            padding: 10px 17px;
            border: none;
            border-radius: 8px;
            background: #24558c;
            color: #fff;
            text-decoration: none;
            font-size: 13px;
            cursor: pointer;
        }

        .class-search a {
            background: #64748b;
        }

        .class-table-wrap {
            width: 100%;
            overflow-x: auto;
            margin-top: 15px;
        }

        .class-table {
            width: 100%;
            min-width: 1050px;
            border-collapse: collapse;
            background: #fff;
        }

        .class-table th {
            padding: 14px 12px;
            background: #edf3fa;
            color: #24466f;
            font-size: 13px;
            font-weight: 700;
            text-align: left;
            white-space: nowrap;
            border-bottom: 1px solid #dce5f0;
        }

        .class-table td {
            padding: 13px 12px;
            color: #34445c;
            font-size: 13px;
            border-bottom: 1px solid #e8edf4;
            vertical-align: middle;
        }

        .class-table tbody tr:hover {
            background: #f6f9fd;
        }

        .class-code {
            color: #24558c;
            font-weight: 700;
        }

        .class-status {
            display: inline-block;
            padding: 5px 10px;
            border-radius: 20px;
            background: #e8f5ed;
            color: #21804b;
            font-size: 12px;
            font-weight: 600;
            white-space: nowrap;
        }

        .class-actions form {
            margin: 0;
        }

        .class-delete {
            padding: 8px 13px;
            border: none;
            border-radius: 7px;
            background: #c43d46;
            color: #fff;
            font-size: 12px;
            cursor: pointer;
        }

        .class-delete:hover {
            background: #a82d36;
        }

        .class-message {
            padding: 14px 18px;
            margin-bottom: 20px;
            border: 1px solid #f5c2c0;
            border-radius: 10px;
            background: #fff0f0;
            color: #b42318;
            font-size: 14px;
            line-height: 1.6;
        }

        .class-empty {
            padding: 28px !important;
            color: #7b8798 !important;
            text-align: center;
        }

        @media(max-width: 1000px) {
            .class-form {
                grid-template-columns: repeat(2, minmax(0, 1fr));
            }
        }

        @media(max-width: 600px) {
            .class-form {
                grid-template-columns: 1fr;
            }

            .class-search {
                flex-direction: column;
            }

            .class-search input {
                width: 100%;
            }
        }
    </style>
</head>

<body>

<div class="app-container">

    <aside class="sidebar">

        <div class="sidebar-brand">
            <div class="brand-logo">U</div>
            <div class="brand-name">UniSlot</div>
        </div>

        <nav class="sidebar-menu">

            <div class="menu-heading">QUẢN TRỊ HỆ THỐNG</div>

            <a class="menu-item" href="/admin">
                <span class="menu-icon">⌂</span>
                <span>Tổng quan</span>
            </a>

            <a class="menu-item" href="/admin/accounts">
                <span class="menu-icon">♙</span>
                <span>Quản lý tài khoản</span>
            </a>

            <a class="menu-item" href="/admin/courses">
                <span class="menu-icon">▤</span>
                <span>Quản lý học phần</span>
            </a>

            <a class="menu-item active" href="/admin/classes">
                <span class="menu-icon">▣</span>
                <span>Quản lý lớp học phần</span>
            </a>

        </nav>

        <div class="sidebar-menu">
            <a class="menu-item logout-item" href="/logout">
                <span class="menu-icon">↪</span>
                <span>Đăng xuất</span>
            </a>
        </div>

    </aside>

    <main class="main-content">

        <header class="topbar">

            <div class="topbar-left">
                <h2>Quản lý lớp học phần</h2>
                <p>Hệ thống đăng ký học phần UniSlot</p>
            </div>

            <div class="topbar-user">
                <div class="user-avatar">AD</div>
                <div class="user-info">
                    <strong>)";

    html << escapeClassHTML(adminName);

    html << R"(</strong>
                    <span>Quản trị viên</span>
                </div>
            </div>

        </header>

        <section class="admin-page">

            <div class="page-header">
                <div>
                    <h1>Quản lý lớp học phần</h1>
                    <p>Thêm, tìm kiếm và quản lý các lớp học phần</p>
                </div>
            </div>
)";

    if (!message.empty()) {
        html << "<div class=\"class-message\">"
             << escapeClassHTML(message)
             << "</div>";
    }

    html << R"(
            <div class="content-card">

                <h2>Thêm lớp học phần mới</h2>

                
<form method="POST"
      action="/admin/classes/add"
      class="class-form"
      id="class-add-form">
                    <div class="form-group">
                        <label>Mã lớp học phần</label>
                        <input type="text"
                               name="maLHP"
                               maxlength="20"
                               required
                               placeholder="Ví dụ: IT201.02">
                    </div>

                    <div class="form-group">
                        <label>Học phần</label>
                        <select name="maHP" required>
                            <option value="">-- Chọn học phần --</option>
)";

    for (const auto& c : courses) {
        html << "<option value=\""
             << escapeClassHTML(c.first)
             << "\">"
             << escapeClassHTML(c.first + " - " + c.second)
             << "</option>";
    }

    html << R"(
                        </select>
                    </div>

                    <div class="form-group">
                        <label>Giảng viên</label>
                        <select name="maGV" required>
                            <option value="">-- Chọn giảng viên --</option>
)";

    for (const auto& l : lecturers) {
        html << "<option value=\""
             << escapeClassHTML(l.first)
             << "\">"
             << escapeClassHTML(l.first + " - " + l.second)
             << "</option>";
    }

    html << R"(
                        </select>
                    </div>

                    <div class="form-group">
                        <label>Đợt đăng ký</label>
                        <select name="maDot" required>
                            <option value="">-- Chọn đợt đăng ký --</option>
)";

    for (const auto& p : periods) {
        html << "<option value=\""
             << escapeClassHTML(p.first)
             << "\">"
             << escapeClassHTML(p.second)
             << "</option>";
    }

    html << R"(
                        </select>
                    </div>

                    <div class="form-group">
                        <label>Sĩ số tối thiểu</label>
                        <input type="number"
                               name="siSoToiThieu"
                               min="0"
                               value="10"
                               required>
                    </div>

                    <div class="form-group">
                        <label>Sĩ số tối đa</label>
                        <input type="number"
                               name="siSoToiDa"
                               min="1"
                               value="40"
                               required>
                    </div>

                    <div class="form-group">
                        <label>Trạng thái</label>
                        <select name="trangThai" required>
                            <option value="Đang mở">Đang mở</option>
                            <option value="Đã đóng">Đã đóng</option>
                            <option value="Đã hủy">Đã hủy</option>
                        </select>
                    </div>

                </form>

                <button class="class-submit"
                        type="submit"
                        form="class-add-form">
                    Thêm lớp học phần
                </button>

            </div>

            <div class="content-card">

                <h2>Danh sách lớp học phần</h2>

                <form class="class-search"
                      method="GET"
                      action="/admin/classes">

                    <input type="text"
                           name="keyword"
                           placeholder="Tìm mã lớp, học phần, giảng viên..."
                           value=")"
        << escapeClassHTML(keyword) << R"(">

                    <button type="submit">Tìm kiếm</button>

                    <a href="/admin/classes">Làm mới</a>

                </form>

                <div class="class-table-wrap">

                    <table class="class-table">

                        <thead>
                            <tr>
                                <th>Mã lớp</th>
                                <th>Học phần</th>
                                <th>Giảng viên</th>
                                <th>Đợt đăng ký</th>
                                <th>Thời gian</th>
                                <th>Sĩ số</th>
                                <th>Trạng thái</th>
                                <th>Thao tác</th>
                            </tr>
                        </thead>

                        <tbody>
)";

    for (const auto& c : classes) {
        html << "<tr>"
             << "<td><span class=\"class-code\">"
             << escapeClassHTML(c.maLHP)
             << "</span></td>"

             << "<td>"
             << escapeClassHTML(c.maHP + " - " + c.tenHP)
             << "</td>"

             << "<td>"
             << escapeClassHTML(c.maGV + " - " + c.tenGV)
             << "</td>"

             << "<td>"
             << escapeClassHTML(c.maDot)
             << "</td>"

             << "<td>"
             << escapeClassHTML(
                    c.ngayBatDau + " đến " + c.ngayKetThuc
                )
             << "</td>"

             << "<td>"
             << c.siSoHienTai << " / " << c.siSoToiDa
             << " (tối thiểu " << c.siSoToiThieu << ")"
             << "</td>"

             << "<td><span class=\"class-status\">"
             << escapeClassHTML(c.trangThai)
             << "</span></td>"

             << "<td>"
             << "<div class=\"class-actions\">"

             << "<form method=\"POST\" "
             << "action=\"/admin/classes/delete\" "
             << "onsubmit=\"return confirm('Bạn có chắc muốn xóa lớp này không?')\">"

             << "<input type=\"hidden\" name=\"maLHP\" value=\""
             << escapeClassHTML(c.maLHP)
             << "\">"

             << "<button class=\"class-delete\" type=\"submit\">"
             << "Xóa"
             << "</button>"

             << "</form>"
             << "</div>"
             << "</td>"
             << "</tr>";
    }

    if (classes.empty()) {
        html << R"(
                            <tr>
                                <td colspan="8" class="class-empty">
                                    Không có lớp học phần phù hợp.
                                </td>
                            </tr>
)";
    }

    html << R"(
                        </tbody>

                    </table>

                </div>

            </div>

        </section>

    </main>

</div>

</body>
</html>
)";

    return html.str();
}
