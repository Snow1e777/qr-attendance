#include "http.h"
#include "journal.h"
#include "login.h"
#include "pages.h"
#include <iostream>

using namespace std;

int main() {
    string ip = "127.0.0.1"; //only this computer (пока без телефонов)
    int port = 18080;
    string address = "http://" + ip + ":" + to_string(port);

    try {
        //1.Open database (аккаунты)
        auth::Auth accounts;
        accounts.open();

        //2.Create server
        web::WebApp app;
        app.loglevel(crow::LogLevel::Warning);
        app.exception_handler(web::onError);

        //3.Add addresses (сайт, вход, занятия)
        addPages(app);
        web::addLogin(app, accounts);
        web::addJournal(app, accounts, address);

        //4.Start
        cout<<"Server: "<<address<<endl;
        cout<<"Press Ctrl+C to stop"<<endl;
        //concurrency(2) = one thread for requests (по очереди, без mutex)
        app.bindaddr(ip).port(port).concurrency(2).run();
    }
    catch (const exception &e) {
        cout<<"Error: "<<e.what()<<endl;
        return 1;
    }

    return 0;
}
