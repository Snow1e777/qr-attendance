#pragma once
#include <string>

struct Counts {
    int present = 0;
    int late = 0;
    int absent = 0;
    int excused = 0;
    int notMarked = 0;
};

void countMark(Counts& counts, const std::string& status);
int totalMarks(const Counts& counts);
int attendancePercent(const Counts& counts);
