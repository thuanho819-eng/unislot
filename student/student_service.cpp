#include "student_service.h"
#include "db.h"

#include <cctype>

namespace {
    const std::string NDASH = "–";

    std::string trim(const std::string& s) {
        size_t a = s.find_first_not_of(" \t\r\n");
        if (a == std::string::npos) return "";
        size_t b = s.find_last_not_of(" \t\r\n");
        return s.substr(a, b - a + 1);
    }

    // Cot chung khi doc thong tin lop (8 cot)
    const char* CLASS_COLUMNS =
        "L.MaLHP, L.MaHP, HP.TenHP, HP.SoTinChi, GV.HoTen, K.TenKhoa, "
        "L.MaDot, L.SiSoHienTai, L.SiSoToiDa ";

    const char* CLASS_JOINS =
        "FROM dbo.LOP_HOC_PHAN L "
        "JOIN dbo.HOC_PHAN HP ON HP.MaHP = L.MaHP "
        "JOIN dbo.KHOA K ON K.MaKhoa = HP.MaKhoa "
        "LEFT JOIN dbo.GIANG_VIEN GV ON GV.MaGV = L.MaGV ";

    void readClass(SqlQuery& q, ClassInfo& c) {
        c.maLHP = q.get(1);
        c.maHP = q.get(2);
        c.tenHP = q.get(3);
        c.soTinChi = q.getInt(4);
        c.tenGV = q.get(5);
        c.tenKhoa = q.get(6);
        c.maDot = q.get(7);
        c.siSoHienTai = q.getInt(8);
        c.siSoToiDa = q.getInt(9);
    }

    // Doan T-SQL: ghi nhan dang ky cho @sv vao lop @lhp
    // (da giu cho truoc do). Dung lai dong cu neu tung huy.
    const char* SQL_GHI_DANG_KY =
        "IF EXISTS (SELECT 1 FROM dbo.DANG_KY_HOC_PHAN WHERE MaSV = @sv AND MaLHP = @lhp) "
        "    UPDATE dbo.DANG_KY_HOC_PHAN SET TrangThai = @dk, NgayDangKy = SYSDATETIME() "
        "    WHERE MaSV = @sv AND MaLHP = @lhp; "
        "ELSE "
        "    INSERT INTO dbo.DANG_KY_HOC_PHAN (TrangThai, MaSV, MaLHP) VALUES (@dk, @sv, @lhp); "
        "UPDATE dbo.DANH_SACH_CHO SET TrangThai = @huy "
        "WHERE MaSV = @sv AND MaLHP = @lhp AND TrangThai = @cho; ";

    // Doan T-SQL: tra cho cua lop @old va chuyen nguoi dau danh sach cho vao
    const char* SQL_TRA_CHO_VA_CHUYEN =
        "UPDATE dbo.LOP_HOC_PHAN SET SiSoHienTai = SiSoHienTai - 1 "
        "WHERE MaLHP = @old AND SiSoHienTai > 0; "
        "DECLARE @maCho INT, @next VARCHAR(20); "
        "SELECT TOP 1 @maCho = MaCho, @next = MaSV "
        "FROM dbo.DANH_SACH_CHO WITH (UPDLOCK, HOLDLOCK) "
        "WHERE MaLHP = @old AND TrangThai = @cho "
        "ORDER BY ThuTuCho, ThoiDiemVao; "
        "IF @next IS NOT NULL "
        "BEGIN "
        "    UPDATE dbo.DANH_SACH_CHO SET TrangThai = @chuyen WHERE MaCho = @maCho; "
        "    IF EXISTS (SELECT 1 FROM dbo.DANG_KY_HOC_PHAN WHERE MaSV = @next AND MaLHP = @old) "
        "        UPDATE dbo.DANG_KY_HOC_PHAN SET TrangThai = @dk, NgayDangKy = SYSDATETIME() "
        "        WHERE MaSV = @next AND MaLHP = @old; "
        "    ELSE "
        "        INSERT INTO dbo.DANG_KY_HOC_PHAN (TrangThai, MaSV, MaLHP) VALUES (@dk, @next, @old); "
        "    UPDATE dbo.LOP_HOC_PHAN SET SiSoHienTai = SiSoHienTai + 1 WHERE MaLHP = @old; "
        "END ";
}

// ---------------- Tien ich hien thi ----------------

std::string tenThu(int thu) {
    if (thu == 8) return "Chủ nhật";
    return "Thứ " + std::to_string(thu);
}

std::string lichNgan(const std::vector<Session>& lich) {
    std::string out;
    for (const auto& s : lich) {
        if (!out.empty()) out += "; ";
        out += (s.thu == 8 ? std::string("CN") : "T" + std::to_string(s.thu)) +
               " • " + std::to_string(s.tietBD) + NDASH + std::to_string(s.tietKT) +
               " • " + s.phong;
    }
    return out.empty() ? "Chưa xếp lịch" : out;
}

std::string lichDai(const std::vector<Session>& lich) {
    std::string out;
    for (const auto& s : lich) {
        if (!out.empty()) out += "; ";
        out += tenThu(s.thu) + ", tiết " + std::to_string(s.tietBD) + NDASH +
               std::to_string(s.tietKT);
    }
    return out.empty() ? "Chưa xếp lịch" : out;
}

// ---------------- StudentService ----------------

StudentService::StudentService(Database& database) : db(database) {}

std::vector<Session> StudentService::loadSessions(const std::string& maLHP) {
    std::vector<Session> out;
    SqlQuery q(db,
        "SELECT Thu, TietBD, TietKT, Phong FROM dbo.LICH_HOC "
        "WHERE MaLHP = ? ORDER BY Thu, TietBD");
    q.bind(maLHP);
    if (!q.exec()) return out;
    while (q.next()) {
        Session s;
        s.thu = q.getInt(1);
        s.tietBD = q.getInt(2);
        s.tietKT = q.getInt(3);
        s.phong = q.get(4);
        out.push_back(s);
    }
    return out;
}

bool StudentService::getStudent(const std::string& maSV, StudentInfo& info) {
    SqlQuery q(db,
        "SELECT SV.MaSV, SV.HoTen, K.TenKhoa FROM dbo.SINH_VIEN SV "
        "JOIN dbo.KHOA K ON K.MaKhoa = SV.MaKhoa WHERE SV.MaSV = ?");
    q.bind(maSV);
    if (!q.exec() || !q.next()) return false;
    info.maSV = q.get(1);
    info.hoTen = q.get(2);
    info.tenKhoa = q.get(3);
    return true;
}

Period StudentService::currentPeriod() {
    Period p;
    // Uu tien dot dang mo va con trong thoi gian; neu khong co thi lay dot moi nhat
    SqlQuery q(db,
        "SELECT TOP 1 D.MaDot, CONVERT(VARCHAR(10), D.NgayBatDau, 103), "
        "CONVERT(VARCHAR(10), D.NgayKetThuc, 103), D.TrangThai, D.TinChiToiDa, "
        "D.MaHocKy, HK.TenHocKy, HK.NamHoc, "
        "CASE WHEN D.TrangThai = ? AND CAST(GETDATE() AS DATE) "
        "     BETWEEN D.NgayBatDau AND D.NgayKetThuc THEN 1 ELSE 0 END AS DangMo "
        "FROM dbo.DOT_DANG_KY D JOIN dbo.HOC_KY HK ON HK.MaHocKy = D.MaHocKy "
        "ORDER BY DangMo DESC, D.NgayBatDau DESC");
    q.bind(TrangThai::DANG_MO);
    if (!q.exec() || !q.next()) return p;
    p.found = true;
    p.maDot = q.get(1);
    p.tuNgay = q.get(2);
    p.denNgay = q.get(3);
    p.trangThai = q.get(4);
    p.tinChiToiDa = q.getInt(5);
    p.maHocKy = q.get(6);
    p.tenHocKy = q.get(7);
    p.namHoc = q.get(8);
    p.dangMo = q.getInt(9) == 1;
    return p;
}

std::vector<std::pair<std::string, std::string>> StudentService::listSemesters() {
    std::vector<std::pair<std::string, std::string>> out;
    SqlQuery q(db, "SELECT MaHocKy, TenHocKy, NamHoc FROM dbo.HOC_KY ORDER BY MaHocKy");
    if (!q.exec()) return out;
    while (q.next()) {
        std::string ma = q.get(1);
        std::string ten = q.get(2);
        std::string nam = q.get(3);
        // "Học kỳ 1" -> "HK1"
        std::string ngan = ten;
        size_t pos = ten.rfind(' ');
        if (pos != std::string::npos) ngan = "HK" + ten.substr(pos + 1);
        out.push_back({ma, ngan + " • " + nam});
    }
    return out;
}

std::vector<ClassInfo> StudentService::searchClasses(const std::string& keyword,
                                                     const std::string& maHocKy,
                                                     const std::string& statusFilter) {
    std::vector<ClassInfo> out;
    std::string kw = trim(keyword);

    std::string sql = std::string("SELECT ") + CLASS_COLUMNS + CLASS_JOINS +
        "JOIN dbo.DOT_DANG_KY D ON D.MaDot = L.MaDot "
        "WHERE (? = '' OR D.MaHocKy = ?) "
        "AND (? = '' OR L.MaLHP LIKE ? OR L.MaHP LIKE ? OR HP.TenHP LIKE ?) ";

    if (statusFilter == "con") sql += "AND L.SiSoHienTai < L.SiSoToiDa ";
    if (statusFilter == "day") sql += "AND L.SiSoHienTai >= L.SiSoToiDa ";
    sql += "ORDER BY L.MaHP, L.MaLHP";

    std::string like = "%" + kw + "%";
    SqlQuery q(db, sql);
    q.bind(maHocKy).bind(maHocKy).bind(kw).bind(like).bind(like).bind(like);
    if (!q.exec()) return out;
    while (q.next()) {
        ClassInfo c;
        readClass(q, c);
        out.push_back(c);
    }
    for (auto& c : out) c.lich = loadSessions(c.maLHP);
    return out;
}

bool StudentService::getClass(const std::string& maLHP, ClassInfo& info) {
    SqlQuery q(db, std::string("SELECT ") + CLASS_COLUMNS + CLASS_JOINS +
                   "WHERE L.MaLHP = ?");
    q.bind(maLHP);
    if (!q.exec() || !q.next()) return false;
    readClass(q, info);
    info.lich = loadSessions(info.maLHP);
    return true;
}

std::vector<ClassInfo> StudentService::sameCourseClasses(const std::string& maLHP) {
    std::vector<ClassInfo> out;
    SqlQuery q(db, std::string("SELECT ") + CLASS_COLUMNS + CLASS_JOINS +
        "WHERE L.MaHP = (SELECT MaHP FROM dbo.LOP_HOC_PHAN WHERE MaLHP = ?) "
        "AND L.MaDot = (SELECT MaDot FROM dbo.LOP_HOC_PHAN WHERE MaLHP = ?) "
        "AND L.MaLHP <> ? ORDER BY L.MaLHP");
    q.bind(maLHP).bind(maLHP).bind(maLHP);
    if (!q.exec()) return out;
    while (q.next()) {
        ClassInfo c;
        readClass(q, c);
        out.push_back(c);
    }
    for (auto& c : out) c.lich = loadSessions(c.maLHP);
    return out;
}

int StudentService::waitingCount(const std::string& maLHP) {
    SqlQuery q(db, "SELECT COUNT(*) FROM dbo.DANH_SACH_CHO WHERE MaLHP = ? AND TrangThai = ?");
    q.bind(maLHP).bind(TrangThai::DANG_CHO);
    if (!q.exec() || !q.next()) return 0;
    return q.getInt(1);
}

std::vector<ClassInfo> StudentService::registered(const std::string& maSV) {
    std::vector<ClassInfo> out;
    SqlQuery q(db, std::string("SELECT ") + CLASS_COLUMNS +
        ", CONVERT(VARCHAR(10), DK.NgayDangKy, 103) + ' ' + CONVERT(VARCHAR(5), DK.NgayDangKy, 108), "
        "DK.TrangThai " + CLASS_JOINS +
        "JOIN dbo.DANG_KY_HOC_PHAN DK ON DK.MaLHP = L.MaLHP "
        "WHERE DK.MaSV = ? AND DK.TrangThai = ? ORDER BY DK.NgayDangKy DESC");
    q.bind(maSV).bind(TrangThai::DA_DANG_KY);
    if (!q.exec()) return out;
    while (q.next()) {
        ClassInfo c;
        readClass(q, c);
        c.ngay = q.get(10);
        c.trangThai = q.get(11);
        out.push_back(c);
    }
    for (auto& c : out) c.lich = loadSessions(c.maLHP);
    return out;
}

std::vector<ClassInfo> StudentService::waiting(const std::string& maSV) {
    std::vector<ClassInfo> out;
    // Thu tu cho = vi tri hien tai trong nhung nguoi con "Dang cho" cua lop
    SqlQuery q(db, std::string("SELECT ") + CLASS_COLUMNS +
        ", CONVERT(VARCHAR(10), C.ThoiDiemVao, 103) + ' ' + CONVERT(VARCHAR(5), C.ThoiDiemVao, 108), "
        "C.ViTri " + CLASS_JOINS +
        "JOIN (SELECT MaSV, MaLHP, ThoiDiemVao, "
        "      ROW_NUMBER() OVER (PARTITION BY MaLHP ORDER BY ThuTuCho, ThoiDiemVao) AS ViTri "
        "      FROM dbo.DANH_SACH_CHO WHERE TrangThai = ?) C ON C.MaLHP = L.MaLHP "
        "WHERE C.MaSV = ? ORDER BY C.ThoiDiemVao");
    q.bind(TrangThai::DANG_CHO).bind(maSV);
    if (!q.exec()) return out;
    while (q.next()) {
        ClassInfo c;
        readClass(q, c);
        c.ngay = q.get(10);
        c.thuTuCho = q.getInt(11);
        c.trangThai = TrangThai::DANG_CHO;
        out.push_back(c);
    }
    for (auto& c : out) c.lich = loadSessions(c.maLHP);
    return out;
}

std::vector<ClassInfo> StudentService::cancelled(const std::string& maSV) {
    std::vector<ClassInfo> out;
    SqlQuery q(db, std::string("SELECT ") + CLASS_COLUMNS +
        ", CONVERT(VARCHAR(10), X.Ngay, 103) + ' ' + CONVERT(VARCHAR(5), X.Ngay, 108), X.Loai " +
        CLASS_JOINS +
        "JOIN (SELECT MaLHP, NgayDangKy AS Ngay, 'DK' AS Loai "
        "      FROM dbo.DANG_KY_HOC_PHAN WHERE MaSV = ? AND TrangThai = ? "
        "      UNION ALL "
        "      SELECT MaLHP, ThoiDiemVao, 'CHO' "
        "      FROM dbo.DANH_SACH_CHO WHERE MaSV = ? AND TrangThai = ?) X "
        "ON X.MaLHP = L.MaLHP ORDER BY X.Ngay DESC");
    q.bind(maSV).bind(TrangThai::DA_HUY).bind(maSV).bind(TrangThai::DA_HUY);
    if (!q.exec()) return out;
    while (q.next()) {
        ClassInfo c;
        readClass(q, c);
        c.ngay = q.get(10);
        c.trangThai = q.get(11) == "DK" ? "Đã hủy đăng ký" : "Rời danh sách chờ";
        out.push_back(c);
    }
    return out;
}

CheckResult StudentService::check(const std::string& maSV, const std::string& maLHP,
                                  const std::string& excludeLHP) {
    CheckResult r;

    // 1. Lop co ton tai va dot dang ky con mo khong
    SqlQuery q1(db,
        "SELECT L.MaHP, HP.SoTinChi, L.SiSoHienTai, L.SiSoToiDa, L.MaDot, D.TinChiToiDa, "
        "CASE WHEN D.TrangThai = ? AND L.TrangThai = ? "
        "     AND CAST(GETDATE() AS DATE) BETWEEN D.NgayBatDau AND D.NgayKetThuc "
        "     THEN 1 ELSE 0 END "
        "FROM dbo.LOP_HOC_PHAN L "
        "JOIN dbo.HOC_PHAN HP ON HP.MaHP = L.MaHP "
        "JOIN dbo.DOT_DANG_KY D ON D.MaDot = L.MaDot "
        "WHERE L.MaLHP = ?");
    q1.bind(TrangThai::DANG_MO).bind(TrangThai::DANG_MO).bind(maLHP);
    if (!q1.exec() || !q1.next()) {
        r.issues.push_back({"Không tìm thấy lớp", "Lớp học phần " + maLHP + " không tồn tại.", false});
        r.tienQuyetOk = r.lichOk = r.tinChiOk = false;
        return r;
    }
    r.lopTonTai = true;
    std::string maHP = q1.get(1);
    int soTinChi = q1.getInt(2);
    int siSo = q1.getInt(3);
    int siSoToiDa = q1.getInt(4);
    std::string maDot = q1.get(5);
    int tinChiToiDa = q1.getInt(6);
    bool dangMo = q1.getInt(7) == 1;
    r.tinChiToiDa = tinChiToiDa;

    if (!dangMo) {
        r.issues.push_back({"Ngoài thời gian đăng ký",
            "Đợt " + maDot + " hiện không mở đăng ký cho lớp này.", false});
    }

    // 2. Da dang ky chinh lop nay
    {
        SqlQuery q(db,
            "SELECT COUNT(*) FROM dbo.DANG_KY_HOC_PHAN "
            "WHERE MaSV = ? AND MaLHP = ? AND TrangThai = ?");
        q.bind(maSV).bind(maLHP).bind(TrangThai::DA_DANG_KY);
        if (q.exec() && q.next() && q.getInt(1) > 0) {
            r.issues.push_back({"Đã đăng ký", "Bạn đã đăng ký lớp " + maLHP + " rồi.", false});
        }
    }

    // 3. Da dang ky lop khac cung hoc phan
    {
        SqlQuery q(db,
            "SELECT TOP 1 DK.MaLHP FROM dbo.DANG_KY_HOC_PHAN DK "
            "JOIN dbo.LOP_HOC_PHAN L ON L.MaLHP = DK.MaLHP "
            "WHERE DK.MaSV = ? AND DK.TrangThai = ? AND L.MaHP = ? "
            "AND DK.MaLHP <> ? AND DK.MaLHP <> ?");
        q.bind(maSV).bind(TrangThai::DA_DANG_KY).bind(maHP).bind(maLHP).bind(excludeLHP);
        if (q.exec() && q.next()) {
            r.issues.push_back({"Trùng học phần",
                "Bạn đã đăng ký học phần " + maHP + " ở lớp " + q.get(1) +
                ". Dùng chức năng Đổi lớp nếu muốn chuyển lớp.", false});
        }
    }

    // 4. Dang o trong danh sach cho cua lop nay
    {
        SqlQuery q(db,
            "SELECT COUNT(*) FROM dbo.DANH_SACH_CHO "
            "WHERE MaSV = ? AND MaLHP = ? AND TrangThai = ?");
        q.bind(maSV).bind(maLHP).bind(TrangThai::DANG_CHO);
        if (q.exec() && q.next() && q.getInt(1) > 0) {
            r.issues.push_back({"Đang chờ", "Bạn đang trong danh sách chờ của lớp " + maLHP + ".", false});
        }
    }

    // 5. Tien quyet
    {
        SqlQuery q(db,
            "SELECT T.MaHPTienQuyet FROM dbo.TIEN_QUYET T "
            "WHERE T.MaHP = ? AND NOT EXISTS ("
            "  SELECT 1 FROM dbo.KET_QUA_HOC_TAP K "
            "  WHERE K.MaSV = ? AND K.MaHP = T.MaHPTienQuyet AND K.KetQua = ?)");
        q.bind(maHP).bind(maSV).bind(TrangThai::DAT);
        std::string thieu;
        if (q.exec()) {
            while (q.next()) {
                if (!thieu.empty()) thieu += ", ";
                thieu += q.get(1);
            }
        }
        if (!thieu.empty()) {
            r.tienQuyetOk = false;
            r.issues.push_back({"Thiếu tiên quyết",
                "Chưa hoàn thành học phần tiên quyết " + thieu, false});
        }
    }

    // 6. Trung lich voi lop da dang ky
    {
        SqlQuery q(db,
            "SELECT TOP 1 LO.Thu, LO.TietBD, LO.TietKT, DK.MaLHP "
            "FROM dbo.LICH_HOC LN "
            "JOIN dbo.LICH_HOC LO ON LO.Thu = LN.Thu "
            "     AND LN.TietBD <= LO.TietKT AND LO.TietBD <= LN.TietKT "
            "JOIN dbo.DANG_KY_HOC_PHAN DK ON DK.MaLHP = LO.MaLHP "
            "WHERE LN.MaLHP = ? AND DK.MaSV = ? AND DK.TrangThai = ? "
            "AND DK.MaLHP <> ? AND DK.MaLHP <> ?");
        q.bind(maLHP).bind(maSV).bind(TrangThai::DA_DANG_KY).bind(maLHP).bind(excludeLHP);
        if (q.exec() && q.next()) {
            int thu = q.getInt(1);
            int bd = q.getInt(2);
            int kt = q.getInt(3);
            std::string lop = q.get(4);
            r.lichOk = false;
            r.issues.push_back({"Trùng lịch học",
                "Trùng " + tenThu(thu) + ", tiết " + std::to_string(bd) + NDASH +
                std::to_string(kt) + " với lớp " + lop + " đã đăng ký", false});
        }
    }

    // 7. Tin chi toi da cua dot
    {
        SqlQuery q(db,
            "SELECT ISNULL(SUM(HP.SoTinChi), 0) FROM dbo.DANG_KY_HOC_PHAN DK "
            "JOIN dbo.LOP_HOC_PHAN L ON L.MaLHP = DK.MaLHP "
            "JOIN dbo.HOC_PHAN HP ON HP.MaHP = L.MaHP "
            "WHERE DK.MaSV = ? AND DK.TrangThai = ? AND L.MaDot = ? "
            "AND DK.MaLHP <> ? AND DK.MaLHP <> ?");
        q.bind(maSV).bind(TrangThai::DA_DANG_KY).bind(maDot).bind(excludeLHP).bind(maLHP);
        int daCo = 0;
        if (q.exec() && q.next()) daCo = q.getInt(1);
        r.tinChiSau = daCo + soTinChi;
        if (r.tinChiSau > tinChiToiDa) {
            r.tinChiOk = false;
            r.issues.push_back({"Vượt tín chỉ",
                "Vượt giới hạn tối đa " + std::to_string(tinChiToiDa) +
                " tín chỉ của đợt " + maDot + " (sau khi đăng ký: " +
                std::to_string(r.tinChiSau) + " tín chỉ)", false});
        }
    }

    // 8. Lop da day
    if (siSo >= siSoToiDa) {
        r.lopDay = true;
        r.issues.push_back({"Lớp đã đầy",
            "Lớp đã đủ sĩ số (" + std::to_string(siSo) + "/" + std::to_string(siSoToiDa) +
            "), không thể đăng ký trực tiếp", true});
    }

    return r;
}

bool StudentService::registerClass(const std::string& maSV, const std::string& maLHP,
                                   CheckResult& result) {
    result = check(maSV, maLHP);
    if (!result.ok()) return false;

    std::string sql =
        "SET NOCOUNT ON; SET XACT_ABORT ON; "
        "DECLARE @sv VARCHAR(20) = ?, @lhp VARCHAR(20) = ?, "
        "        @dk NVARCHAR(30) = ?, @huy NVARCHAR(30) = ?, @cho NVARCHAR(30) = ?; "
        "BEGIN TRAN; "
        "UPDATE dbo.LOP_HOC_PHAN SET SiSoHienTai = SiSoHienTai + 1 "
        "WHERE MaLHP = @lhp AND SiSoHienTai < SiSoToiDa; "
        "IF @@ROWCOUNT = 0 BEGIN ROLLBACK; SELECT 0; RETURN; END; " +
        std::string(SQL_GHI_DANG_KY) +
        "COMMIT; SELECT 1;";

    SqlQuery q(db, sql);
    q.bind(maSV).bind(maLHP).bind(TrangThai::DA_DANG_KY)
     .bind(TrangThai::DA_HUY).bind(TrangThai::DANG_CHO);

    if (!q.exec() || !q.next()) {
        result.issues.push_back({"Lỗi hệ thống", "Không ghi được đăng ký: " + q.error(), false});
        return false;
    }

    if (q.getInt(1) != 1) {
        // Co nguoi vua lay cho cuoi cung
        result.lopDay = true;
        result.issues.push_back({"Lớp đã đầy", "Lớp vừa đủ sĩ số, không thể đăng ký trực tiếp", true});
        return false;
    }

    return true;
}

bool StudentService::joinWaitlist(const std::string& maSV, const std::string& maLHP,
                                  CheckResult& result, int& viTri) {
    result = check(maSV, maLHP);
    viTri = 0;

    if (!result.lopDay) {
        if (result.ok()) {
            result.issues.push_back({"Lớp còn chỗ",
                "Lớp " + maLHP + " vẫn còn chỗ, bạn có thể đăng ký trực tiếp.", false});
        }
        return false;
    }

    if (!result.onlyFull()) return false;

    SqlQuery q(db,
        "SET NOCOUNT ON; SET XACT_ABORT ON; "
        "DECLARE @sv VARCHAR(20) = ?, @lhp VARCHAR(20) = ?, @cho NVARCHAR(30) = ?; "
        "BEGIN TRAN; "
        "DECLARE @thuTu INT = (SELECT ISNULL(MAX(ThuTuCho), 0) + 1 "
        "    FROM dbo.DANH_SACH_CHO WITH (UPDLOCK, HOLDLOCK) WHERE MaLHP = @lhp); "
        "IF EXISTS (SELECT 1 FROM dbo.DANH_SACH_CHO WHERE MaSV = @sv AND MaLHP = @lhp) "
        "    UPDATE dbo.DANH_SACH_CHO SET ThuTuCho = @thuTu, ThoiDiemVao = SYSDATETIME(), "
        "    TrangThai = @cho WHERE MaSV = @sv AND MaLHP = @lhp; "
        "ELSE "
        "    INSERT INTO dbo.DANH_SACH_CHO (ThuTuCho, TrangThai, MaSV, MaLHP) "
        "    VALUES (@thuTu, @cho, @sv, @lhp); "
        "COMMIT; "
        "SELECT COUNT(*) FROM dbo.DANH_SACH_CHO "
        "WHERE MaLHP = @lhp AND TrangThai = @cho AND ThuTuCho <= @thuTu;");
    q.bind(maSV).bind(maLHP).bind(TrangThai::DANG_CHO);

    if (!q.exec() || !q.next()) {
        result.issues.push_back({"Lỗi hệ thống", "Không thêm được vào danh sách chờ: " + q.error(), false});
        return false;
    }

    viTri = q.getInt(1);
    return true;
}

bool StudentService::cancelClass(const std::string& maSV, const std::string& maLHP,
                                 std::string& svDuocChuyen) {
    svDuocChuyen.clear();

    std::string sql =
        "SET NOCOUNT ON; SET XACT_ABORT ON; "
        "DECLARE @sv VARCHAR(20) = ?, @old VARCHAR(20) = ?, @dk NVARCHAR(30) = ?, "
        "        @huy NVARCHAR(30) = ?, @cho NVARCHAR(30) = ?, @chuyen NVARCHAR(30) = ?; "
        "BEGIN TRAN; "
        "UPDATE dbo.DANG_KY_HOC_PHAN SET TrangThai = @huy, NgayDangKy = SYSDATETIME() "
        "WHERE MaSV = @sv AND MaLHP = @old AND TrangThai = @dk; "
        "IF @@ROWCOUNT = 0 BEGIN ROLLBACK; SELECT 0, CAST(NULL AS VARCHAR(20)); RETURN; END; " +
        std::string(SQL_TRA_CHO_VA_CHUYEN) +
        "COMMIT; SELECT 1, @next;";

    SqlQuery q(db, sql);
    q.bind(maSV).bind(maLHP).bind(TrangThai::DA_DANG_KY).bind(TrangThai::DA_HUY)
     .bind(TrangThai::DANG_CHO).bind(TrangThai::DA_CHUYEN);

    if (!q.exec() || !q.next()) return false;
    if (q.getInt(1) != 1) return false;
    svDuocChuyen = q.get(2);
    return true;
}

bool StudentService::changeClass(const std::string& maSV, const std::string& oldLHP,
                                 const std::string& newLHP, CheckResult& result,
                                 std::string& svDuocChuyen) {
    svDuocChuyen.clear();

    ClassInfo oldInfo, newInfo;
    if (!getClass(oldLHP, oldInfo) || !getClass(newLHP, newInfo) ||
        oldInfo.maHP != newInfo.maHP || oldLHP == newLHP) {
        result = CheckResult();
        result.issues.push_back({"Lớp không hợp lệ",
            "Chỉ được đổi sang một lớp khác của cùng học phần.", false});
        return false;
    }

    // Kiem tra lop moi, bo qua lop cu (khong tinh trung lich, tin chi, trung hoc phan)
    result = check(maSV, newLHP, oldLHP);
    if (!result.ok()) return false;

    std::string sql =
        "SET NOCOUNT ON; SET XACT_ABORT ON; "
        "DECLARE @sv VARCHAR(20) = ?, @old VARCHAR(20) = ?, @lhp VARCHAR(20) = ?, "
        "        @dk NVARCHAR(30) = ?, @huy NVARCHAR(30) = ?, @cho NVARCHAR(30) = ?, "
        "        @chuyen NVARCHAR(30) = ?; "
        "BEGIN TRAN; "
        "UPDATE dbo.LOP_HOC_PHAN SET SiSoHienTai = SiSoHienTai + 1 "
        "WHERE MaLHP = @lhp AND SiSoHienTai < SiSoToiDa; "
        "IF @@ROWCOUNT = 0 BEGIN ROLLBACK; SELECT 0, CAST(NULL AS VARCHAR(20)); RETURN; END; "
        "UPDATE dbo.DANG_KY_HOC_PHAN SET TrangThai = @huy, NgayDangKy = SYSDATETIME() "
        "WHERE MaSV = @sv AND MaLHP = @old AND TrangThai = @dk; "
        "IF @@ROWCOUNT = 0 BEGIN ROLLBACK; SELECT -1, CAST(NULL AS VARCHAR(20)); RETURN; END; " +
        std::string(SQL_GHI_DANG_KY) +
        std::string(SQL_TRA_CHO_VA_CHUYEN) +
        "COMMIT; SELECT 1, @next;";

    SqlQuery q(db, sql);
    q.bind(maSV).bind(oldLHP).bind(newLHP).bind(TrangThai::DA_DANG_KY)
     .bind(TrangThai::DA_HUY).bind(TrangThai::DANG_CHO).bind(TrangThai::DA_CHUYEN);

    if (!q.exec() || !q.next()) {
        result.issues.push_back({"Lỗi hệ thống", "Không đổi được lớp: " + q.error(), false});
        return false;
    }

    int kq = q.getInt(1);
    if (kq == 0) {
        result.lopDay = true;
        result.issues.push_back({"Lớp đã đầy", "Lớp " + newLHP + " vừa đủ sĩ số.", true});
        return false;
    }
    if (kq != 1) {
        result.issues.push_back({"Không đổi được", "Bạn chưa đăng ký lớp " + oldLHP + ".", false});
        return false;
    }

    svDuocChuyen = q.get(2);
    return true;
}
