#include "journal.h"
#include "login.h"
#include "attendance.h" //journal and statistics (участник 4)
#include "checkin.h"    //QR (участник 1)

namespace web {

//The website sends minutes as text (0 = неверное число)
int readMinutes(const string &text) {
    if (text.size()>3) return 0;

    for (int i = 0; i<(int)text.size(); i++) {
        if (text[i]<'0'||text[i]>'9') return 0;
    }

    return stoi(text);
}

//1.Close lessons when time is over (проверяем перед каждым запросом)
void closeOld(Database &db, qr_attendance::Module &qr) {
    for (int id : db.expireLessons()) qr.close(to_string(id));
}

void addJournal(WebApp &app, auth::Auth &accounts, const string &address, bool wifi) {
    //static = created once and lives until the end (один раз на весь сервер)
    static Database db(DATA_FILE);
    static qr_attendance::Module qr;

    //2.Pages with all lessons (журнал и история)
    CROW_ROUTE(app, "/api/overview")([&accounts](const request &req) {
        closeOld(db, qr);
        return overview(db, accounts, needProfessor(accounts, req));
    });

    CROW_ROUTE(app, "/api/history")([&accounts](const request &req) {
        closeOld(db, qr);
        return history(db, needStudent(accounts, req).accountId);
    });

    //3.Create lesson
    CROW_ROUTE(app, "/lesson").methods(crow::HTTPMethod::POST)([&accounts](const request &req) {
        auth::User user = needProfessor(accounts, req);
        Fields body = form(req);

        string subject = field(body, "subject", 400);
        string date = field(body, "date");
        int minutes = readMinutes(field(body, "duration"));
        int group = db.groupId(field(body, "group"), user.accountId);

        if (!validDate(date)) return error(400, "Choose a valid session date.");
        if (!validDuration(minutes)) return error(400, "Duration must be between 1 and 480 minutes.");
        if (group<0||db.getStudentsByGroup(group).empty())
            return error(400, "Choose a group with at least one student.");

        int id = db.createLesson(group, db.subjectId(subject), db.teacherId(user.name), date, "", minutes);
        return response(Json{{"id", id}});
    });

    //4.One lesson (<int> = номер занятия, чужое занятие не откроется)
    CROW_ROUTE(app, "/lesson/<int>/data")([&accounts](const request &req, int id) {
        closeOld(db, qr);
        auth::User user = needProfessor(accounts, req);
        return roster(db, lessonById(db, id, user.accountId));
    });

    CROW_ROUTE(app, "/lesson/<int>/status").methods(crow::HTTPMethod::POST)([&accounts](const request &req, int id) {
        closeOld(db, qr);
        auth::User user = needProfessor(accounts, req);
        setStatus(db, lessonById(db, id, user.accountId), form(req));
        return Json{{"ok", true}};
    });

    CROW_ROUTE(app, "/lesson/<int>/close").methods(crow::HTTPMethod::POST)([&accounts](const request &req, int id) {
        auth::User user = needProfessor(accounts, req);
        Session lesson = lessonById(db, id, user.accountId);

        db.closeLesson(lesson.id);
        qr.close(to_string(id));
        return Json{{"ok", true}};
    });

    //5.QR picture and check in (студент отмечается сам)
    CROW_ROUTE(app, "/lesson/<int>/qr.png")([&accounts, address, wifi](const request &req, int id) {
        closeOld(db, qr);
        auth::User user = needProfessor(accounts, req);
        Session lesson = lessonById(db, id, user.accountId);
        if (lesson.closed) return error(410, "Check-in has ended.");

        return showCode(qr, id, address, !wifi);
    });

    CROW_ROUTE(app, "/checkin/<int>").methods(crow::HTTPMethod::POST)([&accounts](const request &req, int id) {
        closeOld(db, qr);
        auth::User user = needStudent(accounts, req);
        return checkIn(db, qr, id, user.accountId, field(form(req), "qr"));
    });
}
}
