#pragma once
#include <string>

// Web view of a lesson, including readable labels from the related tables.
struct Session {
    int id;
    std::string subject;
    std::string groupName;
    std::string date;
    bool closed = false;
    int duration = 0;     // Minutes
    long long endsAt = 0; // UTC epoch seconds, or zero for untimed lessons
    int groupId = 0;
};
