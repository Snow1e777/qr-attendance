#pragma once
#include "crow.h"
#include <fstream>
#include <sstream>
#include <string>

using namespace std;

//1.Read one file (папка website лежит рядом с exe)
inline crow::response sendFile(const string &name, const string &type) {
    //binary = do not change bytes (нужно для шрифта)
    ifstream input("website/" + name, ios::binary);
    if (!input) return crow::response(404, "File not found");

    stringstream text;
    text<<input.rdbuf();

    crow::response res(text.str());
    res.set_header("Content-Type", type);
    return res;
}

inline crow::response homePage() {
    return sendFile("index.html", "text/html; charset=utf-8");
}

struct SiteFile {
    string name, type;
};

inline void addPages(crow::SimpleApp &app) {
    //2.Pages (HTML один, нужную страницу выбирает JavaScript)
    string pages[] = {"/", "/index.html", "/professor", "/student", "/lessons",
                      "/students", "/groups", "/reports", "/history"};

    for (const string &page : pages) {
        app.route_dynamic(page)([] { return homePage(); });
    }

    CROW_ROUTE(app, "/lesson/<int>")([](int) { return homePage(); });
    CROW_ROUTE(app, "/checkin/<int>")([](int) { return homePage(); });

    //3.Site files (отдаём только файлы из этого списка)
    SiteFile files[] = {
        {"css/attendance.css", "text/css"},
        {"js/app.js", "text/javascript"},
        {"js/charts.js", "text/javascript"},
        {"js/professor.js", "text/javascript"},
        {"js/qr.js", "text/javascript"},
        {"js/reports.js", "text/javascript"},
        {"js/session.js", "text/javascript"},
        {"js/student.js", "text/javascript"},
        {"js/suggestions.js", "text/javascript"},
        {"js/ui.js", "text/javascript"},
        {"js/widgets.js", "text/javascript"},
        {"campus.svg", "image/svg+xml"},
        {"icons.svg", "image/svg+xml"},
        {"logo.svg", "image/svg+xml"},
        {"inter.woff2", "font/woff2"},
        {"licenses.txt", "text/plain; charset=utf-8"}
    };

    for (const SiteFile &file : files) {
        //[file] = copy for this address (у каждого адреса свой файл)
        app.route_dynamic("/" + file.name)([file] {
            return sendFile(file.name, file.type);
        });
    }
}
