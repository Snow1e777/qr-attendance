#include <iostream>
#include <string>
#include <filesystem>
#include "qr.hpp"
using namespace std;

int main() {
    int lesson_number;
    string lesson_id, entered_code, extra_text;
    bool correct_code = false;
    qr_attendance::Module qr;

    cout << "Please enter your lesson number: ";
    cin >> lesson_number;
    getline(cin, extra_text);

    if (cin.fail() || lesson_number <= 0 || !extra_text.empty()) {
        cout << "Wrong lesson number!" << endl;
        return 0;
    }

    lesson_id = to_string(lesson_number);
    auto image = qr.current(lesson_id, "http://127.0.0.1:18080/checkin/" + lesson_id);
    image.save_png("qr_demo.png");

    cout << "Your QR code is saved here: " << filesystem::absolute("qr_demo.png").u8string() << endl;
    cout << "Lesson code: " << displayCode(lesson_number, image.manualCode) << endl;
    cout << "Please enter the 8 digits after the dash: ";
    getline(cin, entered_code);

    if (entered_code.size() == 8) {
        correct_code = qr.accepts(lesson_id, entered_code);
    }

    if (correct_code) {
        cout << "Your code is correct!" << endl;
    }
    else {
        cout << "Your code is incorrect or expired!" << endl;
    }

    qr.close(lesson_id);
    return 0;
}
