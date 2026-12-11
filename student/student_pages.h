#ifndef STUDENT_PAGES_H
#define STUDENT_PAGES_H

#include <functional>
#include "crow.h"
#include "../auth/login.h"

using GetUserFn = std::function<bool(const crow::request&, User&)>;

void registerStudentRoutes(crow::SimpleApp& app, GetUserFn getUser);

#endif
