#include "people.h"
#include "login.h"
#include "database.h"

namespace web {
using attendance::Database;

response okAnswer() {
    return response(Json{{"ok", true}});
}

//All checks who owns a group or student are inside db (проверяет код участника 3)
void addPeople(WebApp &app, auth::Auth &accounts) {
    static Database db(DATA_FILE);

    //1.Groups (есть id = изменить, нет = создать)
    CROW_ROUTE(app, "/api/group").methods(crow::HTTPMethod::POST)([&accounts](const request &req) {
        int owner = needProfessor(accounts, req).accountId;
        Fields body = form(req);
        string name = field(body, "name", 120);

        int id;
        if (body.has("id")) {
            id = idField(body, "id");
            db.updateGroup(id, name, owner);
        }
        else id = db.addGroup(name, owner);
        return Json{{"id", id}};
    });

    CROW_ROUTE(app, "/api/group/delete").methods(crow::HTTPMethod::POST)([&accounts](const request &req) {
        int owner = needProfessor(accounts, req).accountId;
        db.deleteGroup(idField(form(req), "id"), owner);
        return okAnswer();
    });

    //2.Students
    CROW_ROUTE(app, "/api/student").methods(crow::HTTPMethod::POST)([&accounts](const request &req) {
        int owner = needProfessor(accounts, req).accountId;
        Fields body = form(req);
        string name = field(body, "name", 240);
        string number = field(body, "number");
        int group = idField(body, "groupId");

        int id;
        if (body.has("id")) {
            id = idField(body, "id");
            db.updateStudent(id, number, name, group, owner);
        }
        else id = db.addStudent(number, name, group, owner);
        return Json{{"id", id}};
    });

    CROW_ROUTE(app, "/api/student/delete").methods(crow::HTTPMethod::POST)([&accounts](const request &req) {
        int owner = needProfessor(accounts, req).accountId;
        db.deleteStudent(idField(form(req), "id"), owner);
        return okAnswer();
    });

    //3.Search student and add to a group (студент сам разрешает поиск)
    CROW_ROUTE(app, "/api/directory")([&accounts](const request &req) {
        int owner = needProfessor(accounts, req).accountId;
        vector<Json> students;

        for (const auto &student : db.directory(owner)) {
            students.push_back(Json{{"id", student.id}, {"name", student.name}, {"number", student.studentNumber}});
        }

        Json data;
        data["students"] = move(students);
        return data;
    });

    CROW_ROUTE(app, "/api/directory").methods(crow::HTTPMethod::POST)([&accounts](const request &req) {
        int id = needStudent(accounts, req).accountId;
        string visible = field(form(req), "visible");
        if (visible != "yes"&&visible != "no") return error(400, "Choose yes or no.");

        db.setDiscoverable(id, visible == "yes");
        return okAnswer();
    });

    CROW_ROUTE(app, "/api/enrollment").methods(crow::HTTPMethod::POST)([&accounts](const request &req) {
        int owner = needProfessor(accounts, req).accountId;
        Fields body = form(req);
        int student = idField(body, "id"), group = idField(body, "groupId");
        string action = field(body, "action");

        if (action == "add") db.enroll(student, group, owner);
        else if (action == "remove") db.unenroll(student, group, owner);
        else return error(400, "Unknown action.");
        return okAnswer();
    });

    //4.Student account (код от преподавателя, потом свой пароль)
    CROW_ROUTE(app, "/api/invite").methods(crow::HTTPMethod::POST)([&accounts](const request &req) {
        int owner = needProfessor(accounts, req).accountId;
        int id = idField(form(req), "id");

        db.requireCreator(id, owner);
        if (db.sharedAccess(id, owner)) return error(403, "This student is shared with another professor.");
        return response(Json{{"code", accounts.invite(id)}});
    });

    CROW_ROUTE(app, "/api/activate").methods(crow::HTTPMethod::POST)([&accounts](const request &req) {
        Fields body = form(req);
        string token = accounts.activate(field(body, "number"), field(body, "code"), field(body, "username"),
                                         field(body, "password"), req.remote_ip_address);
        return saveCookie(token, 604800);
    });

    //5.Professor settings (новых добавляет только первый)
    CROW_ROUTE(app, "/api/professor").methods(crow::HTTPMethod::POST)([&accounts](const request &req) {
        if (needProfessor(accounts, req).accountId != 0) return error(403, "Only the first professor can create accounts.");

        Fields body = form(req);
        accounts.createProfessor(field(body, "name", 120), field(body, "username"), field(body, "password"));
        return okAnswer();
    });

    CROW_ROUTE(app, "/api/widgets").methods(crow::HTTPMethod::POST)([&accounts](const request &req) {
        int id = needProfessor(accounts, req).accountId;
        accounts.saveWidgets(id, field(form(req), "widgets"));
        return okAnswer();
    });
}
}
