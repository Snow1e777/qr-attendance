#include "journal.h"
#include "people.h"

//Used until all parts are added (сервер и сайт работают, но войти нельзя)
namespace auth {
void Auth::open() {}
bool Auth::isDemo() { return false; }
void Auth::changePassword(const string&) {}
User Auth::findUser(const string&) { return User(); }
void Auth::logout(const string&) {}

string Auth::login(bool, const string&, const string&, const string&) {
    throw Error(503, "The database is not connected yet.");
}
}

namespace web {
void addJournal(WebApp&, auth::Auth&, const string&, bool) {}
void addPeople(WebApp&, auth::Auth&) {}
}
