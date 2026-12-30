#include "codes.h"
using namespace std;

string displayCode(int lesson_number, const string& digits) {
    return to_string(lesson_number) + "-" + digits;
}

bool correctFormat(const string& code) {
    if (code.size() != 8 && code.size() != 32) {
        return false;
    }

    for (char symbol : code) {
        bool digit = symbol >= '0' && symbol <= '9';
        bool qr_letter = code.size() == 32 && symbol >= 'a' && symbol <= 'f';

        if (!digit && !qr_letter) {
            return false;
        }
    }

    return true;
}

bool codeMatches(const string& entered_code, const string& digits,
                 const string& token, long long age_ms) {
    if (age_ms < 0 || age_ms >= VALID_SECONDS * 1000) {
        return false;
    }
    else if (!correctFormat(entered_code)) {
        return false;
    }
    else if (entered_code.size() == 8) {
        return entered_code == digits;
    }
    else {
        return entered_code == token;
    }
}
