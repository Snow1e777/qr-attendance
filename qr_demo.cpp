#include <iostream>
#include <string>
using namespace std;

int main() {
    int lesson_number;
    string extra_text;
    bool correct_input = false;

    cout << "Please enter your lesson number: ";
    cin >> lesson_number;

    if (!cin.fail()) {
        getline(cin, extra_text);

        if (extra_text.empty()) {
            correct_input = true;
        }
    }

    if (!correct_input) {
        cout << "Please enter a whole number only!" << endl;
    }
    else if (lesson_number <= 0) {
        cout << "Lesson number must be greater than zero!" << endl;
    }
    else {
        cout << "Lesson number: " << lesson_number << endl;
    }

    return 0;
}
