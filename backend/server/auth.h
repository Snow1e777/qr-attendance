#pragma once
#include <ctime>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

struct sqlite3;

const string DATA_FOLDER = "QR-Class-data";
const string DATA_FILE = "QR-Class-data/attendance.db";

namespace auth {

//Error with a code for the browser (401, 403, 404...)
struct Error : runtime_error {
    int status;
    Error(int code, const string &message) : runtime_error(message), status(code) {}
};

struct User {
    int accountId = 0; //student is above 0 (у преподавателя 0 или меньше)
    bool signedIn = false, professor = false, discoverable = false;
    string name, number, group, widgets;
};

//Wrong passwords from one address
struct Tries {
    string ip;
    time_t start;
    int count;
};

struct Auth {
    sqlite3 *db = nullptr;
    vector<Tries> tries;
    bool demoPassword = false; //professor password was not changed

    void open();
    bool isDemo();
    void addAccount(int id, const string &name, const string &username, const string &password);
    bool activated(int studentId);
    bool hasDemoPassword();
    void changePassword(const string &password);

    void createProfessor(const string &name, const string &username, const string &password);
    void saveWidgets(int id, const string &widgets);
    //Code for a new student, works 24 hours (код приглашения)
    string invite(int studentId);
    string activate(const string &number, const string &code, const string &username,
                    const string &password, const string &ip);
    string newToken(int accountId);

    bool tooManyTries(const string &ip);
    void addTry(const string &ip);

    //Returns a token for the cookie (токен = пропуск на 7 дней)
    string login(bool professor, const string &username, const string &password, const string &ip);
    User findUser(const string &token);
    void logout(const string &token);
};
}
