#include "qr.hpp"
#include <algorithm>
#include <stdexcept>
using namespace std;
using namespace std::chrono;

namespace qr_attendance {

string Module::manual_code() {
    string digits;

    while (digits.size() < 8) {
        for (char symbol : new_token()) {
            if (symbol >= '0' && symbol <= '9') {
                digits += symbol;
            }
        }
    }

    return digits.substr(0, 8);
}

static string make_link(const string& lesson_link, const string& token) {
    if (lesson_link.find('?') == string::npos) {
        return lesson_link + "?qr=" + token;
    }
    else {
        return lesson_link + "&qr=" + token;
    }
}

Image Module::current(const string& lesson_id, const string& lesson_link) {
    if (lesson_id.empty() || lesson_id.size() > 128 || !correct_link(lesson_link)) {
        throw invalid_argument("Wrong lesson number or link");
    }

    lock_guard<mutex> lock(data_mutex);
    auto current_time = now();
    remove_expired(current_time);
    Lesson& lesson = lessons[lesson_id];

    if (!lesson.codes.empty() && lesson.link != lesson_link) {
        throw invalid_argument("The lesson link has changed");
    }

    if (lesson.codes.empty() || current_time - lesson.codes.back().created >= rotation) {
        Code code;
        code.token = new_token();
        code.digits = manual_code();
        code.created = current_time;

        lesson.link = lesson_link;
        lesson.png = make_png(make_link(lesson_link, code.token));
        lesson.codes.push_back(code);
    }

    const Code& last = lesson.codes.back();
    auto age = duration_cast<milliseconds>(now() - last.created);

    Image image;
    image.url = make_link(lesson_link, last.token);
    image.manualCode = last.digits;
    image.token = last.token;
    image.png = lesson.png;
    image.refresh_in = max(0ms, rotation - age);
    image.valid_for = max(0ms, lifetime - age);
    return image;
}

bool Module::accepts(const string& lesson_id, const string& entered_code) const {
    lock_guard<mutex> lock(data_mutex);

    if (lessons.count(lesson_id) == 0) {
        return false;
    }

    auto current_time = now();
    for (const Code& code : lessons.at(lesson_id).codes) {
        auto age = duration_cast<milliseconds>(current_time - code.created);
        if (current_time >= code.created && codeMatches(entered_code, code.digits, code.token, age.count())) {
            return true;
        }
    }

    return false;
}

bool Module::mayTry(int student_id) {
    lock_guard<mutex> lock(data_mutex);
    Attempts& student = attempts[student_id];
    auto current_time = now();

    if (student.mistakes == 0 || current_time - student.start >= minutes(1)) {
        student.start = current_time;
        student.mistakes = 0;
    }

    return student.mistakes < 8;
}

void Module::recordMiss(int student_id) {
    lock_guard<mutex> lock(data_mutex);
    attempts[student_id].mistakes++;
}

void Module::close(const string& lesson_id) {
    lock_guard<mutex> lock(data_mutex);
    lessons.erase(lesson_id);
}

}
