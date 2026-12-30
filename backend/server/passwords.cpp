#include "passwords.h"
#include <stdexcept>
#include <windows.h>
#include <bcrypt.h>

using namespace std;

//Windows does the encryption, here we only call it (bcrypt = библиотека Windows)
void check(NTSTATUS status) {
    if (status<0) throw runtime_error("Windows encryption error.");
}

unsigned char* bytes(const string &text) {
    return (unsigned char*)text.data();
}

//1.Bytes to text (например 255 = ff)
string toHex(const unsigned char data[], int n) {
    string digits = "0123456789abcdef", text;

    for (int i = 0; i<n; i++) {
        text += digits[data[i] / 16];
        text += digits[data[i] % 16];
    }

    return text;
}

//2.Random text for salt and token (не больше 32 байт)
string randomHex(int n) {
    unsigned char data[32];
    if (n<1||n>32) throw runtime_error("Wrong random size.");

    check(BCryptGenRandom(nullptr, data, n, BCRYPT_USE_SYSTEM_PREFERRED_RNG));
    return toHex(data, n);
}

//3.Token hash (SHA-256)
string tokenHash(const string &token) {
    unsigned char data[32];
    check(BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, bytes(token), (ULONG)token.size(), data, 32));
    return toHex(data, 32);
}

//4.Password hash, 600000 rounds make guessing slow (медленно подбирать)
string passwordHash(const string &password, const string &salt) {
    unsigned char data[32];
    check(BCryptDeriveKeyPBKDF2(BCRYPT_HMAC_SHA256_ALG_HANDLE, bytes(password), (ULONG)password.size(),
                                bytes(salt), (ULONG)salt.size(), 600000, data, 32, 0));
    return toHex(data, 32);
}

//5.Compare all letters, do not stop early (время не выдаёт ответ)
bool sameText(const string &a, const string &b) {
    if (a.size() != b.size()) return false;

    int different = 0;
    for (size_t i = 0; i<a.size(); i++) {
        if (a[i] != b[i]) different++;
    }

    return different == 0;
}
