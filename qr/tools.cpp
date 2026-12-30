#include "qr.hpp"
#include "qrcodegen.hpp"
#include <cstdlib>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#endif

#define STB_IMAGE_WRITE_STATIC
#define STBI_WRITE_NO_STDIO
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"

using namespace std;

namespace qr_attendance {

string Module::new_token() {
    unsigned char bytes[16];
    string symbols = "0123456789abcdef";
    string token;

#ifdef _WIN32
    if (BCryptGenRandom(nullptr, bytes, sizeof(bytes), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) {
        throw runtime_error("Cannot generate a code");
    }
#else
    ifstream source("/dev/urandom", ios::binary);
    if (!source.read(reinterpret_cast<char*>(bytes), sizeof(bytes))) {
        throw runtime_error("Cannot generate a code");
    }
#endif

    for (int i = 0; i < 16; i++) {
        token += symbols[bytes[i] / 16];
        token += symbols[bytes[i] % 16];
    }

    return token;
}

bool Module::correct_link(const string& link) {
    size_t start;

    if (link.substr(0, 7) == "http://") {
        start = 7;
    }
    else if (link.substr(0, 8) == "https://") {
        start = 8;
    }
    else {
        return false;
    }

    if (link.size() <= start || link.size() > 1024) {
        return false;
    }

    if (link.find_first_of("/?#:", start) == start || link.find_first_of("#\\") != string::npos) {
        return false;
    }

    if (link.find("?qr=") != string::npos || link.find("&qr=") != string::npos) {
        return false;
    }

    for (unsigned char symbol : link) {
        if (symbol <= 32 || symbol == 127) {
            return false;
        }
    }

    return true;
}

string Module::make_png(const string& link) {
    using qrcodegen::QrCode;

    QrCode code = QrCode::encodeText(link.c_str(), QrCode::Ecc::MEDIUM);
    int scale = 10;
    int border = 4;
    int size = (code.getSize() + 2 * border) * scale;
    int length = 0;
    vector<unsigned char> pixels(size * size, 255);

    for (int y = border * scale; y < size - border * scale; y++) {
        for (int x = border * scale; x < size - border * scale; x++) {
            int column = x / scale - border;
            int row = y / scale - border;

            if (code.getModule(column, row)) {
                pixels[y * size + x] = 0;
            }
        }
    }

    unique_ptr<unsigned char, decltype(&free)> png(
        stbi_write_png_to_mem(pixels.data(), size, size, size, 1, &length), &free);

    if (!png || length <= 0) {
        throw runtime_error("Cannot create the image");
    }

    return string(reinterpret_cast<const char*>(png.get()), length);
}

void Image::save_png(const string& path) const {
    ofstream output;
    output.exceptions(ios::badbit | ios::failbit);
    output.open(path, ios::binary);
    output.write(png.data(), static_cast<streamsize>(png.size()));
    output.close();
}

Module::Module(function<Clock::time_point()> get_time) {
    if (!get_time) {
        throw invalid_argument("Missing clock");
    }

    now = get_time;
}

void Module::remove_expired(Clock::time_point current_time) {
    for (auto it = lessons.begin(); it != lessons.end();) {
        auto& codes = it->second.codes;
        while (!codes.empty() && current_time - codes.front().created >= lifetime) {
            codes.pop_front();
        }

        if (codes.empty()) {
            it = lessons.erase(it);
        }
        else {
            it++;
        }
    }
}

}
