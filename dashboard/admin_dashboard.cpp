
#include "admin_dashboard.h"

#include <sql.h>
#include <sqlext.h>
#include <sstream>
#include <iostream>

using namespace std;

AdminDashboard::AdminDashboard(Database& database)
    : db(database) {
}

static bool getTableCount(
    SQLHDBC connection,
    const char* query,
    int& result
) {
    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!SQL_SUCCEEDED(SQLAllocHandle(
        SQL_HANDLE_STMT, connection, &stmt
    ))) {
        return false;
    }

    SQLRETURN ret = SQLExecDirectA(
        stmt,
        (SQLCHAR*)query,
        SQL_NTS
    );

    if (!SQL_SUCCEEDED(ret)) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    SQLINTEGER count = 0;
    SQLLEN indicator = 0;

    SQLBindCol(
        stmt, 1, SQL_C_SLONG,
        &count, sizeof(count), &indicator
    );

    ret = SQLFetch(stmt);

    if (SQL_SUCCEEDED(ret)) {
        result = count;
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return true;
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);
    return false;
}

bool AdminDashboard::getData(
    AdminDashboardData& data
) {
    SQLHDBC connection = db.getConnectionHandle();

    if (connection == SQL_NULL_HDBC) {
        return false;
    }

    bool ok = true;

    ok &= getTableCount(
        connection,
        "SELECT COUNT(*) FROM dbo.SINH_VIEN",
        data.tongSinhVien
    );

    ok &= getTableCount(
        connection,
        "SELECT COUNT(*) FROM dbo.GIANG_VIEN",
        data.tongGiangVien
    );

    ok &= getTableCount(
        connection,
        "SELECT COUNT(*) FROM dbo.HOC_PHAN",
        data.tongHocPhan
    );

    ok &= getTableCount(
        connection,
        "SELECT COUNT(*) FROM dbo.LOP_HOC_PHAN",
        data.tongLopHocPhan
    );

    if (!ok) {
        return false;
    }

    SQLHSTMT stmt = SQL_NULL_HSTMT;

    if (!SQL_SUCCEEDED(SQLAllocHandle(
        SQL_HANDLE_STMT, connection, &stmt
    ))) {
        return false;
    }

    const char* query =
        "SELECT TOP 1 MaDot, MaHocKy, TinChiToiDa "
        "FROM dbo.DOT_DANG_KY "
        "WHERE CAST(GETDATE() AS DATE) "
        "BETWEEN NgayBatDau AND NgayKetThuc "
        "ORDER BY NgayBatDau DESC";

    SQLRETURN ret = SQLExecDirectA(
        stmt, (SQLCHAR*)query, SQL_NTS
    );

    if (!SQL_SUCCEEDED(ret)) {
        SQLFreeHandle(SQL_HANDLE_STMT, stmt);
        return false;
    }

    char maDot[100] = {};
    char maHocKy[100] = {};
    SQLINTEGER gioiHan = 0;

    SQLLEN lenDot = 0;
    SQLLEN lenHocKy = 0;
    SQLLEN lenGioiHan = 0;

    SQLBindCol(
        stmt, 1, SQL_C_CHAR,
        maDot, sizeof(maDot), &lenDot
    );

    SQLBindCol(
        stmt, 2, SQL_C_CHAR,
        maHocKy, sizeof(maHocKy), &lenHocKy
    );

    SQLBindCol(
        stmt, 3, SQL_C_SLONG,
        &gioiHan, sizeof(gioiHan), &lenGioiHan
    );

    ret = SQLFetch(stmt);

    if (ret == SQL_SUCCESS ||
        ret == SQL_SUCCESS_WITH_INFO) {

        data.maDotDangKy = maDot;
        data.maHocKy = maHocKy;
        data.gioiHanTinChi = gioiHan;
    }

    SQLFreeHandle(SQL_HANDLE_STMT, stmt);

    return true;
}

string AdminDashboard::renderHTML(
    const User& user,
    const AdminDashboardData& data
) {
    ostringstream html;

    html << R"(
<!DOCTYPE html>
<html lang="vi">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>UniSlot - Quản trị viên</title>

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
    text-transform: uppercase;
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

.main {
    margin-left: 245px;
    padding: 30px 36px;
}

.topbar {
    display: flex;
    justify-content: space-between;
    align-items: center;
    margin-bottom: 35px;
}

.topbar h1 {
    font-size: 25px;
}

.user-info {
    background: white;
    padding: 12px 18px;
    border-radius: 10px;
    box-shadow: 0 2px 8px #0000000a;
}

.welcome {
    margin-bottom: 28px;
}

.welcome h2 {
    font-size: 23px;
    margin-bottom: 8px;
}

.welcome p {
    color: #64748b;
}

.cards {
    display: grid;
    grid-template-columns: repeat(4, minmax(0, 1fr));
    gap: 18px;
}

.card {
    background: white;
    border-radius: 13px;
    padding: 24px;
    box-shadow: 0 3px 12px #00000008;
}

.card p {
    color: #64748b;
    font-size: 14px;
}

.card h2 {
    font-size: 30px;
    margin-top: 15px;
    color: #1d4ed8;
}

.section {
    background: white;
    border-radius: 13px;
    padding: 25px;
    margin-top: 25px;
    box-shadow: 0 3px 12px #00000008;
}

.section h3 {
    margin-bottom: 18px;
}

.info-row {
    padding: 14px 0;
    border-bottom: 1px solid #edf0f5;
    display: flex;
    justify-content: space-between;
    gap: 12px;
}

.info-row:last-child {
    border: none;
}

.status {
    color: #15803d;
    background: #dcfce7;
    padding: 5px 12px;
    border-radius: 20px;
    font-size: 13px;
}

.logout {
    display: block;
    margin-top: 35px;
    color: #fecaca !important;
}

@media(max-width: 950px) {
    .cards {
        grid-template-columns: repeat(2, 1fr);
    }
}

@media(max-width: 650px) {
    .sidebar {
        position: static;
        width: 100%;
        height: auto;
    }

    .main {
        margin-left: 0;
        padding: 20px;
    }

    .cards {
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
        <a class="active" href="/admin">Tổng quan</a>
        <a href="/admin/accounts">Quản lý tài khoản</a>
        <a href="/admin/courses">Quản lý học phần</a>
        <a href="/admin/classes">Quản lý lớp học phần</a>
        <a href="/admin/registration-periods">Đợt đăng ký</a>
    </nav>

    <a class="logout" href="/logout">Đăng xuất</a>
</aside>

<main class="main">
    <header class="topbar">
        <h1>Tổng quan hệ thống</h1>
        <div class="user-info">Quản trị viên: )";

    html << user.tenDangNhap;

    html << R"(</div>
    </header>

    <section class="welcome">
        <h2>Chào mừng đến với UniSlot!</h2>
        <p>Quản lý và giám sát hệ thống đăng ký học phần.</p>
    </section>

    <section class="cards">
)";

    html << "<div class='card'><p>Tổng sinh viên</p><h2>"
         << data.tongSinhVien << "</h2></div>";

    html << "<div class='card'><p>Tổng giảng viên</p><h2>"
         << data.tongGiangVien << "</h2></div>";

    html << "<div class='card'><p>Tổng học phần</p><h2>"
         << data.tongHocPhan << "</h2></div>";

    html << "<div class='card'><p>Tổng lớp học phần</p><h2>"
         << data.tongLopHocPhan << "</h2></div>";

    html << R"(
    </section>

    <section class="section">
        <h3>Thông tin đợt đăng ký hiện tại</h3>
)";

    if (data.maDotDangKy.empty()) {
        html << "<div class='info-row'><span>Trạng thái</span>"
             << "<span>Hiện không có đợt đăng ký</span></div>";
    } else {
        html << "<div class='info-row'><span>Mã đợt đăng ký</span><strong>"
             << data.maDotDangKy << "</strong></div>";

        html << "<div class='info-row'><span>Học kỳ</span><strong>"
             << data.maHocKy << "</strong></div>";

        html << "<div class='info-row'><span>Giới hạn tín chỉ</span><strong>"
             << data.gioiHanTinChi << "</strong></div>";

        html << "<div class='info-row'><span>Trạng thái</span>"
             << "<span class='status'>Đang diễn ra</span></div>";
    }

    html << R"(
    </section>

</main>
</body>
</html>
)";

    return html.str();
}
