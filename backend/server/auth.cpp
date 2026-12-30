#include "auth.h"
#include "passwords.h"
#include "database.h"
#include "statement.h"
#include "sql.h"
#include <filesystem>

using namespace std;
using attendance::Statement;
using attendance::Transaction;
using attendance::columnText;
using attendance::execute;

namespace auth {

//1.Demo accounts
void Auth::addAccount(int id, const string &name, const string &username, const string &password) {
    if (username.size()>64) throw Error(400, "Username is too long.");
    if (password.size()<8||password.size()>128) throw Error(400, "Use a password of 8 to 128 characters.");

    //salt = random text, same passwords get different hashes (соль)
    string salt = randomHex(16);

    Statement insert(db, "INSERT INTO accounts(id, student_id, lecturer_name, username, password_hash, salt) "
                         "VALUES (?1, CASE WHEN ?1>0 THEN ?1 END, CASE WHEN ?1<=0 THEN ?2 END, ?3, ?4, ?5)");
    insert.bindInt(1, id);
    insert.bindText(2, name);
    insert.bindText(3, username);
    insert.bindText(4, passwordHash(password, salt));
    insert.bindText(5, salt);
    insert.step("That username is already taken. Choose another one.");
}

//2.Open database (таблицы создаёт код участника 3)
void Auth::open() {
    filesystem::create_directories(DATA_FOLDER);
    attendance::Database tables(DATA_FILE);

    if (sqlite3_open(DATA_FILE.c_str(), &db) != SQLITE_OK) throw runtime_error("Cannot open the database.");
    sqlite3_busy_timeout(db, 3000);
    execute(db, "PRAGMA foreign_keys = ON");

    Statement accounts(db, "SELECT 1 FROM accounts");
    if (accounts.step() == SQLITE_ROW) {
        demoPassword = hasDemoPassword();
        return;
    }

    //Transaction = all or nothing (при ошибке всё отменится)
    Transaction change(db);
    execute(db, demoSql);
    addAccount(0, "Demo Professor", "professor", "Teach2026!");
    addAccount(-1, "Second Professor", "professor2", "Teach2026!");
    addAccount(1, "", "student", "Learn2026!");
    change.commit();
    demoPassword = true;
}

bool Auth::isDemo() {
    Statement table(db, "SELECT 1 FROM sqlite_master WHERE type = 'table' AND name = 'demo_workspace'");
    if (table.step() != SQLITE_ROW) return false;

    Statement query(db, "SELECT 1 FROM demo_workspace");
    return query.step() == SQLITE_ROW;
}

//Can this student sign in (для списка участника 4)
bool Auth::activated(int studentId) {
    Statement query(db, "SELECT 1 FROM accounts WHERE student_id = ?");
    query.bindInt(1, studentId);
    return query.step() == SQLITE_ROW;
}

//Compare with the password from the code (пароль ещё старый?)
bool Auth::hasDemoPassword() {
    Statement query(db, "SELECT password_hash, salt FROM accounts WHERE id = 0");
    if (query.step() != SQLITE_ROW) return false;

    string hash = passwordHash("Teach2026!", columnText(query.get(), 1));
    return sameText(hash, columnText(query.get(), 0));
}

//Both professors get the new password (старые входы удаляются)
void Auth::changePassword(const string &password) {
    int ids[] = {0, -1};
    Transaction change(db);

    for (int id : ids) {
        string salt = randomHex(16);
        Statement update(db, "UPDATE accounts SET password_hash = ?, salt = ? WHERE id = ?");
        update.bindText(1, passwordHash(password, salt));
        update.bindText(2, salt);
        update.bindInt(3, id);
        update.step();
    }

    execute(db, "DELETE FROM sessions WHERE account_id<=0");
    change.commit();
    demoPassword = false;
}

//3.Wrong passwords (10 ошибок в минуту с одного адреса)
bool Auth::tooManyTries(const string &ip) {
    for (int i = 0; i<(int)tries.size(); i++) {
        if (tries[i].ip == ip) return tries[i].count>=10&&time(nullptr) - tries[i].start<60;
    }

    return false;
}

void Auth::addTry(const string &ip) {
    time_t now = time(nullptr);

    for (int i = 0; i<(int)tries.size(); i++) {
        if (tries[i].ip == ip) {
            //New minute, count again (прошла минута)
            if (now - tries[i].start>=60) {
                tries[i].start = now;
                tries[i].count = 0;
            }
            tries[i].count++;
            return;
        }
    }

    tries.push_back({ip, now, 1});
}

//4.Login
string Auth::login(bool professor, const string &username, const string &password, const string &ip) {
    if (tooManyTries(ip)) throw Error(429, "Too many attempts. Try again in a minute.");

    //? = place for the username (так нельзя подставить чужой SQL)
    string sql = "SELECT id, password_hash, salt FROM accounts WHERE username = ? AND ";
    if (professor) sql += "id<=0";
    else sql += "id>0";

    Statement query(db, sql.c_str());
    query.bindText(1, username);
    bool found = query.step() == SQLITE_ROW;

    //Make the hash even without a user (время ответа одинаковое)
    string salt = "00000000000000000000000000000000", saved;
    if (found) {
        saved = columnText(query.get(), 1);
        salt = columnText(query.get(), 2);
    }

    bool correct = sameText(passwordHash(password, salt), saved);
    if (!found||!correct) {
        addTry(ip);
        throw Error(401, "Check your role, username and password.");
    }

    return newToken(sqlite3_column_int(query.get(), 0));
}

//Browser gets the token, database keeps only its hash (в базе только хеш)
string Auth::newToken(int accountId) {
    string token = randomHex(32);
    execute(db, "DELETE FROM sessions WHERE expires_at <= unixepoch()");

    Statement insert(db, "INSERT INTO sessions(token_hash, account_id, expires_at) "
                         "VALUES (?, ?, unixepoch('now', '+7 days'))");
    insert.bindText(1, tokenHash(token));
    insert.bindInt(2, accountId);
    insert.step();

    return token;
}

//5.Who is it (ищем пользователя по токену)
User Auth::findUser(const string &token) {
    User user;
    if (token.size() != 64) return user;

    Statement query(db, "SELECT accounts.id, lecturer_name, students.name, student_number, widgets, discoverable, "
                        "(SELECT group_concat(name, ', ') FROM enrollments JOIN groups ON groups.id = group_id "
                        "WHERE enrollments.student_id = students.id) "
                        "FROM sessions JOIN accounts ON accounts.id = account_id "
                        "LEFT JOIN students ON students.id = accounts.student_id "
                        "WHERE token_hash = ? AND expires_at > unixepoch()");
    query.bindText(1, tokenHash(token));
    if (query.step() != SQLITE_ROW) return user;

    user.signedIn = true;
    user.accountId = sqlite3_column_int(query.get(), 0);
    user.professor = user.accountId<=0;
    user.widgets = columnText(query.get(), 4);

    if (user.professor) user.name = columnText(query.get(), 1);
    else {
        user.name = columnText(query.get(), 2);
        user.number = columnText(query.get(), 3);
        user.discoverable = sqlite3_column_int(query.get(), 5) == 1;
        user.group = columnText(query.get(), 6);
    }

    return user;
}

void Auth::logout(const string &token) {
    Statement remove(db, "DELETE FROM sessions WHERE token_hash = ?");
    remove.bindText(1, tokenHash(token));
    remove.step();
}

//6.New professor (номера идут вниз: 0, -1, -2...)
void Auth::createProfessor(const string &name, const string &username, const string &password) {
    Statement query(db, "SELECT min(id) - 1 FROM accounts WHERE id<=0");
    query.step();
    addAccount(sqlite3_column_int(query.get(), 0), name, username, password);
}

void Auth::saveWidgets(int id, const string &widgets) {
    string good[] = {"none", "trend", "status", "trend,status", "status,trend"};
    bool found = false;
    for (const string &item : good) {
        if (item == widgets) found = true;
    }
    if (!found) throw Error(400, "Wrong widgets.");

    Statement update(db, "UPDATE accounts SET widgets = ? WHERE id = ?");
    update.bindText(1, widgets);
    update.bindInt(2, id);
    update.step();
}

//7.Invite student (старый вход этого студента удаляется)
string Auth::invite(int studentId) {
    string code = randomHex(8);
    Transaction change(db);

    Statement insert(db, "INSERT OR REPLACE INTO invitations(student_id, code_hash, expires_at) "
                         "VALUES (?, ?, unixepoch('now', '+1 day'))");
    insert.bindInt(1, studentId);
    insert.bindText(2, tokenHash(code));
    insert.step();

    Statement remove(db, "DELETE FROM accounts WHERE student_id = ?");
    remove.bindInt(1, studentId);
    remove.step();

    Statement hide(db, "UPDATE students SET discoverable = 0 WHERE id = ?");
    hide.bindInt(1, studentId);
    hide.step();

    //Demo student lost the old password, hide the hint (убираем подсказку)
    if (studentId == 1&&isDemo()) execute(db, "DELETE FROM demo_workspace");
    change.commit();
    return code;
}

//8.Student makes an account with the code (код работает один раз)
string Auth::activate(const string &number, const string &code, const string &username,
                      const string &password, const string &ip) {
    if (tooManyTries(ip)) throw Error(429, "Too many attempts. Try again in a minute.");

    Statement query(db, "SELECT student_id FROM invitations JOIN students ON students.id = student_id "
                        "WHERE student_number = ? AND code_hash = ? AND expires_at > unixepoch()");
    query.bindText(1, number);
    query.bindText(2, tokenHash(code));
    if (query.step() != SQLITE_ROW) {
        addTry(ip);
        throw Error(403, "Check your student number and activation code.");
    }
    int id = sqlite3_column_int(query.get(), 0);

    Transaction change(db);
    addAccount(id, "", username, password);
    Statement remove(db, "DELETE FROM invitations WHERE student_id = ?");
    remove.bindInt(1, id);
    remove.step();
    change.commit();

    return newToken(id);
}
}
