#pragma once
#include <string>
#include <vector>

namespace attendance {
struct Group {
    int id = 0;
    std::string name;
};

struct Student {
    int id = 0;
    std::string studentNumber;
    std::string name;
    int groupId = 0;
    int creatorId = 0;
    bool discoverable = false;
    std::vector<int> groups;
};

int findGroup(const std::vector<Group>& groups, const std::string& name);
void addToList(std::vector<Student>& students, const Student& row);
bool canEdit(const Student& student, int professorId);
}
