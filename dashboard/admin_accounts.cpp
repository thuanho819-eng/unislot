
#include "admin_accounts.h"

#include <sql.h>
#include <sqlext.h>
#include <sstream>
#include <iomanip>

using namespace std;

AdminAccounts::AdminAccounts(Database& database)
    : db(database) {
}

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

bool AdminAccounts::getAccounts(
    const string& keyword,
    vector<AdminAccount>& accounts
) {
    SQLHDBC connection = db.getConnectionHandle();

    if (connection == SQL_NULL_HDBC) {
        return false;
    }

    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!SQL_SUCCEEDED(SQLAllocHandle(
        SQL_HANDLE_STMT, connection, &stmt
    ))) {
        return false;
    }

    const char* query =
        "SELECT "
        "MaTaiKhoan, "
        "TenDangNhap, "
        "MaVaiTro, "
        "CASE "
        "WHEN TrangThai = N'Hoạt động' THEN 'ACTIVE' "
        "ELSE 'LOCKED' "
        "END, "
        "COALESCE(MaSV, MaGV, '') "
        "FROM dbo.TAI_KHOAN "
        "WHERE MaTaiKhoan LIKE ? "
        "OR TenDangNhap LIKE ? "
        "OR COALESCE(MaSV, '') LIKE ? "
        "OR COALESCE(MaGV, '') LIKE ? "
        "ORDER BY MaTaiKhoan";

    if (!SQL_SUCCEEDED(SQLPrepareA(
        stmt,
        (SQLCHAR*)query,
        SQL_NTS
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    string search = "%" + keyword + "%";

    SQLLEN indicators[4] = {};

    for (int i = 0; i < 4; i++) {
        indicators[i] = static_cast<SQLLEN>(search.size());

        if (!SQL_SUCCEEDED(SQLBindParameter(
            stmt,
            i + 1,
            SQL_PARAM_INPUT,
            SQL_C_CHAR,
            SQL_VARCHAR,
            100,
            0,
            (SQLPOINTER)search.c_str(),
            search.size() + 1,
            &indicators[i]
        ))) {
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

        char maTaiKhoan[30] = {};
        char tenDangNhap[60] = {};
        char vaiTro[20] = {};
        char trangThai[20] = {};
        char maDoiTuong[30] = {};

        SQLLEN len1 = 0;
        SQLLEN len2 = 0;
        SQLLEN len3 = 0;
        SQLLEN len4 = 0;
        SQLLEN len5 = 0;

        SQLGetData(stmt, 1, SQL_C_CHAR,
            maTaiKhoan, sizeof(maTaiKhoan), &len1);

        SQLGetData(stmt, 2, SQL_C_CHAR,
            tenDangNhap, sizeof(tenDangNhap), &len2);

        SQLGetData(stmt, 3, SQL_C_CHAR,
            vaiTro, sizeof(vaiTro), &len3);

        SQLGetData(stmt, 4, SQL_C_CHAR,
            trangThai, sizeof(trangThai), &len4);

        SQLGetData(stmt, 5, SQL_C_CHAR,
            maDoiTuong, sizeof(maDoiTuong), &len5);

        AdminAccount account;

        account.maTaiKhoan = maTaiKhoan;
        account.tenDangNhap = tenDangNhap;
        account.vaiTro = vaiTro;
        account.trangThai = trangThai;
        account.maDoiTuong = maDoiTuong;

        accounts.push_back(account);
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    return true;
}

bool AdminAccounts::updateAccountStatus(
    const string& maTaiKhoan,
    const string& trangThai
) {
    SQLHDBC connection = db.getConnectionHandle();

    if (connection == SQL_NULL_HDBC) {
        return false;
    }

    if (trangThai != "ACTIVE" &&
        trangThai != "LOCKED") {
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
        "UPDATE dbo.TAI_KHOAN "
        "SET TrangThai = CASE "
        "WHEN ? = 'ACTIVE' THEN N'Hoạt động' "
        "ELSE N'Đã khóa' "
        "END "
        "WHERE MaTaiKhoan = ? "
        "AND MaVaiTro <> 'ADMIN'";

    if (!SQL_SUCCEEDED(SQLPrepareA(
        stmt,
        (SQLCHAR*)sql,
        SQL_NTS
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    SQLLEN statusLength =
        static_cast<SQLLEN>(trangThai.size());

    SQLLEN accountLength =
        static_cast<SQLLEN>(maTaiKhoan.size());

    if (!SQL_SUCCEEDED(SQLBindParameter(
        stmt,
        1,
        SQL_PARAM_INPUT,
        SQL_C_CHAR,
        SQL_VARCHAR,
        10,
        0,
        (SQLPOINTER)trangThai.c_str(),
        static_cast<SQLLEN>(trangThai.size() + 1),
        &statusLength
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    if (!SQL_SUCCEEDED(SQLBindParameter(
        stmt,
        2,
        SQL_PARAM_INPUT,
        SQL_C_CHAR,
        SQL_VARCHAR,
        15,
        0,
        (SQLPOINTER)maTaiKhoan.c_str(),
        static_cast<SQLLEN>(maTaiKhoan.size() + 1),
        &accountLength
    ))) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    bool success = SQL_SUCCEEDED(SQLExecute(stmt));

    SQLLEN affectedRows = 0;

    if (success) {
        SQLRETURN rowResult =
            SQLRowCount(stmt, &affectedRows);

        success =
            SQL_SUCCEEDED(rowResult) &&
            affectedRows > 0;
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    return success;
}

string AdminAccounts::renderHTML(
    const string& adminName,
    const string& keyword,
    const vector<AdminAccount>& accounts
) {
    ostringstream html;

    html << R"(
<!DOCTYPE html>
<html lang="vi">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>UniSlot - Quản lý tài khoản</title>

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
}

.panel h2 {
    margin-bottom: 8px;
}

.description {
    color: #64748b;
    margin-bottom: 22px;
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

.search-form button {
    padding: 12px 20px;
    border: none;
    border-radius: 8px;
    background: #1d4ed8;
    color: white;
    cursor: pointer;
}

.search-form a {
    padding: 12px 16px;
    border-radius: 8px;
    background: #e2e8f0;
    color: #334155;
    text-decoration: none;
}

.table-wrap {
    overflow-x: auto;
}

table {
    width: 100%;
    border-collapse: collapse;
    min-width: 650px;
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

.status {
    display: inline-block;
    padding: 6px 11px;
    border-radius: 20px;
    font-size: 12px;
}

.active-status {
    color: #15803d;
    background: #dcfce7;
}

.locked-status {
    color: #b91c1c;
    background: #fee2e2;
}

.role {
    color: #1d4ed8;
    font-weight: 600;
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
}
</style>
</head>

<body>

<aside class="sidebar">
    <div class="logo">UniSlot</div>

    <div class="menu-title">Quản trị hệ thống</div>

    <nav class="menu">
        <a href="/admin">Tổng quan</a>
        <a class="active" href="/admin/accounts">Quản lý tài khoản</a>
        <a href="/admin/courses">Quản lý học phần</a>
        <a href="/admin/classes">Quản lý lớp học phần</a>
        <a href="/admin/registration-periods">Đợt đăng ký</a>
    </nav>

    <a class="logout" href="/logout">Đăng xuất</a>
</aside>

<main class="main">

<header class="topbar">
    <h1>Quản lý tài khoản</h1>
    <div class="user-info">Quản trị viên: )";

    html << escapeHTML(adminName);

    html << R"(</div>
</header>

<section class="panel">

<h2>Danh sách tài khoản</h2>
<p class="description">
    Tra cứu thông tin tài khoản sinh viên, giảng viên và quản trị viên.
</p>

<form class="search-form" method="GET" action="/admin/accounts">
    <input
        type="text"
        name="q"
        placeholder="Nhập mã tài khoản, tên đăng nhập hoặc mã đối tượng..."
        value=")";

    html << escapeHTML(keyword);

    html << R"("
    >
    <button type="submit">Tìm kiếm</button>
    <a href="/admin/accounts">Làm mới</a>
</form>

<div class="table-wrap">
<table>
<thead>
<tr>
    <th>Mã tài khoản</th>
    <th>Tên đăng nhập</th>
    <th>Vai trò</th>
    <th>Mã sinh viên / giảng viên</th>
    <th>Trạng thái</th>
    <th>Thao tác</th>
</tr>
</thead>
<tbody>
)";

    if (accounts.empty()) {
        html << R"(
<tr>
    <td colspan="5" class="empty">
        Không tìm thấy tài khoản phù hợp.
    </td>
</tr>
)";
    } else {
        for (const auto& account : accounts) {
            string roleName;

            if (account.vaiTro == "SV") {
                roleName = "Sinh viên";
            } else if (account.vaiTro == "GV") {
                roleName = "Giảng viên";
            } else if (account.vaiTro == "ADMIN") {
                roleName = "Quản trị viên";
            } else {
                roleName = account.vaiTro;
            }

            bool active = account.trangThai == "ACTIVE";

            html << "<tr>";

            html << "<td>"
                 << escapeHTML(account.maTaiKhoan)
                 << "</td>";

            html << "<td>"
                 << escapeHTML(account.tenDangNhap)
                 << "</td>";

            html << "<td class='role'>"
                 << escapeHTML(roleName)
                 << "</td>";

            html << "<td>"
                 << (account.maDoiTuong.empty()
                     ? "—"
                     : escapeHTML(account.maDoiTuong))
                 << "</td>";

            html << "<td><span class='status "
                 << (active ? "active-status" : "locked-status")
                 << "'>"
                 << (active ? "Hoạt động" : "Đã khóa")
                 << "</span></td>";

            html << "<td>";

            if (account.vaiTro != "ADMIN") {
                html << "<form method='POST' "
                     << "action='/admin/accounts/toggle'>";

                html << "<input type='hidden' "
                     << "name='maTaiKhoan' value='"
                     << escapeHTML(account.maTaiKhoan)
                     << "'>";

                html << "<input type='hidden' "
                     << "name='trangThai' value='"
                     << (active ? "LOCKED" : "ACTIVE")
                     << "'>";

                html << "<button type='submit' "
                     << "class='action-btn'>"
                     << (active ? "Khóa" : "Mở khóa")
                     << "</button>";

                html << "</form>";
            } else {
                html << "—";
            }

            html << "</td>";
            html << "</tr>";
        }
    }

    html << R"(
</tbody>
</table>
</div>

</section>
</main>
</body>
</html>
)";

    return html.str();
}
