
#include "password.h"

#include <windows.h>
#include <bcrypt.h>
#include <cstdint>

#pragma comment(lib, "bcrypt.lib")

namespace {
    constexpr ULONG SALT_SIZE = 16;
    constexpr ULONG HASH_SIZE = 32;
    constexpr ULONG ITERATIONS = 600000;

    bool deriveKey(
        const std::string& password,
        const unsigned char* salt,
        unsigned char* output
    ) {
        BCRYPT_ALG_HANDLE algorithm = nullptr;

        NTSTATUS status = BCryptOpenAlgorithmProvider(
            &algorithm,
            BCRYPT_SHA256_ALGORITHM,
            nullptr,
            BCRYPT_ALG_HANDLE_HMAC_FLAG
        );

        if (status < 0) return false;

        status = BCryptDeriveKeyPBKDF2(
            algorithm,
            reinterpret_cast<PUCHAR>(
                const_cast<char*>(password.data())
            ),
            static_cast<ULONG>(password.size()),
            const_cast<PUCHAR>(salt),
            SALT_SIZE,
            ITERATIONS,
            output,
            HASH_SIZE,
            0
        );

        BCryptCloseAlgorithmProvider(algorithm, 0);

        return status >= 0;
    }
}

std::vector<unsigned char> hashPassword(
    const std::string& password
) {
    std::vector<unsigned char> result(
        SALT_SIZE + HASH_SIZE
    );

    
    NTSTATUS status = BCryptGenRandom(
        nullptr,
        result.data(),
        SALT_SIZE,
        BCRYPT_USE_SYSTEM_PREFERRED_RNG
    );

    if (status < 0) return {};

   
    if (!deriveKey(
        password,
        result.data(),
        result.data() + SALT_SIZE
    )) {
        return {};
    }

    return result;
}

bool verifyPassword(
    const std::string& password,
    const std::vector<unsigned char>& storedHash
) {
    if (storedHash.size() != SALT_SIZE + HASH_SIZE) {
        return false;
    }

    unsigned char calculated[HASH_SIZE] = {};

    if (!deriveKey(
        password,
        storedHash.data(),
        calculated
    )) {
        return false;
    }

    unsigned char difference = 0;

    for (ULONG i = 0; i < HASH_SIZE; i++) {
        difference |= calculated[i] ^
            storedHash[SALT_SIZE + i];
    }

    SecureZeroMemory(calculated, sizeof(calculated));

    return difference == 0;
}
