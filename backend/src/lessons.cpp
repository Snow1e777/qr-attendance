#include "lessons.h"

using namespace std;


//1.Role and time (время в минутах)
bool validRole(const string &role) {
    return role=="student"||role=="professor";
}

bool validDuration(int minutes){
    return minutes>=1&&minutes<=480;
}


bool leapYear(int year) {
    if(year%400==0) return true;
    if(year%100==0) return false;

    return year%4==0;
}

//2.Check date (дата в формате год-месяц-день)
bool validDate(const string &date) {

    if(date.size()!=10) return false;
    if(date[4]!='-'||date[7]!='-') return false;

    for(int i=0; i<10; i++){
        if(i==4||i==7) continue;
        if(date[i]<'0'||date[i]>'9') return false;
    }

    int year, mon, day;
    year = stoi(date.substr(0,4));
    mon = stoi(date.substr(5,2));
    day = stoi(date.substr(8,2));

    if(year<1||mon<1||mon>12) return false;

    //Months start at 1 (нулевой элемент пропускаем)
    int days[13] = {0,31,28,31,30,31,30,31,31,30,31,30,31};
    if(leapYear(year)) days[2]=29;

    return day>=1&&day<=days[mon];
}
