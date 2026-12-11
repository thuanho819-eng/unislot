
#include "admin_registration_periods.h"

#include <windows.h>
#include <sql.h>
#include <sqlext.h>

#include <string>
#include <vector>
#include <sstream>
#include <algorithm>
#include <cstdio>

using namespace std;

static string escapePeriodHTML(const string& value) {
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

static wstring periodToWide(const string& value) {
    if (value.empty()) return L"";

    int size = MultiByteToWideChar(
        CP_UTF8, 0, value.c_str(), -1, nullptr, 0
    );

    if (size <= 0) return L"";

    vector<wchar_t> buffer(size);

    MultiByteToWideChar(
        CP_UTF8, 0, value.c_str(), -1,
        buffer.data(), size
    );

    return wstring(buffer.data());
}

static string periodToUTF8(const wstring& value) {
    if (value.empty()) return "";

    int size = WideCharToMultiByte(
        CP_UTF8, 0, value.c_str(), -1,
        nullptr, 0, nullptr, nullptr
    );

    if (size <= 0) return "";

    vector<char> buffer(size);

    WideCharToMultiByte(
        CP_UTF8, 0, value.c_str(), -1,
        buffer.data(), size, nullptr, nullptr
    );

    return string(buffer.data());
}

static bool validPeriodDate(const string& value) {
    if (value.size() != 10) return false;

    if (value[4] != '-' || value[7] != '-') {
        return false;
    }

    for (int i = 0; i < 10; ++i) {
        if (i == 4 || i == 7) continue;

        if (value[i] < '0' || value[i] > '9') {
            return false;
        }
    }

    int year = stoi(value.substr(0, 4));
    int month = stoi(value.substr(5, 2));
    int day = stoi(value.substr(8, 2));

    if (year < 1900 || month < 1 || month > 12) {
        return false;
    }

    int days[] = {
        31, 28, 31, 30, 31, 30,
        31, 31, 30, 31, 30, 31
    };

    bool leap = (year % 400 == 0) ||
                (year % 4 == 0 && year % 100 != 0);

    if (leap) days[1] = 29;

    return day >= 1 && day <= days[month - 1];
}

static bool validPeriod(const AdminRegistrationPeriod& p) {
    if (p.maDot.empty() || p.maDot.size() > 15) {
        return false;
    }

    if (p.maHocKy.empty() || p.maHocKy.size() > 15) {
        return false;
    }

    if (!validPeriodDate(p.ngayBatDau) ||
        !validPeriodDate(p.ngayKetThuc)) {
        return false;
    }

    if (p.ngayKetThuc < p.ngayBatDau) {
        return false;
    }

    if (p.trangThai.empty() || p.tinChiToiDa <= 0) {
        return false;
    }

    return true;
}


static bool bindPeriodString(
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


static bool bindPeriodUnicode(
    SQLHSTMT stmt,
    SQLUSMALLINT index,
    const string& value,
    SQLULEN columnSize,
    vector<SQLWCHAR>& buffer,
    SQLLEN& indicator
) {
    wstring wide = periodToWide(value);

    buffer.assign(wide.begin(), wide.end());
    buffer.push_back(L'\0');

    indicator = static_cast<SQLLEN>(
        wide.size() * sizeof(SQLWCHAR)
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


static bool readPeriodUnicode(
    SQLHSTMT stmt,
    SQLUSMALLINT column,
    string& result
) {
    vector<SQLWCHAR> buffer(2048, 0);
    SQLLEN indicator = 0;

    SQLRETURN rc = SQLGetData(
        stmt,
        column,
        SQL_C_WCHAR,
        buffer.data(),
        static_cast<SQLLEN>(
            buffer.size() * sizeof(SQLWCHAR)
        ),
        &indicator
    );

    if (!SQL_SUCCEEDED(rc)) return false;

    if (indicator == SQL_NULL_DATA) {
        result.clear();
        return true;
    }

    result = periodToUTF8(
        reinterpret_cast<const wchar_t*>(buffer.data())
    );

    return true;
}


static bool readPeriodChar(
    SQLHSTMT stmt,
    SQLUSMALLINT column,
    string& result
) {
    char buffer[256] = {};
    SQLLEN indicator = 0;

    SQLRETURN rc = SQLGetData(
        stmt,
        column,
        SQL_C_CHAR,
        buffer,
        sizeof(buffer),
        &indicator
    );

    if (!SQL_SUCCEEDED(rc)) return false;

    result = indicator == SQL_NULL_DATA
        ? ""
        : string(buffer);

    return true;
}


AdminRegistrationPeriods::AdminRegistrationPeriods(
    Database& database
) : db(database) {
}


bool AdminRegistrationPeriods::getPeriods(
    const string& keyword,
    vector<AdminRegistrationPeriod>& periods
) {
    periods.clear();

    SQLHDBC connection = db.getConnectionHandle();

    if (connection == SQL_NULL_HDBC) {
        return false;
    }

    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!SQL_SUCCEEDED(
        SQLAllocHandle(SQL_HANDLE_STMT, connection, &stmt)
    )) {
        return false;
    }

    const char* sql =
        "SELECT d.MaDot, "
        "CONVERT(varchar(10), d.NgayBatDau, 23), "
        "CONVERT(varchar(10), d.NgayKetThuc, 23), "
        "d.TrangThai, d.TinChiToiDa, "
        "d.MaHocKy, h.TenHocKy, h.NamHoc "
        "FROM DOT_DANG_KY d "
        "INNER JOIN HOC_KY h ON d.MaHocKy = h.MaHocKy "
        "WHERE d.MaDot LIKE ? "
        "OR d.TrangThai LIKE ? "
        "OR d.MaHocKy LIKE ? "
        "OR h.TenHocKy LIKE ? "
        "ORDER BY d.NgayBatDau DESC";

    SQLRETURN rc = SQLPrepareA(
        stmt,
        (SQLCHAR*)sql,
        SQL_NTS
    );

    if (!SQL_SUCCEEDED(rc)) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    string search = "%" + keyword + "%";

    vector<SQLWCHAR> buffers[4];
    SQLLEN indicators[4] = {};

    for (int i = 0; i < 4; ++i) {
        if (!bindPeriodUnicode(
            stmt,
            static_cast<SQLUSMALLINT>(i + 1),
            search,
            200,
            buffers[i],
            indicators[i]
        )) {
            SQLFreeHandle(SQL_HANDLE_STMT, stmt);
            return false;
        }
    }

    if (!SQL_SUCCEEDED(SQLExecute(stmt))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    while (SQL_SUCCEEDED(SQLFetch(stmt))) {
        AdminRegistrationPeriod p{};

        if (!readPeriodChar(stmt, 1, p.maDot) ||
            !readPeriodChar(stmt, 2, p.ngayBatDau) ||
            !readPeriodChar(stmt, 3, p.ngayKetThuc) ||
            !readPeriodUnicode(stmt, 4, p.trangThai)) {
            SQLFreeHandle(SQL_HANDLE_STMT, stmt);
            return false;
        }

        SQLINTEGER credits = 0;
        SQLLEN creditsIndicator = 0;

        if (!SQL_SUCCEEDED(SQLGetData(
            stmt,
            5,
            SQL_C_SLONG,
            &credits,
            sizeof(credits),
            &creditsIndicator
        ))) {
            SQLFreeHandle(SQL_HANDLE_STMT, stmt);
            return false;
        }

        p.tinChiToiDa = credits;

        if (!readPeriodChar(stmt, 6, p.maHocKy) ||
            !readPeriodUnicode(stmt, 7, p.tenHocKy) ||
            !readPeriodChar(stmt, 8, p.namHoc)) {
            SQLFreeHandle(SQL_HANDLE_STMT, stmt);
            return false;
        }

        periods.push_back(p);
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return true;
}


bool AdminRegistrationPeriods::getSemesters(
    vector<pair<string, string>>& semesters
) {
    semesters.clear();

    SQLHDBC connection = db.getConnectionHandle();

    if (connection == SQL_NULL_HDBC) {
        return false;
    }

    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!SQL_SUCCEEDED(
        SQLAllocHandle(SQL_HANDLE_STMT, connection, &stmt)
    )) {
        return false;
    }

    const char* sql =
        "SELECT MaHocKy, TenHocKy, NamHoc "
        "FROM HOC_KY "
        "ORDER BY NamHoc DESC, MaHocKy";

    if (!SQL_SUCCEEDED(SQLExecDirectA(
        stmt, (SQLCHAR*)sql, SQL_NTS
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    while (SQL_SUCCEEDED(SQLFetch(stmt))) {
        string code, name, year;

        if (!readPeriodChar(stmt, 1, code) ||
            !readPeriodUnicode(stmt, 2, name) ||
            !readPeriodChar(stmt, 3, year)) {
            SQLFreeHandle(SQL_HANDLE_STMT, stmt);
            return false;
        }

        string display = name + " (" + year + ") - " + code;

        semesters.push_back({ code, display });
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return true;
}


bool AdminRegistrationPeriods::addPeriod(
    const AdminRegistrationPeriod& p
) {
    if (!validPeriod(p)) return false;

    SQLHDBC connection = db.getConnectionHandle();

    if (connection == SQL_NULL_HDBC) return false;

    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!SQL_SUCCEEDED(
        SQLAllocHandle(SQL_HANDLE_STMT, connection, &stmt)
    )) {
        return false;
    }

    const char* sql =
        "INSERT INTO DOT_DANG_KY "
        "(MaDot, NgayBatDau, NgayKetThuc, TrangThai, "
        "TinChiToiDa, MaHocKy) "
        "VALUES (?, ?, ?, ?, ?, ?)";

    if (!SQL_SUCCEEDED(SQLPrepareA(
        stmt, (SQLCHAR*)sql, SQL_NTS
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    SQLLEN idInd = 0;
    SQLLEN startInd = 0;
    SQLLEN endInd = 0;
    SQLLEN statusInd = 0;
    SQLLEN creditInd = 0;
    SQLLEN semesterInd = 0;

    vector<SQLWCHAR> statusBuffer;

    SQLINTEGER credits = p.tinChiToiDa;

    bool bound =
        bindPeriodString(
            stmt, 1, p.maDot,
            SQL_VARCHAR, 15, idInd
        ) &&
        bindPeriodString(
            stmt, 2, p.ngayBatDau,
            SQL_VARCHAR, 10, startInd
        ) &&
        bindPeriodString(
            stmt, 3, p.ngayKetThuc,
            SQL_VARCHAR, 10, endInd
        ) &&
        bindPeriodUnicode(
            stmt, 4, p.trangThai,
            30, statusBuffer, statusInd
        ) &&
        SQL_SUCCEEDED(SQLBindParameter(
            stmt, 5, SQL_PARAM_INPUT,
            SQL_C_SLONG, SQL_INTEGER,
            10, 0, &credits, 0, &creditInd
        )) &&
        bindPeriodString(
            stmt, 6, p.maHocKy,
            SQL_VARCHAR, 15, semesterInd
        );

    if (!bound) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    bool success = SQL_SUCCEEDED(SQLExecute(stmt));

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return success;
}


bool AdminRegistrationPeriods::updatePeriod(
    const AdminRegistrationPeriod& p
) {
    if (!validPeriod(p)) return false;

    SQLHDBC connection = db.getConnectionHandle();

    if (connection == SQL_NULL_HDBC) return false;

    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!SQL_SUCCEEDED(
        SQLAllocHandle(SQL_HANDLE_STMT, connection, &stmt)
    )) {
        return false;
    }

    const char* sql =
        "UPDATE DOT_DANG_KY SET "
        "NgayBatDau = ?, "
        "NgayKetThuc = ?, "
        "TrangThai = ?, "
        "TinChiToiDa = ?, "
        "MaHocKy = ? "
        "WHERE MaDot = ?";

    if (!SQL_SUCCEEDED(SQLPrepareA(
        stmt, (SQLCHAR*)sql, SQL_NTS
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    SQLLEN startInd = 0;
    SQLLEN endInd = 0;
    SQLLEN statusInd = 0;
    SQLLEN creditInd = 0;
    SQLLEN semesterInd = 0;
    SQLLEN idInd = 0;

    vector<SQLWCHAR> statusBuffer;
    SQLINTEGER credits = p.tinChiToiDa;

    bool bound =
        bindPeriodString(
            stmt, 1, p.ngayBatDau,
            SQL_VARCHAR, 10, startInd
        ) &&
        bindPeriodString(
            stmt, 2, p.ngayKetThuc,
            SQL_VARCHAR, 10, endInd
        ) &&
        bindPeriodUnicode(
            stmt, 3, p.trangThai,
            30, statusBuffer, statusInd
        ) &&
        SQL_SUCCEEDED(SQLBindParameter(
            stmt, 4, SQL_PARAM_INPUT,
            SQL_C_SLONG, SQL_INTEGER,
            10, 0, &credits, 0, &creditInd
        )) &&
        bindPeriodString(
            stmt, 5, p.maHocKy,
            SQL_VARCHAR, 15, semesterInd
        ) &&
        bindPeriodString(
            stmt, 6, p.maDot,
            SQL_VARCHAR, 15, idInd
        );

    if (!bound) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    bool success = SQL_SUCCEEDED(SQLExecute(stmt));

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return success;
}


bool AdminRegistrationPeriods::deletePeriod(
    const string& maDot
) {
    if (maDot.empty()) return false;

    SQLHDBC connection = db.getConnectionHandle();

    if (connection == SQL_NULL_HDBC) return false;

    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!SQL_SUCCEEDED(
        SQLAllocHandle(SQL_HANDLE_STMT, connection, &stmt)
    )) {
        return false;
    }

    const char* sql =
        "DELETE FROM DOT_DANG_KY "
        "WHERE MaDot = ? "
        "AND NOT EXISTS ("
        "SELECT 1 FROM LOP_HOC_PHAN l "
        "WHERE l.MaDot = DOT_DANG_KY.MaDot"
        ")";

    if (!SQL_SUCCEEDED(SQLPrepareA(
        stmt, (SQLCHAR*)sql, SQL_NTS
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    SQLLEN indicator = 0;

    if (!bindPeriodString(
        stmt, 1, maDot,
        SQL_VARCHAR, 15, indicator
    )) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    bool success = SQL_SUCCEEDED(SQLExecute(stmt));

    SQLLEN affected = 0;

    if (success) {
        SQLRowCount(stmt, &affected);
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    return success && affected > 0;
}


string AdminRegistrationPeriods::renderHTML(
    const string& adminName,
    const string& keyword,
    const vector<AdminRegistrationPeriod>& periods,
    const vector<pair<string, string>>& semesters,
    const string& message
) {
    ostringstream html;

    html << R"(
<!DOCTYPE html>
<html lang="vi">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>Quản lý đợt đăng ký - UniSlot</title>

<style>
* {
    box-sizing: border-box;
    margin: 0;
    padding: 0;
    font-family: Arial, sans-serif;
}

body {
    background: #f4f6fb;
    color: #263247;
}

.sidebar {
    position: fixed;
    width: 245px;
    height: 100vh;
    background: #172b4d;
    color: white;
    padding: 25px 16px;
}

.logo {
    font-size: 25px;
    font-weight: bold;
    padding: 5px 12px 30px;
}

.sidebar a {
    display: block;
    color: #dce5f5;
    text-decoration: none;
    padding: 13px 15px;
    margin: 5px 0;
    border-radius: 8px;
}

.sidebar a:hover,
.sidebar a.active {
    background: #315b96;
    color: white;
}

.main {
    margin-left: 245px;
    padding: 28px 35px;
}

.topbar {
    display: flex;
    justify-content: space-between;
    align-items: center;
    margin-bottom: 28px;
}

.topbar h1 {
    font-size: 25px;
}

.admin-name {
    background: white;
    padding: 12px 18px;
    border-radius: 9px;
}

.panel {
    background: white;
    border-radius: 12px;
    padding: 23px;
    margin-bottom: 22px;
    box-shadow: 0 2px 10px rgba(0,0,0,.04);
}

.panel h2 {
    font-size: 19px;
    margin-bottom: 18px;
}

.form-grid {
    display: grid;
    grid-template-columns: repeat(3, 1fr);
    gap: 16px;
}

.field label {
    display: block;
    font-size: 13px;
    font-weight: bold;
    margin-bottom: 8px;
}

.field input,
.field select {
    width: 100%;
    padding: 11px;
    border: 1px solid #d8deea;
    border-radius: 7px;
    outline: none;
}

.field input:focus,
.field select:focus {
    border-color: #3978c8;
}

.actions {
    margin-top: 18px;
    display: flex;
    gap: 10px;
}

.btn {
    border: none;
    padding: 11px 17px;
    border-radius: 7px;
    cursor: pointer;
    font-weight: bold;
}

.btn-primary {
    background: #2867b2;
    color: white;
}

.btn-secondary {
    background: #e8edf5;
    color: #263247;
}

.btn-danger {
    background: #ffe8e8;
    color: #c0392b;
}

.search {
    display: flex;
    gap: 10px;
    margin-bottom: 18px;
}

.search input {
    flex: 1;
    padding: 11px;
    border: 1px solid #d8deea;
    border-radius: 7px;
}

.table-wrap {
    overflow-x: auto;
}

table {
    width: 100%;
    border-collapse: collapse;
    min-width: 850px;
}

th, td {
    padding: 13px 12px;
    border-bottom: 1px solid #edf0f5;
    text-align: left;
    font-size: 13px;
}

th {
    background: #f6f8fc;
    color: #53627a;
}

tr:hover td {
    background: #fafbfe;
}

.status {
    display: inline-block;
    padding: 6px 10px;
    border-radius: 20px;
    background: #e8f2ff;
    color: #2867b2;
    font-size: 12px;
}

.message {
    padding: 12px 15px;
    margin-bottom: 18px;
    border-radius: 8px;
    background: #e8f2ff;
    color: #245a99;
}

.row-actions {
    display: flex;
    gap: 6px;
}

.row-actions button {
    padding: 7px 10px;
    font-size: 12px;
}

@media(max-width: 900px) {
    .sidebar {
        width: 190px;
    }

    .main {
        margin-left: 190px;
        padding: 20px;
    }

    .form-grid {
        grid-template-columns: repeat(2, 1fr);
    }
}

@media(max-width: 600px) {
    .sidebar {
        display: none;
    }

    .main {
        margin-left: 0;
        padding: 15px;
    }

    .form-grid {
        grid-template-columns: 1fr;
    }
}
</style>
</head>

<body>

<div class="sidebar">
    <div class="logo">UniSlot</div>
    <a href="/admin">Tổng quan</a>
    <a href="/admin/accounts">Quản lý tài khoản</a>
    <a href="/admin/courses">Quản lý học phần</a>
    <a href="/admin/classes">Quản lý lớp học phần</a>
    <a class="active" href="/admin/registration-periods">Quản lý đợt đăng ký</a>
    <a href="/logout">Đăng xuất</a>
</div>

<div class="main">

<div class="topbar">
    <h1>Quản lý đợt đăng ký</h1>
    <div class="admin-name">Quản trị viên: )"
         << escapePeriodHTML(adminName)
         << R"(</div>
</div>
)";

    if (!message.empty()) {
        html << "<div class='message'>"
             << escapePeriodHTML(message)
             << "</div>";
    }

    html << R"(
<div class="panel">
    <h2>Thêm đợt đăng ký</h2>

    <form method="POST" action="/admin/registration-periods/add">
        <div class="form-grid">

            <div class="field">
                <label>Mã đợt đăng ký</label>
                <input type="text" name="maDot"
                    maxlength="15" required
                    placeholder="Ví dụ: DOT03">
            </div>

            <div class="field">
                <label>Ngày bắt đầu</label>
                <input type="date" name="ngayBatDau" required>
            </div>

            <div class="field">
                <label>Ngày kết thúc</label>
                <input type="date" name="ngayKetThuc" required>
            </div>

            <div class="field">
                <label>Trạng thái</label>
                <select name="trangThai" required>
                    <option value="Chưa mở">Chưa mở</option>
                    <option value="Đang mở">Đang mở</option>
                    <option value="Đã kết thúc">Đã kết thúc</option>
                </select>
            </div>

            <div class="field">
                <label>Số tín chỉ tối đa</label>
                <input type="number" name="tinChiToiDa"
                    min="1" required>
            </div>

            <div class="field">
                <label>Học kỳ</label>
                <select name="maHocKy" required>
                    <option value="">-- Chọn học kỳ --</option>
)";

    for (const auto& semester : semesters) {
        html << "<option value=\""
             << escapePeriodHTML(semester.first)
             << "\">"
             << escapePeriodHTML(semester.second)
             << "</option>";
    }

    html << R"(
                </select>
            </div>

        </div>

        <div class="actions">
            <button class="btn btn-primary" type="submit">
                + Thêm đợt đăng ký
            </button>
        </div>
    </form>
</div>

<div class="panel">
    <h2>Danh sách đợt đăng ký</h2>

    <form class="search" method="GET"
        action="/admin/registration-periods">

        <input type="text" name="keyword"
            placeholder="Tìm theo mã đợt, trạng thái hoặc học kỳ..."
            value=")"
         << escapePeriodHTML(keyword)
         << R"(">

        <button class="btn btn-primary" type="submit">
            Tìm kiếm
        </button>

        <a class="btn btn-secondary"
            style="text-decoration:none"
            href="/admin/registration-periods">
            Làm mới
        </a>
    </form>

    <div class="table-wrap">
    <table>
        <thead>
            <tr>
                <th>Mã đợt</th>
                <th>Ngày bắt đầu</th>
                <th>Ngày kết thúc</th>
                <th>Trạng thái</th>
                <th>Tín chỉ tối đa</th>
                <th>Học kỳ</th>
                <th>Thao tác</th>
            </tr>
        </thead>
        <tbody>
)";

    if (periods.empty()) {
        html << R"(
            <tr>
                <td colspan="7" style="text-align:center;padding:25px">
                    Không tìm thấy đợt đăng ký nào.
                </td>
            </tr>
)";
    }

    for (const auto& p : periods) {
        html << "<tr>"
             << "<td><strong>"
             << escapePeriodHTML(p.maDot)
             << "</strong></td>"

             << "<td>"
             << escapePeriodHTML(p.ngayBatDau)
             << "</td>"

             << "<td>"
             << escapePeriodHTML(p.ngayKetThuc)
             << "</td>"

             << "<td><span class='status'>"
             << escapePeriodHTML(p.trangThai)
             << "</span></td>"

             << "<td>"
             << p.tinChiToiDa
             << "</td>"

             << "<td>"
             << escapePeriodHTML(p.tenHocKy)
             << " ("
             << escapePeriodHTML(p.namHoc)
             << ")</td>"

             << "<td><div class='row-actions'>"

             << "<button class='btn btn-secondary' "
             << "type='button' onclick='editPeriod("
             << "\"" << escapePeriodHTML(p.maDot) << "\","
             << "\"" << escapePeriodHTML(p.ngayBatDau) << "\","
             << "\"" << escapePeriodHTML(p.ngayKetThuc) << "\","
             << "\"" << escapePeriodHTML(p.trangThai) << "\","
             << p.tinChiToiDa << ","
             << "\"" << escapePeriodHTML(p.maHocKy) << "\""
             << ")'>Sửa</button>"

             << "<form method='POST' "
             << "action='/admin/registration-periods/delete' "
             << "onsubmit=\"return confirm('Bạn có chắc muốn xóa đợt này?');\">"

             << "<input type='hidden' name='maDot' value='"
             << escapePeriodHTML(p.maDot)
             << "'>"

             << "<button class='btn btn-danger' type='submit'>"
             << "Xóa</button>"

             << "</form>"

             << "</div></td></tr>";
    }

    html << R"(
        </tbody>
    </table>
    </div>
</div>

<div class="panel" id="editPanel" style="display:none">
    <h2>Cập nhật đợt đăng ký</h2>

    <form method="POST" action="/admin/registration-periods/update">
        <div class="form-grid">

            <div class="field">
                <label>Mã đợt đăng ký</label>
                <input type="text" id="editMaDot"
                    name="maDot" readonly>
            </div>

            <div class="field">
                <label>Ngày bắt đầu</label>
                <input type="date" id="editNgayBatDau"
                    name="ngayBatDau" required>
            </div>

            <div class="field">
                <label>Ngày kết thúc</label>
                <input type="date" id="editNgayKetThuc"
                    name="ngayKetThuc" required>
            </div>

            <div class="field">
                <label>Trạng thái</label>
                <select id="editTrangThai" name="trangThai" required>
                    <option value="Chưa mở">Chưa mở</option>
                    <option value="Đang mở">Đang mở</option>
                    <option value="Đã kết thúc">Đã kết thúc</option>
                </select>
            </div>

            <div class="field">
                <label>Số tín chỉ tối đa</label>
                <input type="number" id="editTinChiToiDa"
                    name="tinChiToiDa" min="1" required>
            </div>

            <div class="field">
                <label>Học kỳ</label>
                <select id="editMaHocKy" name="maHocKy" required>
                    <option value="">-- Chọn học kỳ --</option>
)";

    for (const auto& semester : semesters) {
        html << "<option value=\""
             << escapePeriodHTML(semester.first)
             << "\">"
             << escapePeriodHTML(semester.second)
             << "</option>";
    }

    html << R"(
                </select>
            </div>

        </div>

        <div class="actions">
            <button class="btn btn-primary" type="submit">
                Lưu thay đổi
            </button>

            <button class="btn btn-secondary"
                type="button"
                onclick="document.getElementById('editPanel').style.display='none'">
                Hủy
            </button>
        </div>
    </form>
</div>

</div>

<script>
function editPeriod(maDot, ngayBatDau, ngayKetThuc,
                    trangThai, tinChiToiDa, maHocKy) {
    document.getElementById('editMaDot').value = maDot;
    document.getElementById('editNgayBatDau').value = ngayBatDau;
    document.getElementById('editNgayKetThuc').value = ngayKetThuc;
    document.getElementById('editTrangThai').value = trangThai;
    document.getElementById('editTinChiToiDa').value = tinChiToiDa;
    document.getElementById('editMaHocKy').value = maHocKy;

    const panel = document.getElementById('editPanel');
    panel.style.display = 'block';

    panel.scrollIntoView({
        behavior: 'smooth',
        block: 'start'
    });
}
</script>

</body>
</html>
)";

    return html.str();
}
