#ifndef STUDENT_SERVICE_H
#define STUDENT_SERVICE_H


#include <string>
#include <vector>
#include "../database/database.h"

namespace TrangThai {
    const std::string DA_DANG_KY = "Đã đăng ký";
    const std::string DA_HUY     = "Đã hủy";
    const std::string DANG_CHO   = "Đang chờ";
    const std::string DA_CHUYEN  = "Đã chuyển lớp";
    const std::string DANG_MO    = "Đang mở";
    const std::string DAT        = "Đạt";
}

struct StudentInfo {
    std::string maSV;
    std::string hoTen;
    std::string tenKhoa;
};

struct Period {
    bool found = false;
    bool dangMo = false;          
    std::string maDot;
    std::string tuNgay;        
    std::string denNgay;
    std::string trangThai;
    int tinChiToiDa = 0;
    std::string maHocKy;
    std::string tenHocKy;       
    std::string namHoc;       
};

struct Session {
    int thu = 0;                 
    int tietBD = 0;
    int tietKT = 0;
    std::string phong;
};

struct ClassInfo {
    std::string maLHP;
    std::string maHP;
    std::string tenHP;
    int soTinChi = 0;
    std::string tenGV;
    std::string tenKhoa;
    std::string maDot;
    int siSoHienTai = 0;
    int siSoToiDa = 0;
    std::vector<Session> lich;

    std::string ngay;
    std::string trangThai;
    int thuTuCho = 0;

    bool full() const { return siSoHienTai >= siSoToiDa; }
};

struct Issue {
    std::string loai;            
    std::string chiTiet;         
    bool lopDay = false;          
};

struct CheckResult {
    bool lopTonTai = false;
    bool tienQuyetOk = true;
    bool lichOk = true;
    bool tinChiOk = true;
    bool lopDay = false;
    int tinChiSau = 0;
    int tinChiToiDa = 0;
    std::vector<Issue> issues;

    bool ok() const { return issues.empty(); }
    bool onlyFull() const {
        return issues.size() == 1 && issues[0].lopDay;
    }
};

class StudentService {
public:
    explicit StudentService(Database& database);

    bool getStudent(const std::string& maSV, StudentInfo& info);
    Period currentPeriod();
    std::vector<std::pair<std::string, std::string>> listSemesters();

    std::vector<ClassInfo> searchClasses(const std::string& keyword,
                                         const std::string& maHocKy,
                                         const std::string& statusFilter);
    bool getClass(const std::string& maLHP, ClassInfo& info);
    std::vector<ClassInfo> sameCourseClasses(const std::string& maLHP);
    int waitingCount(const std::string& maLHP);

    std::vector<ClassInfo> registered(const std::string& maSV);
    std::vector<ClassInfo> waiting(const std::string& maSV);
    std::vector<ClassInfo> cancelled(const std::string& maSV);

    CheckResult check(const std::string& maSV, const std::string& maLHP,
                      const std::string& excludeLHP = "");

    bool registerClass(const std::string& maSV, const std::string& maLHP,
                       CheckResult& result);
    bool joinWaitlist(const std::string& maSV, const std::string& maLHP,
                      CheckResult& result, int& viTri);
    bool cancelClass(const std::string& maSV, const std::string& maLHP,
                     std::string& svDuocChuyen);
    bool changeClass(const std::string& maSV, const std::string& oldLHP,
                     const std::string& newLHP, CheckResult& result,
                     std::string& svDuocChuyen);

private:
    Database& db;
    std::vector<Session> loadSessions(const std::string& maLHP);
};

std::string tenThu(int thu);                      
std::string lichNgan(const std::vector<Session>&);
std::string lichDai(const std::vector<Session>&);  

#endif
