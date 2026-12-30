#include "groups.h"

using namespace std;

namespace attendance {

// Return the group id or -1 if the name was not found.
int findGroup(const vector<Group>& groups, const string& name) {
    for (const Group& group : groups) {
        if (group.name == name) {
            return group.id;
        }
    }

    return -1;
}

static bool has_group(const Student& student, int group_id) {
    for (int id : student.groups) {
        if (id == group_id) {
            return true;
        }
    }

    return false;
}

// getStudents returns all rows for the same student together.
void addToList(vector<Student>& students, const Student& row) {
    if (students.empty() || students.back().id != row.id) {
        students.push_back(row);
    }

    Student& student = students.back();
    if (!has_group(student, row.groupId)) {
        student.groups.push_back(row.groupId);
    }
}

// Only the teacher who created the profile can edit it.
bool canEdit(const Student& student, int professorId) {
    return student.creatorId == professorId;
}

} // namespace attendance
