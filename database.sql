

-- =====================================================
-- PROJECT: UniSlot
-- FILE: database.sql
-- DATABASE: UniSlot
-- SQL SERVER
-- =====================================================

-- 1. TAO DATABASE
IF DB_ID(N'UniSlot') IS NULL
BEGIN
    CREATE DATABASE UniSlot;
END
GO

USE UniSlot;
GO

-- =====================================================
-- 2. TAO BANG KHOA
-- =====================================================

IF OBJECT_ID('KHOA', 'U') IS NULL
BEGIN
    CREATE TABLE KHOA
    (
        MaKhoa VARCHAR(10) PRIMARY KEY,
        TenKhoa NVARCHAR(100) NOT NULL
    );
END
GO

-- =====================================================
-- 3. TAO BANG VAI_TRO
-- =====================================================

IF OBJECT_ID('VAI_TRO', 'U') IS NULL
BEGIN
    CREATE TABLE VAI_TRO
    (
        MaVaiTro VARCHAR(10) PRIMARY KEY,
        TenVaiTro NVARCHAR(50) NOT NULL,
        MoTa NVARCHAR(255)
    );
END
GO

-- =====================================================
-- 4. TAO BANG SINH_VIEN
-- =====================================================

IF OBJECT_ID('SINH_VIEN', 'U') IS NULL
BEGIN
    CREATE TABLE SINH_VIEN
    (
        MaSV VARCHAR(20) PRIMARY KEY,
        HoTen NVARCHAR(100) NOT NULL,
        Email VARCHAR(100) UNIQUE NOT NULL,

        MaKhoa VARCHAR(10) NOT NULL,

        CONSTRAINT FK_SINHVIEN_KHOA
        FOREIGN KEY (MaKhoa)
        REFERENCES KHOA(MaKhoa)
    );
END
GO

-- =====================================================
-- 5. TAO BANG GIANG_VIEN
-- =====================================================

IF OBJECT_ID('GIANG_VIEN', 'U') IS NULL
BEGIN
    CREATE TABLE GIANG_VIEN
    (
        MaGV VARCHAR(20) PRIMARY KEY,
        HoTen NVARCHAR(100) NOT NULL,
        Email VARCHAR(100) UNIQUE NOT NULL,

        MaKhoa VARCHAR(10) NOT NULL,

        CONSTRAINT FK_GIANGVIEN_KHOA
        FOREIGN KEY (MaKhoa)
        REFERENCES KHOA(MaKhoa)
    );
END
GO

-- =====================================================
-- 6. TAO BANG TAI_KHOAN
-- =====================================================

IF OBJECT_ID('TAI_KHOAN', 'U') IS NULL
BEGIN
    CREATE TABLE TAI_KHOAN
    (
        MaTaiKhoan VARCHAR(20) PRIMARY KEY,

        TenDangNhap VARCHAR(50) NOT NULL UNIQUE,

        -- 16 byte salt + 32 byte PBKDF2-SHA256, do seed_accounts tao ra
        MatKhauHash VARBINARY(48) NOT NULL,

        TrangThai NVARCHAR(20) NOT NULL
            CONSTRAINT DF_TAIKHOAN_TRANGTHAI DEFAULT N'Hoạt động',

        MaVaiTro VARCHAR(10) NOT NULL,

        MaSV VARCHAR(20) NULL,

        MaGV VARCHAR(20) NULL,

        CONSTRAINT FK_TAIKHOAN_VAITRO
        FOREIGN KEY (MaVaiTro)
        REFERENCES VAI_TRO(MaVaiTro),

        CONSTRAINT FK_TAIKHOAN_SINHVIEN
        FOREIGN KEY (MaSV)
        REFERENCES SINH_VIEN(MaSV),

        CONSTRAINT FK_TAIKHOAN_GIANGVIEN
        FOREIGN KEY (MaGV)
        REFERENCES GIANG_VIEN(MaGV),

        CONSTRAINT CK_TAIKHOAN_DOITUONG
        CHECK (MaSV IS NULL OR MaGV IS NULL),

        CONSTRAINT CK_TAIKHOAN_TRANGTHAI
        CHECK (TrangThai IN (N'Hoạt động', N'Đã khóa'))
    );
END
GO

-- Moi sinh vien chi co toi da mot tai khoan
IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = 'UQ_TAIKHOAN_MASV'
)
BEGIN
    CREATE UNIQUE INDEX UQ_TAIKHOAN_MASV
    ON TAI_KHOAN(MaSV)
    WHERE MaSV IS NOT NULL;
END
GO

-- Moi giang vien chi co toi da mot tai khoan
IF NOT EXISTS (
    SELECT 1 FROM sys.indexes
    WHERE name = 'UQ_TAIKHOAN_MAGV'
)
BEGIN
    CREATE UNIQUE INDEX UQ_TAIKHOAN_MAGV
    ON TAI_KHOAN(MaGV)
    WHERE MaGV IS NOT NULL;
END
GO

-- =====================================================
-- 7. TAO BANG HOC_KY
-- =====================================================

IF OBJECT_ID('HOC_KY', 'U') IS NULL
BEGIN
    CREATE TABLE HOC_KY
    (
        MaHocKy VARCHAR(10) PRIMARY KEY,
        TenHocKy NVARCHAR(50) NOT NULL,
        NamHoc VARCHAR(20) NOT NULL
    );
END
GO

-- =====================================================
-- 8. TAO BANG DOT_DANG_KY
-- =====================================================

IF OBJECT_ID('DOT_DANG_KY', 'U') IS NULL
BEGIN
    CREATE TABLE DOT_DANG_KY
    (
        MaDot VARCHAR(10) PRIMARY KEY,

        NgayBatDau DATE NOT NULL,
        NgayKetThuc DATE NOT NULL,

        TrangThai NVARCHAR(30) NOT NULL,

        TinChiToiDa INT NOT NULL,

        MaHocKy VARCHAR(10) NOT NULL,

        CONSTRAINT FK_DOTDANGKY_HOCKY
        FOREIGN KEY (MaHocKy)
        REFERENCES HOC_KY(MaHocKy),

        CONSTRAINT CK_DOTDANGKY_NGAY
        CHECK (NgayKetThuc >= NgayBatDau),

        CONSTRAINT CK_DOTDANGKY_TINCHI
        CHECK (TinChiToiDa > 0)
    );
END
GO

-- =====================================================
-- 9. TAO BANG HOC_PHAN
-- =====================================================

IF OBJECT_ID('HOC_PHAN', 'U') IS NULL
BEGIN
    CREATE TABLE HOC_PHAN
    (
        MaHP VARCHAR(20) PRIMARY KEY,

        TenHP NVARCHAR(150) NOT NULL,

        SoTinChi INT NOT NULL,

        MaKhoa VARCHAR(10) NOT NULL,

        CONSTRAINT FK_HOCPHAN_KHOA
        FOREIGN KEY (MaKhoa)
        REFERENCES KHOA(MaKhoa),

        CONSTRAINT CK_HOCPHAN_TINCHI
        CHECK (SoTinChi > 0)
    );
END
GO

-- =====================================================
-- 10. TAO BANG LOP_HOC_PHAN
-- =====================================================

IF OBJECT_ID('LOP_HOC_PHAN', 'U') IS NULL
BEGIN
    CREATE TABLE LOP_HOC_PHAN
    (
        MaLHP VARCHAR(20) PRIMARY KEY,

        SiSoToiDa INT NOT NULL,

        SiSoToiThieu INT NOT NULL,

        SiSoHienTai INT NOT NULL DEFAULT 0,

        TrangThai NVARCHAR(30) NOT NULL,

        MaHP VARCHAR(20) NOT NULL,

        MaGV VARCHAR(20) NOT NULL,

        MaDot VARCHAR(10) NOT NULL,

        CONSTRAINT FK_LOPHP_HOCPHAN
        FOREIGN KEY (MaHP)
        REFERENCES HOC_PHAN(MaHP),

        CONSTRAINT FK_LOPHP_GIANGVIEN
        FOREIGN KEY (MaGV)
        REFERENCES GIANG_VIEN(MaGV),

        CONSTRAINT FK_LOPHP_DOTDANGKY
        FOREIGN KEY (MaDot)
        REFERENCES DOT_DANG_KY(MaDot),

        CONSTRAINT CK_LOPHP_SISO
        CHECK (
            SiSoToiDa > 0
            AND SiSoToiThieu >= 0
            AND SiSoHienTai >= 0
            AND SiSoHienTai <= SiSoToiDa
            AND SiSoToiThieu <= SiSoToiDa
        )
    );
END
GO

-- =====================================================
-- 11. TAO BANG LICH_HOC
-- =====================================================

IF OBJECT_ID('LICH_HOC', 'U') IS NULL
BEGIN
    CREATE TABLE LICH_HOC
    (
        MaLich INT IDENTITY(1,1) PRIMARY KEY,

        Thu INT NOT NULL,

        TietBD INT NOT NULL,

        TietKT INT NOT NULL,

        Phong NVARCHAR(50) NOT NULL,

        MaLHP VARCHAR(20) NOT NULL,

        CONSTRAINT FK_LICHHOC_LOPHP
        FOREIGN KEY (MaLHP)
        REFERENCES LOP_HOC_PHAN(MaLHP),

        CONSTRAINT CK_LICHHOC_THU
        CHECK (Thu BETWEEN 2 AND 8),

        CONSTRAINT CK_LICHHOC_TIET
        CHECK (
            TietBD > 0
            AND TietKT >= TietBD
        )
    );
END
GO

-- =====================================================
-- 12. TAO BANG DANG_KY_HOC_PHAN
-- =====================================================

IF OBJECT_ID('DANG_KY_HOC_PHAN', 'U') IS NULL
BEGIN
    CREATE TABLE DANG_KY_HOC_PHAN
    (
        MaDangKy INT IDENTITY(1,1) PRIMARY KEY,

        NgayDangKy DATETIME2 NOT NULL DEFAULT SYSDATETIME(),

        TrangThai NVARCHAR(30) NOT NULL,

        MaSV VARCHAR(20) NOT NULL,

        MaLHP VARCHAR(20) NOT NULL,

        CONSTRAINT FK_DANGKY_SINHVIEN
        FOREIGN KEY (MaSV)
        REFERENCES SINH_VIEN(MaSV),

        CONSTRAINT FK_DANGKY_LOPHP
        FOREIGN KEY (MaLHP)
        REFERENCES LOP_HOC_PHAN(MaLHP),

        CONSTRAINT UQ_DANGKY_SV_LOP
        UNIQUE (MaSV, MaLHP)
    );
END
GO

-- =====================================================
-- 13. TAO BANG DANH_SACH_CHO
-- =====================================================

IF OBJECT_ID('DANH_SACH_CHO', 'U') IS NULL
BEGIN
    CREATE TABLE DANH_SACH_CHO
    (
        MaCho INT IDENTITY(1,1) PRIMARY KEY,

        ThuTuCho INT NOT NULL,

        ThoiDiemVao DATETIME2 NOT NULL DEFAULT SYSDATETIME(),

        TrangThai NVARCHAR(30) NOT NULL,

        MaSV VARCHAR(20) NOT NULL,

        MaLHP VARCHAR(20) NOT NULL,

        CONSTRAINT FK_DSC_SINHVIEN
        FOREIGN KEY (MaSV)
        REFERENCES SINH_VIEN(MaSV),

        CONSTRAINT FK_DSC_LOPHP
        FOREIGN KEY (MaLHP)
        REFERENCES LOP_HOC_PHAN(MaLHP),

        CONSTRAINT UQ_DSC_SV_LOP
        UNIQUE (MaSV, MaLHP),

        CONSTRAINT CK_DSC_THUTU
        CHECK (ThuTuCho > 0)
    );
END
GO

-- =====================================================
-- 14. TAO BANG KET_QUA_HOC_TAP
-- =====================================================

IF OBJECT_ID('KET_QUA_HOC_TAP', 'U') IS NULL
BEGIN
    CREATE TABLE KET_QUA_HOC_TAP
    (
        MaKQ INT IDENTITY(1,1) PRIMARY KEY,

        DiemTongKet DECIMAL(4,2),

        KetQua NVARCHAR(30),

        NgayCapNhat DATE,

        MaSV VARCHAR(20) NOT NULL,

        MaHP VARCHAR(20) NOT NULL,

        CONSTRAINT FK_KQ_SINHVIEN
        FOREIGN KEY (MaSV)
        REFERENCES SINH_VIEN(MaSV),

        CONSTRAINT FK_KQ_HOCPHAN
        FOREIGN KEY (MaHP)
        REFERENCES HOC_PHAN(MaHP),

        CONSTRAINT UQ_KQ_SV_HP
        UNIQUE (MaSV, MaHP),

        CONSTRAINT CK_KQ_DIEM
        CHECK (
            DiemTongKet IS NULL
            OR (DiemTongKet BETWEEN 0 AND 10)
        )
    );
END
GO

-- =====================================================
-- 15. TAO BANG TIEN_QUYET
-- =====================================================

IF OBJECT_ID('TIEN_QUYET', 'U') IS NULL
BEGIN
    CREATE TABLE TIEN_QUYET
    (
        MaHP VARCHAR(20) NOT NULL,

        MaHPTienQuyet VARCHAR(20) NOT NULL,

        CONSTRAINT PK_TIENQUYET
        PRIMARY KEY (MaHP, MaHPTienQuyet),

        CONSTRAINT FK_TQ_HOCPHAN
        FOREIGN KEY (MaHP)
        REFERENCES HOC_PHAN(MaHP),

        CONSTRAINT FK_TQ_HOCPHAN_TRUOC
        FOREIGN KEY (MaHPTienQuyet)
        REFERENCES HOC_PHAN(MaHP),

        CONSTRAINT CK_TIENQUYET_KHACNHAU
        CHECK (MaHP <> MaHPTienQuyet)
    );
END
GO

-- =====================================================
-- 16. DU LIEU MAU (khop voi giao dien Figma)
-- Sinh vien demo chinh: Nguyen Minh Anh - 49.01.104.001
-- Tai khoan KHONG tao o day: chay SeedAccounts.exe sau file nay
-- =====================================================

IF NOT EXISTS (SELECT 1 FROM KHOA)
BEGIN
    INSERT INTO KHOA (MaKhoa, TenKhoa) VALUES
    ('CNTT', N'Công nghệ Thông tin'),
    ('TOAN', N'Toán – Tin học'),
    ('NN', N'Ngoại ngữ'),
    ('VL', N'Vật lý'),
    ('HH', N'Hóa học');
END
GO

IF NOT EXISTS (SELECT 1 FROM VAI_TRO)
BEGIN
    INSERT INTO VAI_TRO (MaVaiTro, TenVaiTro, MoTa) VALUES
    ('SV', N'Sinh viên', N'Tra cứu, đăng ký, hủy và đổi lớp học phần'),
    ('GV', N'Giảng viên', N'Xem danh sách lớp được phân công'),
    ('ADMIN', N'Quản trị viên', N'Quản lý tài khoản, học phần, lớp và đợt đăng ký');
END
GO

IF NOT EXISTS (SELECT 1 FROM SINH_VIEN)
BEGIN
    INSERT INTO SINH_VIEN (MaSV, HoTen, Email, MaKhoa) VALUES
    ('49.01.104.001', N'Nguyễn Minh Anh', 'minhanh@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.002', N'Trần Gia Huy', 'giahuy@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.003', N'Lê Thu Hà', 'thuha@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.004', N'Phạm Quốc Bảo', 'quocbao@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.005', N'Võ Thanh Trúc', 'thanhtruc@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.006', N'Đặng Minh Khoa', 'minhkhoa@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.007', N'Bùi Ngọc Lan', 'ngoclan@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.008', N'Hoàng Đức Thắng', 'ducthang@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.009', N'Ngô Thảo Vy', 'thaovy@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.010', N'Đỗ Quang Huy', 'quanghuy@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.011', N'Phan Thị Mai', 'thimai@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.012', N'Vũ Hoàng Nam', 'hoangnam@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.013', N'Trịnh Bảo Ngọc', 'baongoc@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.014', N'Lý Thành Đạt', 'thanhdat@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.015', N'Mai Anh Thư', 'anhthu@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.016', N'Hồ Tấn Phát', 'tanphat@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.017', N'Dương Khánh Linh', 'khanhlinh@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.018', N'Tạ Minh Quân', 'minhquan@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.019', N'Lâm Ngọc Hân', 'ngochan@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.020', N'Châu Gia Kiệt', 'giakiet@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.021', N'Nguyễn Thu Trang', 'thutrang@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.022', N'Trần Đức Long', 'duclong@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.023', N'Lê Hoài An', 'hoaian@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.024', N'Phạm Nhật Minh', 'nhatminh@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.025', N'Võ Kim Ngân', 'kimngan@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.026', N'Huỳnh Thanh Tâm', 'thanhtam@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.027', N'Đinh Tuấn Kiệt', 'tuankiet@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.028', N'Cao Mỹ Duyên', 'myduyen@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.029', N'Tôn Thất Hưng', 'thathung@student.unislot.edu.vn', 'CNTT'),
    ('49.01.104.030', N'Kiều Phương Nhi', 'phuongnhi@student.unislot.edu.vn', 'CNTT'),
    ('49.01.101.001', N'Nguyễn Hải Đăng', 'haidang@student.unislot.edu.vn', 'TOAN'),
    ('49.01.101.002', N'Trần Bảo Châu', 'baochau@student.unislot.edu.vn', 'TOAN'),
    ('49.01.101.003', N'Lê Quốc Việt', 'quocviet@student.unislot.edu.vn', 'TOAN'),
    ('49.01.101.004', N'Phạm Thùy Dung', 'thuydung@student.unislot.edu.vn', 'TOAN'),
    ('49.01.101.005', N'Võ Minh Triết', 'minhtriet@student.unislot.edu.vn', 'TOAN');
END
GO

IF NOT EXISTS (SELECT 1 FROM GIANG_VIEN)
BEGIN
    INSERT INTO GIANG_VIEN (MaGV, HoTen, Email, MaKhoa) VALUES
    ('GV001', N'Nguyễn Văn Bình', 'vanbinh@unislot.edu.vn', 'CNTT'),
    ('GV002', N'Trần Minh Trang', 'minhtrang@unislot.edu.vn', 'CNTT'),
    ('GV003', N'Phạm Thanh Tùng', 'thanhtung@unislot.edu.vn', 'CNTT'),
    ('GV004', N'Lê Thị Phương', 'thiphuong@unislot.edu.vn', 'TOAN'),
    ('GV005', N'Võ Thành Công', 'thanhcong@unislot.edu.vn', 'CNTT'),
    ('GV006', N'Nguyễn Hoàng Mai', 'hoangmai@unislot.edu.vn', 'NN'),
    ('GV007', N'Đặng Quốc Hùng', 'quochung@unislot.edu.vn', 'CNTT'),
    ('GV008', N'Phan Thu Hằng', 'thuhang@unislot.edu.vn', 'TOAN'),
    ('GV009', N'Trương Văn Lợi', 'vanloi@unislot.edu.vn', 'VL'),
    ('GV010', N'Lê Ngọc Diễm', 'ngocdiem@unislot.edu.vn', 'HH'),
    ('GV011', N'Ngô Hữu Phước', 'huuphuoc@unislot.edu.vn', 'CNTT'),
    ('GV012', N'Bùi Thị Yến', 'thiyen@unislot.edu.vn', 'NN');
END
GO

IF NOT EXISTS (SELECT 1 FROM HOC_KY)
BEGIN
    INSERT INTO HOC_KY (MaHocKy, TenHocKy, NamHoc) VALUES
    ('HK1_2627', N'Học kỳ 1', '2026-2027'),
    ('HK2_2627', N'Học kỳ 2', '2026-2027');
END
GO

-- Dot dang dang mo keo dai toi 15/01/2027 de demo duoc
IF NOT EXISTS (SELECT 1 FROM DOT_DANG_KY)
BEGIN
    INSERT INTO DOT_DANG_KY (MaDot, NgayBatDau, NgayKetThuc, TrangThai, TinChiToiDa, MaHocKy) VALUES
    ('DKHK1-26', '2026-11-23', '2027-01-15', N'Đang mở', 18, 'HK1_2627'),
    ('DKHK2-26', '2027-05-05', '2027-05-20', N'Chưa mở', 18, 'HK2_2627');
END
GO

IF NOT EXISTS (SELECT 1 FROM HOC_PHAN)
BEGIN
    INSERT INTO HOC_PHAN (MaHP, TenHP, SoTinChi, MaKhoa) VALUES
    ('IT101', N'Nhập môn lập trình', 3, 'CNTT'),
    ('IT201', N'Cơ sở dữ liệu', 3, 'CNTT'),
    ('IT202', N'Lập trình hướng đối tượng', 3, 'CNTT'),
    ('IT203', N'Cấu trúc dữ liệu và giải thuật', 4, 'CNTT'),
    ('IT304', N'Mạng máy tính', 3, 'CNTT'),
    ('IT305', N'Phân tích thiết kế HTTT', 3, 'CNTT'),
    ('MATH201', N'Xác suất thống kê', 3, 'TOAN'),
    ('ENG101', N'Tiếng Anh 1', 3, 'NN'),
    ('IT102', N'Kỹ thuật lập trình', 3, 'CNTT'),
    ('IT301', N'Hệ điều hành', 3, 'CNTT'),
    ('IT302', N'Công nghệ phần mềm', 3, 'CNTT'),
    ('IT303', N'Trí tuệ nhân tạo', 3, 'CNTT'),
    ('MATH101', N'Giải tích 1', 3, 'TOAN'),
    ('MATH102', N'Đại số tuyến tính', 3, 'TOAN'),
    ('ENG102', N'Tiếng Anh 2', 3, 'NN'),
    ('PHY101', N'Vật lý đại cương', 3, 'VL'),
    ('CHE101', N'Hóa học đại cương', 3, 'HH');
END
GO

-- MaHP can hoc truoc MaHPTienQuyet
IF NOT EXISTS (SELECT 1 FROM TIEN_QUYET)
BEGIN
    INSERT INTO TIEN_QUYET (MaHP, MaHPTienQuyet) VALUES
    ('IT201', 'IT101'),
    ('IT202', 'IT101'),
    ('IT203', 'IT101'),
    ('IT304', 'IT101'),
    ('IT305', 'IT101'),
    ('IT102', 'IT101'),
    ('IT301', 'IT203'),
    ('IT302', 'IT202'),
    ('IT303', 'IT203'),
    ('ENG102', 'ENG101');
END
GO

-- SiSoHienTai la si so that (gom ca sinh vien ngoai du lieu mau)
IF NOT EXISTS (SELECT 1 FROM LOP_HOC_PHAN)
BEGIN
    INSERT INTO LOP_HOC_PHAN (MaLHP, SiSoToiDa, SiSoToiThieu, SiSoHienTai, TrangThai, MaHP, MaGV, MaDot) VALUES
    ('IT201.01', 60, 20, 48, N'Đang mở', 'IT201', 'GV001', 'DKHK1-26'),
    ('IT201.02', 60, 20, 30, N'Đang mở', 'IT201', 'GV001', 'DKHK1-26'),
    ('IT202.02', 60, 20, 60, N'Đang mở', 'IT202', 'GV002', 'DKHK1-26'),
    ('IT304.01', 45, 15, 35, N'Đang mở', 'IT304', 'GV003', 'DKHK1-26'),
    ('MATH201.03', 55, 15, 51, N'Đang mở', 'MATH201', 'GV004', 'DKHK1-26'),
    ('IT305.01', 45, 15, 45, N'Đang mở', 'IT305', 'GV005', 'DKHK1-26'),
    ('ENG101.02', 45, 15, 32, N'Đang mở', 'ENG101', 'GV006', 'DKHK1-26'),
    ('ENG101.01', 45, 15, 20, N'Đang mở', 'ENG101', 'GV006', 'DKHK1-26'),
    ('IT203.01', 50, 15, 40, N'Đang mở', 'IT203', 'GV003', 'DKHK1-26'),
    ('IT101.01', 60, 20, 25, N'Đang mở', 'IT101', 'GV001', 'DKHK1-26');
END
GO

-- Thu: 2..7 la Thu Hai..Thu Bay, 8 la Chu nhat
IF NOT EXISTS (SELECT 1 FROM LICH_HOC)
BEGIN
    INSERT INTO LICH_HOC (Thu, TietBD, TietKT, Phong, MaLHP) VALUES
    (2, 1, 3, N'A.303', 'IT201.01'),
    (5, 7, 9, N'A.305', 'IT201.02'),
    (4, 4, 6, N'B.207', 'IT202.02'),
    (5, 1, 3, N'A.204', 'IT304.01'),
    (6, 7, 9, N'C.105', 'MATH201.03'),
    (3, 4, 6, N'B.310', 'IT305.01'),
    (7, 1, 3, N'C.402', 'ENG101.02'),
    (5, 1, 3, N'C.401', 'ENG101.01'),
    (3, 1, 3, N'B.205', 'IT203.01'),
    (2, 7, 9, N'A.101', 'IT101.01');
END
GO

IF NOT EXISTS (SELECT 1 FROM DANG_KY_HOC_PHAN)
BEGIN
    INSERT INTO DANG_KY_HOC_PHAN (NgayDangKy, TrangThai, MaSV, MaLHP) VALUES
    ('2026-11-23 08:05', N'Đã đăng ký', '49.01.104.001', 'IT202.02'),
    ('2026-11-23 08:07', N'Đã đăng ký', '49.01.104.001', 'IT304.01'),
    ('2026-11-23 08:10', N'Đã đăng ký', '49.01.104.001', 'MATH201.03'),
    ('2026-11-23 08:02', N'Đã đăng ký', '49.01.104.003', 'IT305.01'),
    ('2026-11-23 08:04', N'Đã đăng ký', '49.01.104.003', 'IT201.02'),
    ('2026-11-23 09:00', N'Đã đăng ký', '49.01.104.004', 'IT304.01'),
    ('2026-11-23 09:30', N'Đã đăng ký', '49.01.104.005', 'MATH201.03'),
    ('2026-11-23 09:07', N'Đã đăng ký', '49.01.104.006', 'IT201.01'),
    ('2026-11-23 09:14', N'Đã đăng ký', '49.01.104.006', 'IT304.01'),
    ('2026-11-23 09:21', N'Đã đăng ký', '49.01.104.006', 'ENG101.02'),
    ('2026-11-23 09:28', N'Đã đăng ký', '49.01.104.007', 'IT201.01'),
    ('2026-11-23 09:35', N'Đã đăng ký', '49.01.104.007', 'IT304.01'),
    ('2026-11-23 09:42', N'Đã đăng ký', '49.01.104.007', 'ENG101.02'),
    ('2026-11-23 09:49', N'Đã đăng ký', '49.01.104.008', 'IT201.02'),
    ('2026-11-23 09:56', N'Đã đăng ký', '49.01.104.008', 'IT203.01'),
    ('2026-11-23 10:03', N'Đã đăng ký', '49.01.104.008', 'MATH201.03'),
    ('2026-11-23 10:10', N'Đã đăng ký', '49.01.104.009', 'IT201.02'),
    ('2026-11-23 10:17', N'Đã đăng ký', '49.01.104.009', 'IT203.01'),
    ('2026-11-23 10:24', N'Đã đăng ký', '49.01.104.009', 'MATH201.03'),
    ('2026-11-23 10:31', N'Đã đăng ký', '49.01.104.010', 'IT201.01'),
    ('2026-11-23 10:38', N'Đã đăng ký', '49.01.104.010', 'IT304.01'),
    ('2026-11-24 10:45', N'Đã đăng ký', '49.01.104.011', 'IT201.02'),
    ('2026-11-24 10:52', N'Đã đăng ký', '49.01.104.011', 'IT203.01'),
    ('2026-11-24 10:59', N'Đã đăng ký', '49.01.104.012', 'IT101.01'),
    ('2026-11-24 11:06', N'Đã đăng ký', '49.01.104.012', 'ENG101.01'),
    ('2026-11-24 11:13', N'Đã đăng ký', '49.01.104.012', 'MATH201.03'),
    ('2026-11-24 11:20', N'Đã đăng ký', '49.01.104.013', 'IT101.01'),
    ('2026-11-24 11:27', N'Đã đăng ký', '49.01.104.013', 'ENG101.01'),
    ('2026-11-24 11:34', N'Đã đăng ký', '49.01.104.014', 'IT201.01'),
    ('2026-11-24 11:41', N'Đã đăng ký', '49.01.104.014', 'IT304.01'),
    ('2026-11-24 11:48', N'Đã đăng ký', '49.01.104.014', 'ENG101.02'),
    ('2026-11-24 11:55', N'Đã đăng ký', '49.01.104.015', 'IT201.02'),
    ('2026-11-24 12:02', N'Đã đăng ký', '49.01.104.015', 'IT203.01'),
    ('2026-11-24 12:09', N'Đã đăng ký', '49.01.104.015', 'MATH201.03'),
    ('2026-11-24 12:16', N'Đã đăng ký', '49.01.104.016', 'IT304.01'),
    ('2026-11-24 12:23', N'Đã đăng ký', '49.01.104.016', 'MATH201.03'),
    ('2026-11-25 12:30', N'Đã đăng ký', '49.01.104.017', 'IT202.02'),
    ('2026-11-25 12:37', N'Đã đăng ký', '49.01.104.017', 'IT304.01'),
    ('2026-11-25 12:44', N'Đã đăng ký', '49.01.104.018', 'IT305.01'),
    ('2026-11-25 12:51', N'Đã đăng ký', '49.01.104.018', 'ENG101.02'),
    ('2026-11-24 14:34', N'Đã đăng ký', '49.01.101.001', 'MATH201.03'),
    ('2026-11-24 14:35', N'Đã đăng ký', '49.01.101.001', 'ENG101.01'),
    ('2026-11-24 14:36', N'Đã đăng ký', '49.01.101.002', 'MATH201.03'),
    ('2026-11-24 14:37', N'Đã đăng ký', '49.01.101.003', 'ENG101.02'),
    ('2026-11-24 15:10', N'Đã hủy', '49.01.104.019', 'IT201.01'),
    ('2026-11-24 15:20', N'Đã hủy', '49.01.104.020', 'ENG101.02');
END
GO

IF NOT EXISTS (SELECT 1 FROM DANH_SACH_CHO)
BEGIN
    INSERT INTO DANH_SACH_CHO (ThuTuCho, ThoiDiemVao, TrangThai, MaSV, MaLHP) VALUES
    (1, '2026-11-23 08:20', N'Đang chờ', '49.01.104.004', 'IT305.01'),
    (2, '2026-11-23 08:25', N'Đang chờ', '49.01.104.005', 'IT305.01'),
    (3, '2026-11-23 08:30', N'Đang chờ', '49.01.104.001', 'IT305.01'),
    (1, '2026-11-23 10:00', N'Đang chờ', '49.01.104.021', 'IT202.02'),
    (2, '2026-11-23 10:13', N'Đang chờ', '49.01.104.022', 'IT202.02'),
    (3, '2026-11-23 10:26', N'Đang chờ', '49.01.104.023', 'IT202.02'),
    (4, '2026-11-23 11:39', N'Đang chờ', '49.01.104.024', 'IT202.02'),
    (5, '2026-11-23 11:52', N'Đang chờ', '49.01.104.025', 'IT202.02'),
    (6, '2026-11-24 09:15', N'Đã hủy', '49.01.104.026', 'IT202.02');
END
GO

IF NOT EXISTS (SELECT 1 FROM KET_QUA_HOC_TAP)
BEGIN
    INSERT INTO KET_QUA_HOC_TAP (DiemTongKet, KetQua, NgayCapNhat, MaSV, MaHP) VALUES
    (8.5, N'Đạt', '2026-06-20', '49.01.104.001', 'IT101'),
    (7.0, N'Đạt', '2026-06-20', '49.01.104.003', 'IT101'),
    (6.5, N'Đạt', '2026-06-20', '49.01.104.004', 'IT101'),
    (9.0, N'Đạt', '2026-06-20', '49.01.104.005', 'IT101'),
    (7.0, N'Đạt', '2026-06-20', '49.01.104.006', 'IT101'),
    (6.5, N'Đạt', '2026-06-20', '49.01.104.007', 'IT101'),
    (8.0, N'Đạt', '2026-06-20', '49.01.104.008', 'IT101'),
    (9.0, N'Đạt', '2026-06-20', '49.01.104.009', 'IT101'),
    (6.0, N'Đạt', '2026-06-20', '49.01.104.010', 'IT101'),
    (5.5, N'Đạt', '2026-06-20', '49.01.104.011', 'IT101'),
    (9.0, N'Đạt', '2026-06-20', '49.01.104.014', 'IT101'),
    (7.5, N'Đạt', '2026-06-20', '49.01.104.015', 'IT101'),
    (7.0, N'Đạt', '2026-06-20', '49.01.104.016', 'IT101'),
    (7.0, N'Đạt', '2026-06-20', '49.01.104.017', 'IT101'),
    (9.0, N'Đạt', '2026-06-20', '49.01.104.018', 'IT101'),
    (9.0, N'Đạt', '2026-06-20', '49.01.104.019', 'IT101'),
    (8.5, N'Đạt', '2026-06-20', '49.01.104.020', 'IT101'),
    (6.5, N'Đạt', '2026-06-20', '49.01.104.021', 'IT101'),
    (7.0, N'Đạt', '2026-06-20', '49.01.104.022', 'IT101'),
    (6.5, N'Đạt', '2026-06-20', '49.01.104.023', 'IT101'),
    (8.5, N'Đạt', '2026-06-20', '49.01.104.024', 'IT101'),
    (5.5, N'Đạt', '2026-06-20', '49.01.104.025', 'IT101'),
    (6.0, N'Đạt', '2026-06-20', '49.01.104.026', 'IT101'),
    (6.5, N'Đạt', '2026-06-20', '49.01.104.027', 'IT101'),
    (5.5, N'Đạt', '2026-06-20', '49.01.104.028', 'IT101'),
    (3.5, N'Không đạt', '2026-06-20', '49.01.104.012', 'IT101'),
    (4.0, N'Không đạt', '2026-06-20', '49.01.104.013', 'IT101'),
    (7.5, N'Đạt', '2026-06-20', '49.01.104.006', 'MATH101'),
    (6.0, N'Đạt', '2026-06-20', '49.01.104.007', 'MATH101'),
    (7.5, N'Đạt', '2026-06-20', '49.01.104.008', 'MATH101'),
    (8.0, N'Đạt', '2026-06-20', '49.01.104.009', 'MATH101'),
    (8.5, N'Đạt', '2026-06-20', '49.01.104.014', 'MATH101'),
    (8.0, N'Đạt', '2026-06-20', '49.01.104.015', 'MATH101'),
    (8.0, N'Đạt', '2026-06-20', '49.01.104.008', 'ENG101'),
    (7.0, N'Đạt', '2026-06-20', '49.01.104.009', 'ENG101'),
    (7.0, N'Đạt', '2026-06-20', '49.01.104.015', 'ENG101'),
    (9.0, N'Đạt', '2026-06-20', '49.01.101.001', 'MATH101'),
    (7.5, N'Đạt', '2026-06-20', '49.01.101.002', 'MATH101'),
    (8.5, N'Đạt', '2026-06-20', '49.01.101.003', 'MATH101'),
    (7.0, N'Đạt', '2026-06-20', '49.01.101.004', 'MATH101'),
    (7.0, N'Đạt', '2026-06-20', '49.01.101.005', 'MATH101');
    -- 49.01.104.002 (Tran Gia Huy) chua hoc IT101 -> demo thieu tien quyet
END
GO

PRINT N'=====================================';
PRINT N'KHOI TAO DATABASE UNISLOT HOAN TAT';
PRINT N'Buoc tiep theo: chay SeedAccounts.exe de tao tai khoan';
PRINT N'=====================================';
GO
