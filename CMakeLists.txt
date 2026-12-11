cmake_minimum_required(VERSION 3.16)
project(UniSlot LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: tranh xung dot windows.h voi asio, bat UTF-8 cho MSVC
add_compile_definitions(_WIN32_WINNT=0x0A00 WIN32_LEAN_AND_MEAN NOMINMAX)
if(MSVC)
    add_compile_options(/utf-8)
endif()

# ---------- Asio (Crow can thu vien nay) ----------
# Neu da co san trong third_party/asio thi dung, khong thi tu tai ve
if(EXISTS "${CMAKE_SOURCE_DIR}/third_party/asio/include/asio.hpp")
    set(ASIO_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/third_party/asio/include")
else()
    include(FetchContent)
    FetchContent_Declare(asio
        URL https://github.com/chriskohlhoff/asio/archive/refs/tags/asio-1-28-1.tar.gz)
    FetchContent_MakeAvailable(asio)
    set(ASIO_INCLUDE_DIR "${asio_SOURCE_DIR}/asio/include")
endif()

set(COMMON_SOURCES
    auth/login.cpp
    auth/password.cpp
    database/database.cpp
)

# ---------- Web chinh ----------
add_executable(UniSlotWeb
    WEB/web_server.cpp
    ${COMMON_SOURCES}
    dashboard/admin_dashboard.cpp
    dashboard/admin_accounts.cpp
    dashboard/admin_courses.cpp
    dashboard/admin_classes.cpp
    dashboard/admin_registration_periods.cpp
    student/db.cpp
    student/student_service.cpp
    student/student_pages.cpp
)
target_include_directories(UniSlotWeb PRIVATE
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/third_party/Crow/include
    ${ASIO_INCLUDE_DIR}
)
target_link_libraries(UniSlotWeb PRIVATE odbc32 bcrypt ws2_32 mswsock shell32)
if(MINGW)
    target_link_options(UniSlotWeb PRIVATE -static)
endif()

# ---------- Tao tai khoan mau (chay 1 lan) ----------
add_executable(SeedAccounts auth/seed_accounts.cpp ${COMMON_SOURCES})
target_include_directories(SeedAccounts PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(SeedAccounts PRIVATE odbc32 bcrypt)
if(MINGW)
    target_link_options(SeedAccounts PRIVATE -static)
endif()
