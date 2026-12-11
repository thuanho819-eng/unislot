
#ifndef PASSWORD_H
#define PASSWORD_H

#include <string>
#include <vector>

std::vector<unsigned char> hashPassword(
    const std::string& password
);

bool verifyPassword(
    const std::string& password,
    const std::vector<unsigned char>& storedHash
);

#endif
