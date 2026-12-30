#include "http.h"
#include "journal.h"
#include "login.h"
#include "pages.h"
#include "people.h"
#include "settings.h"
#include <iostream>

using namespace std;

int main() {
    try {
        //1.Mode, IP and database (вопросы в консоли)
        Settings settings = askSettings();
        string address = "http://" + settings.ip + ":" + to_string(settings.port);

        auth::Auth accounts;
        accounts.open();
        if (settings.wifi&&accounts.demoPassword) askPassword(accounts);

        //2.Create server
        web::WebApp app;
        app.loglevel(crow::LogLevel::Warning);
        app.exception_handler(web::onError);

        //3.Add addresses (сайт, вход, занятия, студенты)
        addPages(app);
        web::addLogin(app, accounts);
        web::addJournal(app, accounts, address, settings.wifi);
        web::addPeople(app, accounts);

        //4.Start
        cout<<endl<<"Open in browser: "<<address<<endl;
        cout<<"Press Ctrl+C to stop"<<endl;
        //concurrency(2) = one thread for requests (по очереди, без mutex)
        app.bindaddr(settings.ip).port(settings.port).concurrency(2).run();
    }
    catch (const asio::system_error&) {
        cout<<"Cannot start. Check the IP."<<endl;
        return 1;
    }
    catch (const exception &e) {
        cout<<"Error: "<<e.what()<<endl;
        return 1;
    }

    return 0;
}
