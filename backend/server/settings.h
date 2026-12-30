#pragma once
#include "auth.h"
#include "crow.h"
#include <iostream>
#include <stdexcept>
#include <string>

using namespace std;

struct Settings {
    string ip = "127.0.0.1";
    int port = 18080;
    bool wifi = false;
};

inline string readLine(const string &question) {
    string text;
    cout<<question;
    if (!getline(cin, text)) throw runtime_error("No input.");
    return text;
}

//1.Find IP of this computer (пусто = не нашли)
inline string findIp() {
    try {
        //Windows chooses the network for this address, nothing is sent (ничего не отправляем)
        asio::io_context io;
        asio::ip::udp::socket socket(io);
        socket.connect(asio::ip::udp::endpoint(asio::ip::make_address("8.8.8.8"), 53));
        return socket.local_endpoint().address().to_string();
    }
    catch (const asio::system_error&) {
        return "";
    }
}

//2.Mode and IP (телефон должен быть в той же сети)
inline Settings askSettings() {
    Settings settings;

    cout<<"QR Attendance"<<endl<<endl;
    cout<<"1. Only this computer"<<endl;
    cout<<"2. Wi-Fi, phones can connect"<<endl;

    string mode = readLine("Choose mode: ");
    while (mode != "1"&&mode != "2") mode = readLine("Enter 1 or 2: ");

    if (mode == "2") {
        settings.wifi = true;
        string found = findIp();

        if (found.empty()) {
            cout<<endl<<"Run ipconfig and find IPv4 of your Wi-Fi, for example 192.168.1.5"<<endl;
            settings.ip = readLine("Enter IP: ");
        }
        else {
            cout<<endl<<"Found IP: "<<found<<endl;
            settings.ip = readLine("Press Enter to use it or type another: ");
            if (settings.ip.empty()) settings.ip = found;
        }
    }

    return settings;
}
