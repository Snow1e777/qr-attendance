#pragma once
#include "http.h"
#include "lessons.h"

namespace web {

//1.Cookie = small text saved by the browser (в нём лежит токен)
inline string readCookie(const request &req) {
    string all = req.get_header_value("Cookie");
    string name = "attendance=";

    size_t start = all.find(name);
    if (start == string::npos) return "";

    start += name.size();
    size_t end = all.find(';', start);
    if (end == string::npos) end = all.size();
    return all.substr(start, end - start);
}

inline response saveCookie(const string &token, int seconds) {
    response res(Json{{"ok", true}});
    //HttpOnly = JavaScript cannot read it (защита токена)
    res.set_header("Set-Cookie", "attendance=" + token + "; HttpOnly; SameSite=Lax; Path=/; Max-Age=" + to_string(seconds));
    return res;
}

//2.Check who sent the request (права проверяет сервер, а не сайт)
inline auth::User needProfessor(auth::Auth &accounts, const request &req) {
    auth::User user = accounts.findUser(readCookie(req));
    if (!user.signedIn) throw auth::Error(401, "Please sign in again.");
    if (!user.professor) throw auth::Error(403, "Only a professor can do that.");
    return user;
}

inline auth::User needStudent(auth::Auth &accounts, const request &req) {
    auth::User user = accounts.findUser(readCookie(req));
    if (!user.signedIn) throw auth::Error(401, "Please sign in again.");
    if (user.professor) throw auth::Error(403, "Only a student can do that.");
    return user;
}

//[&accounts] = use the same object, no copy (один объект на весь сервер)
inline void addLogin(WebApp &app, auth::Auth &accounts) {
    //3.Who is signed in (сайт спрашивает это первым)
    CROW_ROUTE(app, "/api/me")([&accounts](const request &req) {
        auth::User user = accounts.findUser(readCookie(req));
        Json data;

        if (!user.signedIn) {
            bool demo = accounts.isDemo();
            data["role"] = "guest";
            data["demo"] = demo;
            data["demoStudent"] = demo;
            return data;
        }

        data["name"] = user.name;
        if (user.professor) data["role"] = "professor";
        else {
            data["role"] = "student";
            data["number"] = user.number;
            data["group"] = user.group;
            data["discoverable"] = user.discoverable;
        }
        return data;
    });

    //4.Login
    CROW_ROUTE(app, "/api/login").methods(crow::HTTPMethod::POST)([&accounts](const request &req) {
        Fields body = form(req);
        string role = field(body, "role");
        if (!validRole(role)) return error(400, "Select a role.");

        string token = accounts.login(role == "professor", field(body, "username"), field(body, "password"), req.remote_ip_address);
        return saveCookie(token, 604800); //7 days
    });

    //5.Logout (удаляем токен и cookie)
    CROW_ROUTE(app, "/api/logout").methods(crow::HTTPMethod::POST)([&accounts](const request &req) {
        accounts.logout(readCookie(req));
        return saveCookie("", 0);
    });
}
}
