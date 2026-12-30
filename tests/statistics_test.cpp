#include "statistics.h"
#include "check.h"

int main() {
    Counts c;
    check(totalMarks(c) == 0 && attendancePercent(c) == -1, "empty list");
    countMark(c, "Excused");
    countMark(c, "Not marked");
    check(c.excused == 1 && c.notMarked == 1, "two different states");
    check(attendancePercent(c) == -1, "no decisions");
    countMark(c, "Absent");
    check(attendancePercent(c) == 0, "0 percent is different from no data");
    countMark(c, "Late");
    check(attendancePercent(c) == 50, "late counts as attended");
    countMark(c, "Present");
    check(totalMarks(c) == 5 && attendancePercent(c) == 67, "round 2 of 3");
    countMark(c, "unknown");
    check(totalMarks(c) == 5, "ignore unknown input");
    Counts allHere;
    countMark(allHere, "Present");
    countMark(allHere, "Present");
    check(totalMarks(allHere) == 2 && attendancePercent(allHere) == 100, "all present");
    std::cout << "PASS statistics\n";
}
