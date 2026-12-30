#pragma once

#include "models.h"
#include "groups.h"
#include <optional>
#include <string>
#include <vector>

struct sqlite3;

namespace attendance {

enum class Status { Present, Absent, Excused, Late };
enum class ScanResult { Marked, AlreadyPresent, ExistingOtherStatus };

std::string toString(Status status);
Status statusFromString(const std::string& value);

struct Lesson {
    int id{};
    int groupId{};
    int subjectId{};
    int teacherId{};
    std::string startsAt;
    std::string qrToken;
};

struct AttendanceRow {
    int studentId{};
    std::string studentNumber;
    std::string studentName;
    Status status{Status::Absent};
    std::string method; // "none" means unmarked while open, absent once closed
    std::string updatedAt;
};

class Database {
public:
    // Creates the schema for a new file, or upgrades the original project in place.
    explicit Database(const std::string& databasePath);
    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;
    Database(Database&&) = delete;
    Database& operator=(Database&&) = delete;


    std::vector<Group> getGroups(int owner = 0) const;
    int groupId(const std::string& name, int owner = 0) const;
    int addGroup(const std::string& name, int owner = 0);
    void updateGroup(int id, const std::string& name, int owner = 0);
    void deleteGroup(int id, int owner = 0);

    std::vector<Student> getStudents(int owner = 0) const;
    std::vector<Student> directory(int owner) const;
    std::string studentGroups(int studentId) const;
    bool sharedAccess(int studentId, int owner) const;
    void setDiscoverable(int studentId, bool visible);
    void enroll(int studentId, int groupId, int owner);
    void unenroll(int studentId, int groupId, int owner);
    void requireCreator(int studentId, int owner) const;
    std::vector<Student> getStudentsByGroup(int groupId) const;
    std::optional<Student> findStudentByNumber(const std::string& studentNumber) const;
    std::optional<Student> findStudentById(int studentId) const;
    int addStudent(const std::string& studentNumber, const std::string& name, int groupId, int owner = 0);
    void updateStudent(int id, const std::string& number, const std::string& name, int groupId, int owner = 0);
    void deleteStudent(int id, int owner = 0);

    int teacherId(const std::string& name);
    int subjectId(const std::string& name);
    int addTeacher(const std::string& name);
    int addSubject(const std::string& name);

    // studentId > 0 limits the result to the student roster. lessonId = 0 means all lessons.
    std::vector<Session> getLessons(int studentId = 0, int owner = 0, int lessonId = 0) const;
    std::vector<AttendanceRow> getAttendanceForLesson(int lessonId, int studentId = 0) const;
    int createLesson(int groupId, int subjectId, int teacherId,
                     const std::string& startsAt, const std::string& qrToken, int duration = 0);
    void closeLesson(int id);
    std::vector<int> expireLessons();

    // QR check-in never overwrites an existing status.
    ScanResult markPresent(int lessonId, int studentId);

    // Legacy CLI helpers. Web check-in must validate a rotating QR token separately.
    std::optional<Lesson> findLessonByToken(const std::string& qrToken) const;
    ScanResult checkInByToken(const std::string& qrToken, const std::string& studentNumber);

    // Teacher-only operations: authorization is enforced by the web server.
    void setAttendanceStatus(int lessonId, int studentId, Status status);
    void clearStatus(int lessonId, int studentId);

private:
    sqlite3* db_ = nullptr;
    void initialize();
    void requireGroup(int id, int owner) const;
    void ensureStudentBelongsToLesson(int lessonId, int studentId, bool requireOpen) const;
};

} // namespace attendance
