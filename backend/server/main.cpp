#include "crow.h"
#include "lessons.h"
#include "pages.h"
#include <iostream>
#include <string>
#include <vector>

using namespace std;

struct Lesson {
    int id;
    string subject, group, date;
    int minutes;
    bool closed;
};

//1.Lessons in memory (пока без базы, после перезапуска пусто)
vector<Lesson> lessons;

int findLesson(int id) {
    for (int i = 0; i<(int)lessons.size(); i++) {
        if (lessons[i].id == id) return i;
    }

    return -1;
}

//2.Helpers for forms (ошибка и чтение полей)
crow::response error(int status, const string &message) {
    crow::json::wvalue data;
    data["error"] = message;
    return crow::response(status, data);
}

//Empty text means the field is missing or wrong (пусто = ошибка)
string field(const crow::json::rvalue &body, const string &key) {
    if (!body.has(key)) return "";
    if (body[key].t() != crow::json::type::String) return "";

    string text = body[key].s();
    if (text.size()>400) return "";
    return text;
}

//The website sends minutes as text (0 = неверное число)
int readMinutes(const string &text) {
    if (text.empty()||text.size()>3) return 0;

    for (int i = 0; i<(int)text.size(); i++) {
        if (text[i]<'0'||text[i]>'9') return 0;
    }

    return stoi(text);
}

int main() {
    crow::SimpleApp app;
    app.loglevel(crow::LogLevel::Warning);

    //3.Website (готовый сайт из папки website)
    addPages(app);

    //No accounts yet (пока все гости, вход будет после базы)
    CROW_ROUTE(app, "/api/me")([] {
        crow::json::wvalue data;
        data["role"] = "guest";
        return crow::response(data);
    });

    CROW_ROUTE(app, "/api/login").methods(crow::HTTPMethod::POST)([] {
        return error(503, "Sign in is not ready yet.");
    });

    //4.Create lesson (POST = сайт отправляет форму)
    CROW_ROUTE(app, "/lesson").methods(crow::HTTPMethod::POST)([](const crow::request &req) {
        auto body = crow::json::load(req.body);
        if (!body||body.t() != crow::json::type::Object) return error(400, "Expected a JSON form.");

        Lesson lesson;
        lesson.subject = field(body, "subject");
        lesson.group = field(body, "group");
        lesson.date = field(body, "date");
        lesson.minutes = readMinutes(field(body, "duration"));
        lesson.closed = false;

        if (lesson.subject.empty()) return error(400, "Enter a subject.");
        if (lesson.group.empty()) return error(400, "Choose a group.");
        if (!validDate(lesson.date)) return error(400, "Choose a valid session date.");
        if (!validDuration(lesson.minutes)) return error(400, "Duration must be between 1 and 480 minutes.");

        lesson.id = lessons.size() + 1;
        lessons.push_back(lesson);

        crow::json::wvalue data;
        data["id"] = lesson.id;
        return crow::response(data);
    });

    //5.Show lesson (<int> = номер занятия из адреса)
    CROW_ROUTE(app, "/lesson/<int>/data")([](int id) {
        int i = findLesson(id);
        if (i == -1) return error(404, "Session not found.");

        crow::json::wvalue data;
        data["id"] = lessons[i].id;
        data["subject"] = lessons[i].subject;
        data["group"] = lessons[i].group;
        data["date"] = lessons[i].date;
        data["duration"] = lessons[i].minutes;
        data["closed"] = lessons[i].closed;
        return crow::response(data);
    });

    //6.Close lesson
    CROW_ROUTE(app, "/lesson/<int>/close").methods(crow::HTTPMethod::POST)([](int id) {
        int i = findLesson(id);
        if (i == -1) return error(404, "Session not found.");

        lessons[i].closed = true;

        crow::json::wvalue data;
        data["ok"] = true;
        return crow::response(data);
    });

    //7.Start server (без входа, поэтому только этот компьютер)
    cout<<"Server: http://127.0.0.1:18080"<<endl;
    cout<<"Press Ctrl+C to stop"<<endl;
    //concurrency(2) = one thread for requests (vector без mutex)
    app.bindaddr("127.0.0.1").port(18080).concurrency(2).run();

    return 0;
}
