#include "lessons.h"
#include "check.h"

using namespace std;


int main(){

    //1.Role (кто входит)
    check(validRole("student")&&validRole("professor"), "two roles");
    check(!validRole("administrator"), "reject unknown role");
    check(!validRole("Professor"), "case sensitive role");

    //2.Time (от 1 до 480 минут)
    check(validDuration(1)&&validDuration(480), "duration limits");
    check(!validDuration(0)&&!validDuration(481), "out of bounds");

    //3.Leap year (проверяем 1900 и 2000)
    check(leapYear(2000)&&!leapYear(1900), "leap century");

    //4.Date (дни и месяцы)
    check(validDate("2028-02-29"), "leap day");
    check(!validDate("2028-02-30"), "February 30");
    check(!validDate("2027-02-29"), "ordinary February");
    check(validDate("2026-12-31")&&validDate("2026-01-01"), "year boundaries");
    check(!validDate("2026-04-31")&&!validDate("2026-13-01"), "invalid month or day");
    check(!validDate("2026/01/01")&&!validDate("0a26-01-02"), "format");
    check(!validDate("")&&!validDate("2026-00-00"), "empty or zero");
    check(!validDate("0000-01-01")&&!validDate("2026-01-00"), "zero year or day");

    cout<<"PASS lessons"<<endl;

    return 0;
}
