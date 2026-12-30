#include <iostream>
#include <stdexcept>
#include <ctime>
#include "database.h"

using namespace std;
using namespace attendance;

void check(bool condition, const string& message) {
    if (!condition) {
        throw runtime_error(message);
    }
}

AttendanceRow find_mark(const vector<AttendanceRow>& rows, int student_id) {
    for (const AttendanceRow& row : rows) {
        if (row.studentId == student_id) {
            return row;
        }
    }

    throw runtime_error("Student missing from the journal.");
}

void test_groups() {
    Database db(":memory:");
    check(db.getGroups().empty() && db.getLessons().empty(), "New database is not empty.");

    int first = db.addGroup("Group A");
    int second = db.addGroup("Group B");
    db.updateGroup(first, "Morning");
    check(db.groupId("Morning") == first, "Group id changed.");
    check(db.groupId("Group A") == -1, "Old name is still in use.");

    try {
        db.updateGroup(first, "Group B");
        throw runtime_error("Duplicate group name allowed.");
    }
    catch (const invalid_argument&) {
        check(db.groupId("Morning") == first, "Failed rename changed the group.");
    }

    for (int i = 1; i <= 10; i++) {
        string number = "A" + to_string(i);
        string name = "Student " + to_string(i);
        db.addStudent(number, name, first);
    }
    int student = db.addStudent("B1", "Student 11", second);

    check(db.getStudentsByGroup(first).size() == 10, "Wrong size of first group.");
    check(db.getStudentsByGroup(second).size() == 1, "Wrong size of second group.");
    check(db.getStudentsByGroup(999).empty(), "Unknown group has students.");
    check(db.findStudentByNumber("B1")->id == student, "Wrong student number.");
    check(!db.findStudentByNumber("Unknown"), "Unknown student found.");

    try {
        db.addStudent("A1", "Duplicate", second);
        throw runtime_error("Duplicate number allowed.");
    }
    catch (const invalid_argument&) {
        check(db.getStudents().size() == 11, "Duplicate profile saved.");
    }

    try {
        db.addStudent("C1", "New Student", 999);
        throw runtime_error("Unknown group accepted.");
    }
    catch (const invalid_argument&) {
        check(!db.findStudentByNumber("C1"), "Student saved without a group.");
    }

    try {
        db.deleteGroup(second);
        throw runtime_error("Deleted a group containing students.");
    }
    catch (const invalid_argument&) {
        check(db.getGroups().size() == 2, "Group missing after failed delete.");
    }

    db.deleteStudent(student);
    db.deleteGroup(second);
    check(db.getGroups().size() == 1 && db.getStudents().size() == 10, "Delete failed.");
}

void test_lesson() {
    Database db(":memory:");
    int first = db.addGroup("Group A");
    int second = db.addGroup("Group B");
    int a = db.addStudent("01", "Student A", first);
    int b = db.addStudent("02", "Student B", first);
    int teacher = db.teacherId("Professor");
    int subject = db.subjectId("Design");
    check(db.teacherId("Professor") == teacher, "Teacher was duplicated.");
    check(db.subjectId("Design") == subject, "Subject was duplicated.");

    long long start = time(nullptr);
    int lesson = db.createLesson(first, subject, teacher, "2026-01-01", "one", 45);
    Session saved = db.getLessons(a).at(0);
    check(saved.duration == 45 && saved.endsAt >= start + 45 * 60 - 1 &&
          saved.endsAt <= time(nullptr) + 45 * 60 + 1, "Wrong end time.");
    check(db.expireLessons().empty(), "Lesson closed too early.");

    try {
        db.createLesson(first, subject, teacher, "2026-01-02", "two", -1);
        throw runtime_error("Negative duration allowed.");
    }
    catch (const invalid_argument&) {
        check(db.getLessons().size() == 1, "Invalid lesson saved.");
    }

    // Changing today's group must not change yesterday's list.
    db.updateStudent(a, "03", "Student C", second);
    check(db.findStudentById(a)->studentNumber == "03", "Profile update failed.");

    try {
        db.updateStudent(a, "02", "Duplicate", first);
        throw runtime_error("Duplicate number accepted on edit.");
    }
    catch (const invalid_argument&) {
        check(db.findStudentById(a)->groupId == second, "Failed update moved the student.");
    }

    int newcomer = db.addStudent("04", "Student D", first);
    check(db.getLessons(newcomer).empty(), "New student can see earlier lessons.");
    try {
        db.markPresent(lesson, newcomer);
        throw runtime_error("New student joined an old lesson.");
    }
    catch (const invalid_argument&) {
        check(db.getAttendanceForLesson(lesson, newcomer).empty(), "New student was added.");
    }

    check(db.markPresent(lesson, a) == ScanResult::Marked, "Old roster lost a student.");
    db.clearStatus(lesson, a);
    check(db.getAttendanceForLesson(lesson, a).at(0).method == "none", "Clear failed.");
    db.setAttendanceStatus(lesson, a, Status::Late);
    check(db.markPresent(lesson, a) == ScanResult::ExistingOtherStatus, "Late mark replaced.");

    db.closeLesson(lesson);
    db.closeLesson(lesson);
    vector<AttendanceRow> rows = db.getAttendanceForLesson(lesson);
    check(rows.size() == 2 && find_mark(rows, a).status == Status::Late, "Closing changed a mark.");
    AttendanceRow absent = find_mark(rows, b);
    check(absent.status == Status::Absent && !absent.updatedAt.empty(), "Absence was not saved.");

    try {
        db.clearStatus(lesson, a);
        throw runtime_error("Cleared a final mark.");
    }
    catch (const invalid_argument&) {
        check(db.getAttendanceForLesson(lesson, a).at(0).status == Status::Late, "Lost late mark.");
    }

    try {
        db.markPresent(lesson, b);
        throw runtime_error("Check-in accepted after closing.");
    }
    catch (const invalid_argument&) {
        check(db.getLessons(b).at(0).closed, "Lesson should be closed.");
    }

    db.setAttendanceStatus(lesson, b, Status::Excused);
    rows = db.getAttendanceForLesson(lesson, b);
    check(rows.size() == 1 && rows.at(0).status == Status::Excused, "Correction failed.");

    try {
        db.deleteStudent(a);
        throw runtime_error("Deleted a student with history.");
    }
    catch (const invalid_argument&) {
        check(db.getLessons(a).size() == 1, "History lost.");
    }
}

void test_check_in() {
    Database db(":memory:");
    int group = db.addGroup("Group A");
    int a = db.addStudent("A1", "Student A", group);
    int b = db.addStudent("A2", "Student B", group);
    int c = db.addStudent("A3", "Student C", group);
    int other = db.addStudent("B1", "Student D", db.addGroup("Group B"));
    int teacher = db.addTeacher("Professor");
    int subject = db.addSubject("Mathematics");
    int lesson = db.createLesson(group, subject, teacher, "2026-01-01", "test-1");

    db.markPresent(lesson, a);
    db.setAttendanceStatus(lesson, c, Status::Excused);
    vector<AttendanceRow> rows = db.getAttendanceForLesson(lesson);
    check(rows.size() == 3, "Incomplete journal.");
    check(find_mark(rows, a).status == Status::Present, "Present mark missing.");
    check(find_mark(rows, b).method == "none", "Expected an unmarked student.");
    check(find_mark(rows, c).status == Status::Excused, "Excused mark missing.");

    check(db.findLessonByToken("test-1")->id == lesson, "Wrong lesson.");
    check(!db.findLessonByToken("bad"), "Unknown token found.");
    check(db.checkInByToken("test-1", "A2") == ScanResult::Marked, "First scan failed.");
    check(db.markPresent(lesson, b) == ScanResult::AlreadyPresent, "Second scan was accepted.");
    check(db.markPresent(lesson, c) == ScanResult::ExistingOtherStatus, "Excuse lost.");

    rows = db.getAttendanceForLesson(lesson);
    check(rows.size() == 3 && find_mark(rows, b).status == Status::Present, "Wrong scan result.");
    check(find_mark(rows, c).status == Status::Excused, "Scan replaced a teacher's mark.");

    db.setAttendanceStatus(lesson, b, Status::Excused);
    AttendanceRow mark = db.getAttendanceForLesson(lesson, b).at(0);
    check(mark.status == Status::Excused && mark.method == "manual", "Manual update failed.");
    db.setAttendanceStatus(lesson, b, Status::Absent);
    check(db.getAttendanceForLesson(lesson, b).at(0).status == Status::Absent, "Wrong status.");

    try {
        db.checkInByToken("test-1", "B1");
        throw runtime_error("Student from the wrong group accepted.");
    }
    catch (const invalid_argument&) {
        check(db.getAttendanceForLesson(lesson, other).empty(), "Wrong group in journal.");
    }

    try {
        db.setAttendanceStatus(lesson, other, Status::Present);
        throw runtime_error("Manual mark outside the roster.");
    }
    catch (const invalid_argument&) {
        check(db.getAttendanceForLesson(lesson).size() == 3, "Roster changed.");
    }

    try {
        db.checkInByToken("bad", "A1");
        throw runtime_error("Invalid token accepted.");
    }
    catch (const invalid_argument&) {
        check(!db.findLessonByToken("bad"), "Unknown lesson created.");
    }

    try {
        db.checkInByToken("test-1", "nobody");
        throw runtime_error("Invalid number accepted.");
    }
    catch (const invalid_argument&) {
        check(!db.findStudentByNumber("nobody"), "Unknown student created.");
    }

    try {
        db.markPresent(888, a);
        throw runtime_error("Check-in for unknown lesson.");
    }
    catch (const invalid_argument&) {
        check(db.getLessons(a).size() == 1, "Extra lesson saved.");
    }

    try {
        db.getAttendanceForLesson(888);
        throw runtime_error("Journal for unknown lesson.");
    }
    catch (const invalid_argument&) {
        check(db.getLessons(0, 0, 888).empty(), "Unexpected lesson found.");
    }

    try {
        db.createLesson(group, subject, teacher, "2026-01-02", "test-1");
        throw runtime_error("Token used twice.");
    }
    catch (const invalid_argument&) {
        check(db.getLessons().size() == 1, "Duplicate lesson created.");
    }
}

void test_shared_student() {
    Database db(":memory:");
    int owner = 0;
    int second_teacher = -1;
    int first = db.addGroup("Group A", owner);
    int second = db.addGroup("Group B", owner);
    int other = db.addGroup("Group A", second_teacher);
    int id = db.addStudent("01", "Student A", first, owner);

    check(db.groupId("Group A", owner) == first, "Wrong owner.");
    check(db.groupId("Group A", second_teacher) == other, "Same group names were mixed.");
    check(db.directory(second_teacher).empty(), "Private student in directory.");

    try {
        db.enroll(id, other, second_teacher);
        throw runtime_error("Private student added without permission.");
    }
    catch (const invalid_argument&) {
        check(db.getStudents(second_teacher).empty(), "Unexpected enrollment.");
    }

    db.enroll(id, second, owner);
    db.updateStudent(id, "01", "Student A", first, owner);
    vector<Student> students = db.getStudents(owner);
    check(students.size() == 1 && students.at(0).groups.size() == 2, "Wrong group list.");
    db.unenroll(id, second, owner);

    try {
        db.unenroll(id, first, owner);
        throw runtime_error("Removed the last home group.");
    }
    catch (const invalid_argument&) {
        check(db.getStudents(owner).size() == 1, "Home group lost.");
    }

    db.setDiscoverable(id, true);
    check(db.directory(second_teacher).size() == 1, "Student missing in directory.");
    db.enroll(id, other, second_teacher);
    db.setDiscoverable(id, false);
    check(db.sharedAccess(id, owner), "Other teacher not detected.");

    try {
        db.updateStudent(id, "02", "Changed", other, second_teacher);
        throw runtime_error("Another professor edited the profile.");
    }
    catch (const invalid_argument&) {
        check(db.findStudentById(id)->studentNumber == "01", "Number changed.");
    }

    int lesson = db.createLesson(other, db.addSubject("Design"), db.addTeacher("Teacher B"), "Today", "");
    check(db.getLessons(0, owner).empty(), "Wrong teacher can see a lesson.");
    check(db.getLessons(0, second_teacher).at(0).id == lesson, "Teacher cannot see a lesson.");
    db.unenroll(id, other, second_teacher);
    check(db.sharedAccess(id, owner), "Past lessons must still count as shared.");
    check(db.getLessons(id).at(0).id == lesson, "Student lost earlier lesson.");
}

int main() {
    try {
        test_groups();
        cout << "PASS: groups and students" << endl;
        test_lesson();
        cout << "PASS: lesson history and absences" << endl;
        test_check_in();
        cout << "PASS: check-in and corrections" << endl;
        test_shared_student();
        cout << "PASS: two teachers and shared groups" << endl;
    }
    catch (const exception& error) {
        cerr << "TEST FAILED: " << error.what() << endl;
        return 1;
    }

    return 0;
}
