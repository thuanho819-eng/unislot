#include "student_pages.h"
#include "student_service.h"

#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace {

//Tien ich chung 

std::string h(const std::string& value) {
    std::string out;
    for (char c : value) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&#39;"; break;
            default: out += c;
        }
    }
    return out;
}

std::string urlEncode(const std::string& value) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : value) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out += static_cast<char>(c);
        } else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 15];
        }
    }
    return out;
}

std::string urlDecode(const std::string& value) {
    std::string out;
    for (size_t i = 0; i < value.size(); i++) {
        if (value[i] == '+') {
            out += ' ';
        } else if (value[i] == '%' && i + 2 < value.size()) {
            out += static_cast<char>(std::stoi(value.substr(i + 1, 2), nullptr, 16));
            i += 2;
        } else {
            out += value[i];
        }
    }
    return out;
}

std::map<std::string, std::string> parseForm(const std::string& body) {
    std::map<std::string, std::string> out;
    std::stringstream ss(body);
    std::string item;
    while (std::getline(ss, item, '&')) {
        size_t pos = item.find('=');
        if (pos == std::string::npos) continue;
        out[urlDecode(item.substr(0, pos))] = urlDecode(item.substr(pos + 1));
    }
    return out;
}

std::string param(const crow::request& req, const char* name) {
    const char* v = req.url_params.get(name);
    return v ? std::string(v) : std::string();
}

std::string two(int n) {
    return n < 10 ? "0" + std::to_string(n) : std::to_string(n);
}

std::string namHocDep(const std::string& namHoc) {
    std::string out = namHoc;
    size_t pos = out.find('-');
    if (pos != std::string::npos) out.replace(pos, 1, "–");
    return out;
}

std::string hocKyThuong(const std::string& tenHocKy) {
    if (tenHocKy.rfind("Học", 0) == 0) return "h" + tenHocKy.substr(1);
    return tenHocKy;
}

std::string hocKyLine(const Period& p) {
    if (!p.found) return "Chưa có học kỳ";
    return p.tenHocKy + " • Năm học " + namHocDep(p.namHoc);
}

crow::response html(const std::string& body, int code = 200) {
    crow::response res(code, body);
    res.set_header("Content-Type", "text/html; charset=utf-8");
    return res;
}

crow::response redirect(const std::string& to) {
    crow::response res(302);
    res.set_header("Location", to);
    return res;
}

//Khung trang sidebar + topbar

struct MenuItem { const char* key; const char* href; const char* label; };

const MenuItem MENU[] = {
    {"home",      "/dashboard", "Trang chủ"},
    {"search",    "/courses",   "Tra cứu học phần"},
    {"results",   "/results",   "Kết quả đăng ký"},
    {"timetable", "/timetable", "Thời khóa biểu"},
    {"cancel",    "/cancel",    "Hủy / Đổi lớp"},
};

std::string layout(const std::string& active, const std::string& breadcrumb,
                   const std::string& title, const StudentInfo& sv,
                   const std::string& content) {
    std::ostringstream o;
    o << "<!DOCTYPE html><html lang=\"vi\"><head><meta charset=\"UTF-8\">"
         "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">"
         "<title>" << h(title) << " | UniSlot</title>"
        "<link rel=\"stylesheet\" href=\"/static/student.css\">"
        "<script>(function(){var W=1440;function f(){var z=Math.min(Math.max(innerWidth/W,0.5),2);var d=document.documentElement;d.style.zoom=z;d.style.setProperty('--vh',(innerHeight/z)+'px');}f();addEventListener('resize',f);})();</script></head><body>"
         "<aside class=\"sidebar\">"
         "<div class=\"brand\"><div class=\"brand-name\">UniSlot</div>"
         "<div class=\"brand-sub\">CỔNG ĐĂNG KÝ HỌC PHẦN</div></div>"
         "<nav class=\"menu\"><div class=\"menu-label\">SINH VIÊN</div>";
    for (const auto& m : MENU) {
        o << "<a href=\"" << m.href << "\" class=\"menu-item"
          << (active == m.key ? " active" : "") << "\">" << m.label << "</a>";
    }
    o << "</nav>"
         "<div class=\"help-box\"><strong>Hỗ trợ đăng ký</strong><span>Phòng Đào tạo</span></div>"
         "</aside>"
         "<div class=\"main\">"
         "<header class=\"topbar\"><div class=\"crumb\">UniSlot / " << h(breadcrumb) << "</div>"
         "<div class=\"user\"><span>" << h(sv.hoTen) << " • " << h(sv.maSV) << "</span>"
         "<a href=\"/logout\" class=\"logout\">Đăng xuất</a></div></header>"
         "<main class=\"content\">" << content << "</main></div></body></html>";
    return o.str();
}

std::string pageHead(const std::string& title, const std::string& sub) {
    return "<h1 class=\"page-title\">" + h(title) + "</h1><p class=\"page-sub\">" +
           h(sub) + "</p>";
}

std::string footer(const std::string& text) {
    return "<p class=\"foot\">" + h(text) + "</p>";
}

std::string classLink(const std::string& maLHP) {
    return "<a class=\"code\" href=\"/courses/detail?ma=" + urlEncode(maLHP) + "\">" +
           h(maLHP) + "</a>";
}

//Ngu canh moi request

struct Ctx {
    Database db;
    StudentService* svc = nullptr;
    StudentInfo sv;
    Period period;
    ~Ctx() { delete svc; }
};

bool openCtx(const crow::request& req, const GetUserFn& getUser, Ctx& ctx,
             crow::response& res) {
    User user;
    if (!getUser(req, user)) { res = redirect("/"); return false; }
    if (user.maVaiTro != "SV") {
        res = html("Trang này chỉ dành cho sinh viên.", 403);
        return false;
    }
    if (!ctx.db.connect()) {
        res = html("Không kết nối được cơ sở dữ liệu.", 500);
        return false;
    }
    ctx.svc = new StudentService(ctx.db);
    if (!ctx.svc->getStudent(user.maSV, ctx.sv)) {
        ctx.sv.maSV = user.maSV;
        ctx.sv.hoTen = user.tenDangNhap;
    }
    ctx.period = ctx.svc->currentPeriod();
    return true;
}

std::vector<ClassInfo> inPeriod(const std::vector<ClassInfo>& list, const Period& p) {
    std::vector<ClassInfo> out;
    for (const auto& c : list) if (c.maDot == p.maDot) out.push_back(c);
    return out;
}

//Man Bao loi

std::string errorPage(Ctx& ctx, const std::string& maLHP, const CheckResult& r,
                      const std::string& tieuDe, const std::string& backHref,
                      const std::string& backLabel) {
    ClassInfo c;
    bool coLop = ctx.svc->getClass(maLHP, c);

    std::ostringstream o;
    o << pageHead("Báo lỗi khi đăng ký học phần",
                  hocKyLine(ctx.period) +
                  " • Hệ thống từ chối các yêu cầu không đáp ứng điều kiện đăng ký.");
    o << "<div class=\"alert alert-error\"><strong>" << h(tieuDe) << "</strong>"
         "<span>Vui lòng kiểm tra nguyên nhân bên dưới để chọn lớp học phần khác "
         "hoặc điều chỉnh lại danh sách đăng ký.</span></div>";

    o << "<h2 class=\"section-title\">Chi tiết các trường hợp báo lỗi</h2>"
         "<div class=\"table-card\"><table><thead><tr><th>Mã lớp</th><th>Học phần</th>"
         "<th>Loại lỗi</th><th>Nguyên nhân chi tiết</th></tr></thead><tbody>";
    for (const auto& is : r.issues) {
        o << "<tr><td>" << (coLop ? classLink(maLHP) : h(maLHP)) << "</td><td>"
          << h(coLop ? c.tenHP : "") << "</td><td><span class=\"err-type"
          << (is.lopDay ? " warn" : "") << "\">" << h(is.loai) << "</span></td><td>"
          << h(is.chiTiet) << "</td></tr>";
    }
    o << "</tbody></table></div>";

    if (r.onlyFull() && coLop) {
        int dangCho = ctx.svc->waitingCount(maLHP);
        o << "<div class=\"card suggest\"><div><div class=\"label-blue\">ĐỀ XUẤT DANH SÁCH CHỜ</div>"
             "<strong>" << h(maLHP) << " – " << h(c.tenHP)
          << (dangCho == 0 ? std::string(" (chưa có sinh viên nào chờ)")
                           : " (đang có " + std::to_string(dangCho) + " sinh viên chờ)")
          << "</strong>"
             "<span class=\"muted\">Các điều kiện khác đều hợp lệ; hệ thống sẽ tự động "
             "xét khi lớp phát sinh chỗ trống.</span></div>"
             "<form method=\"POST\" action=\"/courses/waitlist\">"
             "<input type=\"hidden\" name=\"ma\" value=\"" << h(maLHP) << "\">"
             "<button class=\"btn\" type=\"submit\">Tham gia danh sách chờ</button></form></div>";
    }

    o << "<div class=\"actions-row\"><a class=\"btn-light\" href=\"" << backHref << "\">"
      << h(backLabel) << "</a></div>";
    o << footer("Dữ liệu minh họa • UniSlot");

    return layout("results", "Báo lỗi đăng ký học phần", "Báo lỗi đăng ký", ctx.sv, o.str());
}

// Trang chu

std::string dashboardPage(Ctx& ctx) {
    auto daDK = inPeriod(ctx.svc->registered(ctx.sv.maSV), ctx.period);
    auto cho = ctx.svc->waiting(ctx.sv.maSV);
    int tinChi = 0;
    for (const auto& c : daDK) tinChi += c.soTinChi;

    std::ostringstream o;
    o << pageHead("Tổng quan đăng ký học phần", hocKyLine(ctx.period));

    o << "<section class=\"card period\"><div>";
    if (ctx.period.dangMo) {
        o << "<div class=\"label-green\">ĐỢT ĐĂNG KÝ ĐANG MỞ</div>";
    } else {
        o << "<div class=\"label-gray\">HIỆN KHÔNG CÓ ĐỢT ĐĂNG KÝ ĐANG MỞ</div>";
    }
    o << "<h2>Đăng ký học phần " << h(hocKyThuong(ctx.period.tenHocKy)) << "</h2></div>"
         "<div class=\"muted\">Thời gian: " << h(ctx.period.tuNgay) << " – "
      << h(ctx.period.denNgay) << " • Tối đa " << ctx.period.tinChiToiDa
      << " tín chỉ</div></section>";

    o << "<div class=\"stats\">"
         "<div class=\"card stat\"><div class=\"num\">" << two(tinChi) << "</div>"
         "<div class=\"muted\">Tín chỉ đã đăng ký</div></div>"
         "<div class=\"card stat\"><div class=\"num\">" << two((int)daDK.size()) << "</div>"
         "<div class=\"muted\">Lớp học phần</div></div>"
         "<div class=\"card stat\"><div class=\"num\">" << two((int)cho.size()) << "</div>"
         "<div class=\"muted\">Lớp trong danh sách chờ</div></div></div>";

    o << "<div class=\"section-head\"><h2 class=\"section-title\">Các lớp đã đăng ký gần đây</h2>"
         "<a class=\"btn-light\" href=\"/courses\">Tra cứu lớp học phần</a></div>"
         "<div class=\"table-card\"><table><thead><tr><th>Mã lớp</th><th>Học phần</th>"
         "<th>Số TC</th><th>Lịch học</th></tr></thead><tbody>";
    if (daDK.empty()) {
        o << "<tr><td colspan=\"4\" class=\"empty\">Bạn chưa đăng ký lớp học phần nào.</td></tr>";
    }
    for (const auto& c : daDK) {
        o << "<tr><td>" << classLink(c.maLHP) << "</td><td>" << h(c.tenHP) << "</td><td>"
          << c.soTinChi << "</td><td>" << h(lichDai(c.lich)) << "</td></tr>";
    }
    o << "</tbody></table></div>";

    o << "<p class=\"notice\">Thông báo: Sinh viên cần kiểm tra lịch học và điều kiện tiên quyết "
         "trước khi đăng ký.</p>";
    o << footer("Dữ liệu minh họa phục vụ đồ án phân tích và thiết kế hệ thống UniSlot.");

    return layout("home", "Trang chủ", "Trang chủ", ctx.sv, o.str());
}

//Tra cuu

std::string searchPage(Ctx& ctx, const crow::request& req) {
    std::string q = param(req, "q");
    std::string hk = req.url_params.get("hk") ? param(req, "hk") : ctx.period.maHocKy;
    std::string tt = param(req, "tt");

    auto list = ctx.svc->searchClasses(q, hk, tt);
    auto semesters = ctx.svc->listSemesters();

    std::string tenHK = hocKyLine(ctx.period);
    for (const auto& s : semesters) {
        if (s.first == hk) tenHK = s.second;
    }

    std::ostringstream o;
    o << pageHead("Tra cứu lớp học phần",
                  "Danh sách lớp được mở trong " + hocKyThuong(ctx.period.tenHocKy) +
                  " • Năm học " + namHocDep(ctx.period.namHoc));

    o << "<section class=\"card filter\"><div class=\"label-blue\">TÌM KIẾM VÀ BỘ LỌC</div>"
         "<form method=\"GET\" action=\"/courses\" class=\"filter-row\">"
         "<input type=\"text\" name=\"q\" placeholder=\"Nhập mã hoặc tên học phần\" value=\""
      << h(q) << "\"><select name=\"hk\"><option value=\"\">Tất cả học kỳ</option>";
    for (const auto& s : semesters) {
        o << "<option value=\"" << h(s.first) << "\"" << (s.first == hk ? " selected" : "")
          << ">" << h(namHocDep(s.second)) << "</option>";
    }
    o << "</select><select name=\"tt\">"
         "<option value=\"\">Tất cả trạng thái</option>"
         "<option value=\"con\"" << (tt == "con" ? " selected" : "") << ">Còn chỗ</option>"
         "<option value=\"day\"" << (tt == "day" ? " selected" : "") << ">Đã đầy</option>"
         "</select><button class=\"btn\" type=\"submit\">Tìm kiếm</button></form>"
         "<p class=\"hint\">Ví dụ: nhập IT201 hoặc \"dữ liệu\" vào ô từ khóa, rồi chọn Tìm kiếm. "
         "Xóa ô từ khóa để xem tất cả.</p></section>";

    o << "<h2 class=\"section-title\">" << list.size() << " lớp học phần phù hợp</h2>"
         "<div class=\"table-card\"><table class=\"clickable\"><thead><tr>"
         "<th>Mã HP / Mã lớp</th><th>Tên học phần</th><th>Giảng viên</th>"
         "<th>Lịch / Phòng</th><th>Sĩ số</th><th>Tình trạng</th></tr></thead><tbody>";
    if (list.empty()) {
        o << "<tr><td colspan=\"6\" class=\"empty\">Không có lớp học phần phù hợp.</td></tr>";
    }
    for (const auto& c : list) {
        std::string link = "/courses/detail?ma=" + urlEncode(c.maLHP);
        o << "<tr onclick=\"location.href='" << link << "'\"><td><a class=\"code\" href=\""
          << link << "\">" << h(c.maHP) << " / " << h(c.maLHP) << "</a></td><td>"
          << h(c.tenHP) << "</td><td>" << h(c.tenGV) << "</td><td>" << h(lichNgan(c.lich))
          << "</td><td>" << c.siSoHienTai << " / " << c.siSoToiDa << "</td><td>"
          << (c.full() ? "<span class=\"st-full\">Đã đầy</span>"
                       : "<span class=\"st-ok\">Còn chỗ</span>")
          << "</td></tr>";
    }
    o << "</tbody></table></div>"
         "<p class=\"notice\">Chọn một lớp học phần để xem thông tin chi tiết trước khi đăng ký.</p>";
    o << footer("Dữ liệu minh họa • UniSlot");

    return layout("search", "Tra cứu lớp học phần", "Tra cứu lớp học phần", ctx.sv, o.str());
}

//Chi tiet lop

std::string conditionBox(bool ok, const std::string& textOk, const std::string& textFail) {
    return std::string("<div class=\"cond ") + (ok ? "ok" : "fail") + "\">" +
           h(ok ? textOk : textFail) + "</div>";
}

std::string issueText(const CheckResult& r, const std::string& loai) {
    for (const auto& is : r.issues) if (is.loai == loai) return is.chiTiet;
    return loai;
}

std::string detailPage(Ctx& ctx, const std::string& maLHP) {
    ClassInfo c;
    std::ostringstream o;

    if (!ctx.svc->getClass(maLHP, c)) {
        o << pageHead("Chi tiết lớp học phần", "Không tìm thấy lớp học phần " + maLHP + ".")
          << "<a class=\"btn-light\" href=\"/courses\">Quay lại tra cứu</a>";
        return layout("search", "Tra cứu > Chi tiết lớp", "Chi tiết lớp", ctx.sv, o.str());
    }

    CheckResult r = ctx.svc->check(ctx.sv.maSV, maLHP);

    bool daDangKy = false, dangCho = false;
    for (const auto& is : r.issues) {
        if (is.loai == "Đã đăng ký") daDangKy = true;
        if (is.loai == "Đang chờ") dangCho = true;
    }

    std::string phong;
    for (const auto& s : c.lich) {
        if (!phong.empty()) phong += ", ";
        phong += s.phong;
    }

    o << pageHead("Chi tiết lớp học phần", "Xem thông tin, kiểm tra điều kiện và xác nhận đăng ký.");

    o << "<section class=\"card class-head\"><div><h2 class=\"class-name\">" << h(c.tenHP)
      << "</h2><div class=\"muted\">Mã học phần " << h(c.maHP) << " • " << c.soTinChi
      << " tín chỉ • Khoa " << h(c.tenKhoa) << "</div></div>";
    if (c.full()) {
        o << "<div class=\"badge badge-full\"><span>ĐÃ ĐẦY</span><strong>" << c.siSoHienTai
          << " / " << c.siSoToiDa << " sinh viên</strong></div>";
    } else {
        o << "<div class=\"badge badge-ok\"><span>CÒN CHỖ</span><strong>" << c.siSoHienTai
          << " / " << c.siSoToiDa << " sinh viên</strong></div>";
    }
    o << "</section>";

    o << "<div class=\"two-col\"><section class=\"card\"><h3>Thông tin lớp học phần</h3>"
         "<dl class=\"info\">"
         "<dt>Mã lớp học phần</dt><dd>" << h(c.maLHP) << "</dd>"
         "<dt>Giảng viên</dt><dd>" << h(c.tenGV) << "</dd>"
         "<dt>Lịch học</dt><dd>" << h(lichDai(c.lich)) << "</dd>"
         "<dt>Phòng học</dt><dd>" << h(phong.empty() ? "Chưa xếp" : phong) << "</dd>"
         "<dt>Hình thức</dt><dd>Học trực tiếp</dd>"
         "<dt>Thời gian đăng ký</dt><dd>" << (ctx.period.dangMo ? "Đang mở" : "Đã đóng")
      << "</dd></dl></section>";

    o << "<section class=\"card\"><h3>Điều kiện đăng ký</h3><p class=\"muted\">Tình trạng kiểm tra</p>"
      << conditionBox(r.tienQuyetOk, "Đạt điều kiện tiên quyết", issueText(r, "Thiếu tiên quyết"))
      << conditionBox(r.lichOk, "Không trùng lịch học", issueText(r, "Trùng lịch học"))
      << conditionBox(r.tinChiOk, "Không vượt giới hạn tín chỉ",
                      "Vượt giới hạn " + std::to_string(r.tinChiToiDa) + " tín chỉ")
      << "<p class=\"muted small\">Chỉ đăng ký khi hệ thống xác nhận hợp lệ.</p></section></div>";

    o << "<section class=\"card confirm\">";
    if (daDangKy) {
        o << "<span>Bạn đã đăng ký lớp này. Xem tại mục Kết quả đăng ký.</span>"
             "<a class=\"btn\" href=\"/results\">Xem kết quả đăng ký</a>";
    } else if (dangCho) {
        o << "<span>Bạn đang trong danh sách chờ của lớp này.</span>"
             "<a class=\"btn\" href=\"/results?tab=cho\">Xem danh sách chờ</a>";
    } else {
        o << "<span>Vui lòng kiểm tra kỹ lớp học phần trước khi xác nhận.</span>"
             "<form method=\"POST\" action=\"/courses/register\">"
             "<input type=\"hidden\" name=\"ma\" value=\"" << h(c.maLHP) << "\">"
             "<button class=\"btn\" type=\"submit\">Đăng ký học phần</button></form>";
    }
    o << "</section>" << footer("Dữ liệu minh họa • UniSlot");

    return layout("search", "Tra cứu > Chi tiết lớp", "Chi tiết lớp", ctx.sv, o.str());
}

//Ket qua dang ky

std::string resultsPage(Ctx& ctx, const crow::request& req) {
    std::string tab = param(req, "tab");
    if (tab != "cho" && tab != "huy") tab = "dk";

    auto daDK = inPeriod(ctx.svc->registered(ctx.sv.maSV), ctx.period);
    auto cho = ctx.svc->waiting(ctx.sv.maSV);
    auto huy = ctx.svc->cancelled(ctx.sv.maSV);

    std::ostringstream o;
    o << pageHead("Kết quả đăng ký học phần", "Theo dõi trạng thái đăng ký và thứ tự danh sách chờ.");

    std::string ok = param(req, "ok");
    std::string wait = param(req, "wait");
    std::string doiCu = param(req, "doi");
    std::string doiMoi = param(req, "moi");

    if (!ok.empty()) {
        ClassInfo c;
        ctx.svc->getClass(ok, c);
        o << "<div class=\"alert alert-ok\"><strong>Đăng ký lớp " << h(ok) << " thành công</strong>"
             "<span>Hệ thống đã ghi nhận lớp " << h(c.tenHP)
          << " vào danh sách đăng ký của bạn.</span></div>";
    }
    if (!wait.empty()) {
        o << "<div class=\"alert alert-ok\"><strong>Đã vào danh sách chờ lớp " << h(wait)
          << "</strong><span>Thứ tự chờ hiện tại: " << h(two(atoi(param(req, "pos").c_str())))
          << ". Hệ thống sẽ tự chuyển bạn vào lớp khi có chỗ trống.</span></div>";
    }
    if (!doiCu.empty() && !doiMoi.empty()) {
        o << "<div class=\"alert alert-ok\"><strong>Đổi lớp thành công: " << h(doiCu) << " → "
          << h(doiMoi) << "</strong><span>Lớp cũ đã được giải phóng chỗ"
          << (param(req, "chuyen") == "1"
                  ? "; sinh viên đầu danh sách chờ của lớp cũ đã được chuyển vào."
                  : ".")
          << "</span></div>";
    }

    auto tabLink = [&](const std::string& key, const std::string& label, size_t n) {
        return "<a href=\"/results?tab=" + key + "\" class=\"tab" +
               (tab == key ? " active" : "") + "\">" + label + " (" + std::to_string(n) + ")</a>";
    };
    o << "<div class=\"tabs\">" << tabLink("dk", "Đã đăng ký", daDK.size())
      << tabLink("cho", "Danh sách chờ", cho.size())
      << tabLink("huy", "Đã hủy / Từ chối", huy.size()) << "</div>";

    o << "<div class=\"table-card\"><table><thead><tr>";
    if (tab == "dk") {
        o << "<th>Mã lớp</th><th>Học phần</th><th>Số tín chỉ</th><th>Thời điểm đăng ký</th>"
             "<th>Trạng thái</th></tr></thead><tbody>";
        if (daDK.empty()) o << "<tr><td colspan=\"5\" class=\"empty\">Chưa có lớp nào.</td></tr>";
        for (const auto& c : daDK) {
            o << "<tr><td>" << classLink(c.maLHP) << "</td><td>" << h(c.tenHP) << "</td><td>"
              << c.soTinChi << "</td><td>" << h(c.ngay) << "</td><td><span class=\"st-ok\">"
              << h(c.trangThai) << "</span></td></tr>";
        }
    } else if (tab == "cho") {
        o << "<th>Mã lớp</th><th>Học phần</th><th>Thứ tự chờ</th><th>Thời điểm vào</th>"
             "<th>Trạng thái</th></tr></thead><tbody>";
        if (cho.empty()) o << "<tr><td colspan=\"5\" class=\"empty\">Không có lớp nào đang chờ.</td></tr>";
        for (const auto& c : cho) {
            o << "<tr><td>" << classLink(c.maLHP) << "</td><td>" << h(c.tenHP) << "</td><td>"
              << two(c.thuTuCho) << "</td><td>" << h(c.ngay)
              << "</td><td><span class=\"st-full\">Đang chờ</span></td></tr>";
        }
    } else {
        o << "<th>Mã lớp</th><th>Học phần</th><th>Thời điểm</th><th>Loại</th></tr></thead><tbody>";
        if (huy.empty()) o << "<tr><td colspan=\"4\" class=\"empty\">Chưa có lớp nào bị hủy.</td></tr>";
        for (const auto& c : huy) {
            o << "<tr><td>" << classLink(c.maLHP) << "</td><td>" << h(c.tenHP) << "</td><td>"
              << h(c.ngay) << "</td><td><span class=\"st-cancel\">" << h(c.trangThai)
              << "</span></td></tr>";
        }
    }
    o << "</tbody></table></div>";

    if (tab == "dk") {
        for (const auto& c : cho) {
            o << "<div class=\"card wait-box\"><strong>Danh sách chờ • " << h(c.maLHP) << " – "
              << h(c.tenHP) << "</strong><span class=\"muted\">Thứ tự chờ: " << two(c.thuTuCho)
              << ". Hệ thống xét khi lớp có chỗ trống; trạng thái chờ chưa phải đăng ký thành công."
                 "</span></div>";
        }
    }

    o << footer("Dữ liệu minh họa • UniSlot");
    return layout("results", "Kết quả đăng ký", "Kết quả đăng ký", ctx.sv, o.str());
}

//Thoi khoa bieu

std::string timetablePage(Ctx& ctx) {
    auto daDK = inPeriod(ctx.svc->registered(ctx.sv.maSV), ctx.period);

    int maxThu = 7;
    int maxBlock = 4;
    std::map<int, std::map<int, std::string>> cell;

    for (const auto& c : daDK) {
        for (const auto& s : c.lich) {
            int block = (s.tietBD - 1) / 3;         
            if (block + 1 > maxBlock) maxBlock = block + 1;
            if (s.thu > maxThu) maxThu = s.thu;

            bool lechKhung = !((s.tietBD - 1) % 3 == 0 && s.tietKT == s.tietBD + 2);
            std::string extra = lechKhung
                ? "<em>Tiết " + std::to_string(s.tietBD) + "–" + std::to_string(s.tietKT) + "</em>"
                : "";

            cell[block][s.thu] += "<div class=\"tt-item\"><strong>" + h(c.maLHP) +
                "</strong><span>" + h(c.tenHP) + "</span>" + extra +
                "<small>Phòng " + h(s.phong) + "</small></div>";
        }
    }

    std::ostringstream o;
    o << pageHead("Thời khóa biểu dự kiến",
                  "Các lớp đã đăng ký hợp lệ trong " + hocKyThuong(ctx.period.tenHocKy) +
                  " • Năm học " + namHocDep(ctx.period.namHoc));

    o << "<section class=\"card tt-bar\"><strong>" << h(ctx.period.tenHocKy) << " – "
      << h(namHocDep(ctx.period.namHoc)) << "</strong><div class=\"tt-tools\">"
         "<select><option>Xem cả học kỳ</option></select>"
         "<button class=\"btn-light\" onclick=\"window.print()\">In thời khóa biểu</button>"
         "</div></section>";

    o << "<div class=\"table-card\"><table class=\"tt\"><thead><tr><th>Tiết</th>";
    for (int thu = 2; thu <= maxThu; thu++) o << "<th>" << tenThu(thu) << "</th>";
    o << "</tr></thead><tbody>";
    for (int b = 0; b < maxBlock; b++) {
        o << "<tr><th>Tiết " << (b * 3 + 1) << "–" << (b * 3 + 3) << "</th>";
        for (int thu = 2; thu <= maxThu; thu++) {
            o << "<td>" << cell[b][thu] << "</td>";
        }
        o << "</tr>";
    }
    o << "</tbody></table></div>"
         "<p class=\"notice\">Lưu ý: Các lớp trong danh sách chờ chưa được thêm vào thời khóa biểu.</p>";
    o << footer("Dữ liệu minh họa • UniSlot");

    return layout("timetable", "Thời khóa biểu", "Thời khóa biểu", ctx.sv, o.str());
}

//Huy / Doi lop

std::string cancelPage(Ctx& ctx, const crow::request& req, const std::string& thongBaoLoi = "") {
    auto daDK = inPeriod(ctx.svc->registered(ctx.sv.maSV), ctx.period);
    std::string doi = param(req, "doi");

    std::ostringstream o;
    o << pageHead("Hủy / Đổi lớp học phần", "");

    std::string huy = param(req, "huy");
    if (!huy.empty()) {
        o << "<div class=\"alert alert-ok\"><strong>Đã hủy lớp " << h(huy) << "</strong><span>"
          << (param(req, "chuyen") == "1"
                  ? "Sinh viên đầu danh sách chờ của lớp đã được tự động chuyển vào lớp."
                  : "Chỗ trống đã được trả lại cho lớp.")
          << "</span></div>";
    }
    if (!thongBaoLoi.empty()) {
        o << "<div class=\"alert alert-error\"><strong>Không thực hiện được</strong><span>"
          << h(thongBaoLoi) << "</span></div>";
    }

    o << "<div class=\"alert alert-warn\"><strong>Thời gian điều chỉnh đăng ký</strong>"
         "<span>Chỉ được hủy hoặc đổi lớp khi đợt điều chỉnh còn hiệu lực ("
      << h(ctx.period.tuNgay) << " – " << h(ctx.period.denNgay) << ").</span></div>";

    o << "<h2 class=\"section-title\">Lớp học phần đã đăng ký</h2>"
         "<div class=\"table-card\"><table><thead><tr><th>Mã lớp</th><th>Tên học phần</th>"
         "<th>Thời gian</th><th>Thao tác</th></tr></thead><tbody>";
    if (daDK.empty()) o << "<tr><td colspan=\"4\" class=\"empty\">Bạn chưa đăng ký lớp nào.</td></tr>";

    ClassInfo dangDoi;
    bool coDoi = false;
    for (const auto& c : daDK) {
        if (c.maLHP == doi) { dangDoi = c; coDoi = true; }
        std::string lich;
        for (const auto& s : c.lich) {
            if (!lich.empty()) lich += "; ";
            lich += tenThu(s.thu) + " • tiết " + std::to_string(s.tietBD) + "–" +
                    std::to_string(s.tietKT);
        }
        o << "<tr" << (c.maLHP == doi ? " class=\"selected\"" : "") << "><td>"
          << classLink(c.maLHP) << "</td><td>" << h(c.tenHP) << "</td><td>" << h(lich)
          << "</td><td><div class=\"row-actions\"><a href=\"/cancel?doi=" << urlEncode(c.maLHP)
          << "#doi-lop\">Đổi lớp</a>"
             "<form method=\"POST\" action=\"/cancel\" onsubmit=\"return confirm('Hủy đăng ký lớp "
          << h(c.maLHP) << "?')\"><input type=\"hidden\" name=\"ma\" value=\"" << h(c.maLHP)
          << "\"><button type=\"submit\" class=\"link-btn\">Hủy</button></form></div></td></tr>";
    }
    o << "</tbody></table></div>";

    o << "<section class=\"card change\" id=\"doi-lop\"><div class=\"label-blue\">ĐỔI LỚP HỌC PHẦN</div>";
    if (!coDoi) {
        o << "<p class=\"muted\">Chọn \"Đổi lớp\" ở bảng trên để chọn lớp mới cùng học phần.</p>";
    } else {
        auto khac = ctx.svc->sameCourseClasses(dangDoi.maLHP);
        o << "<p>Lớp hiện tại: <strong>" << h(dangDoi.maLHP) << " – " << h(dangDoi.tenHP)
          << "</strong></p>";
        if (khac.empty()) {
            o << "<p class=\"muted\">Học phần này hiện không có lớp nào khác để đổi.</p>";
        } else {
            o << "<form method=\"POST\" action=\"/change\" class=\"change-row\">"
                 "<input type=\"hidden\" name=\"cu\" value=\"" << h(dangDoi.maLHP) << "\">"
                 "<select name=\"moi\" required><option value=\"\">Chọn lớp mới cùng học phần...</option>";
            for (const auto& k : khac) {
                o << "<option value=\"" << h(k.maLHP) << "\">" << h(k.maLHP) << " • "
                  << h(lichNgan(k.lich)) << " • " << k.siSoHienTai << "/" << k.siSoToiDa
                  << (k.full() ? " (đã đầy)" : "") << "</option>";
            }
            o << "</select><button class=\"btn\" type=\"submit\">Xác nhận đổi lớp</button></form>";
        }
        o << "<p class=\"muted small\">Hệ thống kiểm tra lớp mới trước khi giải phóng lớp cũ.</p>";
    }
    o << "</section>" << footer("Dữ liệu minh họa • UniSlot");

    return layout("cancel", "Hủy và điều chỉnh học phần", "Hủy / Đổi lớp", ctx.sv, o.str());
}

std::string readFileText(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

} 

//Dang ky route

void registerStudentRoutes(crow::SimpleApp& app, GetUserFn getUser) {

    CROW_ROUTE(app, "/static/student.css")([] {
        crow::response res(readFileText("static/student.css"));
        res.set_header("Content-Type", "text/css; charset=utf-8");
        return res;
    });

    CROW_ROUTE(app, "/dashboard")([getUser](const crow::request& req) {
        Ctx ctx; crow::response res;
        if (!openCtx(req, getUser, ctx, res)) return res;
        return html(dashboardPage(ctx));
    });

    CROW_ROUTE(app, "/courses")([getUser](const crow::request& req) {
        Ctx ctx; crow::response res;
        if (!openCtx(req, getUser, ctx, res)) return res;
        return html(searchPage(ctx, req));
    });

    CROW_ROUTE(app, "/courses/detail")([getUser](const crow::request& req) {
        Ctx ctx; crow::response res;
        if (!openCtx(req, getUser, ctx, res)) return res;
        return html(detailPage(ctx, param(req, "ma")));
    });

    CROW_ROUTE(app, "/courses/register").methods(crow::HTTPMethod::POST)
    ([getUser](const crow::request& req) {
        Ctx ctx; crow::response res;
        if (!openCtx(req, getUser, ctx, res)) return res;
        std::string ma = parseForm(req.body)["ma"];
        CheckResult r;
        if (ctx.svc->registerClass(ctx.sv.maSV, ma, r)) {
            return redirect("/results?ok=" + urlEncode(ma));
        }
        return html(errorPage(ctx, ma, r, "Đăng ký học phần không thành công",
                              "/courses", "Quay lại tra cứu"));
    });

    CROW_ROUTE(app, "/courses/waitlist").methods(crow::HTTPMethod::POST)
    ([getUser](const crow::request& req) {
        Ctx ctx; crow::response res;
        if (!openCtx(req, getUser, ctx, res)) return res;
        std::string ma = parseForm(req.body)["ma"];
        CheckResult r;
        int viTri = 0;
        if (ctx.svc->joinWaitlist(ctx.sv.maSV, ma, r, viTri)) {
            return redirect("/results?tab=cho&wait=" + urlEncode(ma) +
                            "&pos=" + std::to_string(viTri));
        }
        return html(errorPage(ctx, ma, r, "Không thể vào danh sách chờ",
                              "/courses", "Quay lại tra cứu"));
    });

    CROW_ROUTE(app, "/results")([getUser](const crow::request& req) {
        Ctx ctx; crow::response res;
        if (!openCtx(req, getUser, ctx, res)) return res;
        return html(resultsPage(ctx, req));
    });

    CROW_ROUTE(app, "/timetable")([getUser](const crow::request& req) {
        Ctx ctx; crow::response res;
        if (!openCtx(req, getUser, ctx, res)) return res;
        return html(timetablePage(ctx));
    });

    CROW_ROUTE(app, "/cancel").methods(crow::HTTPMethod::GET, crow::HTTPMethod::POST)
    ([getUser](const crow::request& req) {
        Ctx ctx; crow::response res;
        if (!openCtx(req, getUser, ctx, res)) return res;

        if (req.method == crow::HTTPMethod::POST) {
            std::string ma = parseForm(req.body)["ma"];
            if (!ctx.period.dangMo) {
                return html(cancelPage(ctx, req, "Đợt đăng ký đã đóng, không thể hủy lớp."));
            }
            std::string chuyen;
            if (!ctx.svc->cancelClass(ctx.sv.maSV, ma, chuyen)) {
                return html(cancelPage(ctx, req, "Bạn chưa đăng ký lớp " + ma + "."));
            }
            return redirect("/cancel?huy=" + urlEncode(ma) +
                            "&chuyen=" + (chuyen.empty() ? "0" : "1"));
        }
        return html(cancelPage(ctx, req));
    });

    CROW_ROUTE(app, "/change").methods(crow::HTTPMethod::POST)
    ([getUser](const crow::request& req) {
        Ctx ctx; crow::response res;
        if (!openCtx(req, getUser, ctx, res)) return res;
        auto form = parseForm(req.body);
        std::string cu = form["cu"];
        std::string moi = form["moi"];
        CheckResult r;
        std::string chuyen;
        if (ctx.svc->changeClass(ctx.sv.maSV, cu, moi, r, chuyen)) {
            return redirect("/results?doi=" + urlEncode(cu) + "&moi=" + urlEncode(moi) +
                            "&chuyen=" + (chuyen.empty() ? "0" : "1"));
        }
        return html(errorPage(ctx, moi.empty() ? cu : moi, r, "Đổi lớp không thành công",
                              "/cancel?doi=" + urlEncode(cu), "Quay lại Hủy / Đổi lớp"));
    });
}
