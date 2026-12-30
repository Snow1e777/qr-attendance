#pragma once
#include "crow.h"
#include "auth.h"
#include <stdexcept>
#include <string>

using namespace std;

//Names here are used by attendance.h (названия не менять, их ждёт участник 4)
namespace web {
using crow::request;
using crow::response;
using Json = crow::json::wvalue;
using Fields = crow::json::rvalue;

inline response error(int status, const string &message) {
    return response(status, Json{{"error", message}});
}

//1.Check every request (Crow вызывает это сам)
struct Security {
    struct context {};

    void before_handle(request &req, response &res, context&) {
        if (req.method != crow::HTTPMethod::POST) return;

        //Only our website adds this header (чужой сайт не сможет)
        if (req.get_header_value("X-Requested-With") != "fetch") res = error(403, "Use the website form.");
        else if (req.body.size()>8192) res = error(413, "The form is too large.");
        else return;

        res.end();
    }

    //Rules for the browser (не хранить копии, не открывать внутри чужого сайта)
    void after_handle(request&, response &res, context&) {
        res.set_header("Cache-Control", "no-store");
        res.set_header("Referrer-Policy", "no-referrer");
        res.set_header("X-Content-Type-Options", "nosniff");
        res.set_header("X-Frame-Options", "DENY");
    }
};

using WebApp = crow::App<Security>;

//2.Any throw comes here (ошибка превращается в ответ)
inline void onError(response &res) {
    try {
        throw;
    }
    catch (const auth::Error &e) {
        res = error(e.status, e.what());
    }
    catch (const invalid_argument &e) {
        res = error(400, e.what());
    }
    catch (const exception &e) {
        CROW_LOG_ERROR<<e.what();
        res = error(500, "Could not complete the request. Please try again.");
    }
}

//3.Read form
inline Fields form(const request &req) {
    Fields body = crow::json::load(req.body);
    if (!body||body.t() != crow::json::type::Object) throw invalid_argument("Expected a JSON form.");
    return body;
}

inline string field(const Fields &body, const string &key, size_t limit = 128) {
    if (!body.has(key)||body[key].t() != crow::json::type::String)
        throw invalid_argument("Missing field: " + key + ".");

    string text = body[key].s();
    if (text.empty()||text.size()>limit) throw invalid_argument("Wrong length: " + key + ".");

    for (unsigned char c : text) {
        if (c<32||c == 127) throw invalid_argument("Wrong characters: " + key + ".");
    }
    if (key == "password") return text;

    //Remove spaces at both ends (телефон часто добавляет пробел)
    while (!text.empty()&&text[0] == ' ') text.erase(0, 1);
    while (!text.empty()&&text.back() == ' ') text.pop_back();
    if (text.empty()) throw invalid_argument("Enter a value: " + key + ".");
    return text;
}

//The website sends numbers as text (0 = неверное число)
inline int readNumber(const string &text) {
    if (text.empty()||text.size()>9) return 0;

    for (int i = 0; i<(int)text.size(); i++) {
        if (text[i]<'0'||text[i]>'9') return 0;
    }

    return stoi(text);
}

inline int idField(const Fields &body, const string &key) {
    int id = readNumber(field(body, key));
    if (id == 0) throw invalid_argument("Wrong number: " + key + ".");
    return id;
}
}
