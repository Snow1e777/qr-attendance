#pragma once

#include "database.h"
#include "statistics.h"
#include "http.h"
#include "qr.hpp"

namespace web {

using attendance::Database;
using attendance::Status;

inline Session lessonById(Database& db, int id, int owner) {
    if (id <= 0) throw auth::Error(404, "Session not found.");
    auto lessons = db.getLessons(0, owner, id);
    if (lessons.empty()) throw auth::Error(404, "Session not found.");
    return lessons.front();
}

inline string label(const attendance::AttendanceRow& row, bool closed) {
    if (row.method == "none") return closed ? "Absent" : "Not marked";
    switch (row.status) {
        case Status::Present: return "Present";
        case Status::Absent: return "Absent";
        case Status::Excused: return "Excused";
        case Status::Late: return "Late";
    }
    throw std::logic_error("Unknown database status");
}

inline Json details(const Session& lesson) {
    return Json{{"id", lesson.id}, {"subject", lesson.subject}, {"date", lesson.date},
                {"group", lesson.groupName}, {"groupId", lesson.groupId}, {"closed", lesson.closed},
                {"duration", lesson.duration}, {"endsAt", static_cast<std::int64_t>(lesson.endsAt)}};
}

inline void addCounts(Json& data, const Counts& counts) {
    data["present"] = counts.present;
    data["absent"] = counts.absent;
    data["late"] = counts.late;
    data["excused"] = counts.excused;
    data["notMarked"] = counts.notMarked;
    data["total"] = totalMarks(counts);
    data["rate"] = attendancePercent(counts);
}

// The professor receives a roster. A student's response never includes classmates.
inline Json roster(Database& db, const Session& lesson) {
    Json data = details(lesson);
    std::vector<Json> students;
    Counts counts;
    for (const auto& row : db.getAttendanceForLesson(lesson.id)) {
        auto status = label(row, lesson.closed);
        countMark(counts, status);
        students.push_back(Json{{"id", row.studentId}, {"name", row.studentName},
            {"number", row.studentNumber}, {"status", status},
            {"method", row.method}, {"updatedAt", row.updatedAt}});
    }
    addCounts(data, counts);
    data["students"] = std::move(students);
    return data;
}

inline Json overview(Database& db, auth::Auth& accounts, const auth::User& user) {
    const int owner = user.accountId;
    std::vector<Json> groups, students, lessons;
    for (const auto& group : db.getGroups(owner))
        groups.push_back(Json{{"id", group.id}, {"name", group.name}});
    for (const auto& student : db.getStudents(owner)) {
        bool managed = attendance::canEdit(student, owner);
        bool canInvite = managed && !db.sharedAccess(student.id, owner);
        std::vector<Json> groupIds;
        for (int id : student.groups) groupIds.push_back(id);

        students.push_back(Json{{"id", student.id}, {"number", student.studentNumber},
            {"name", student.name}, {"groupId", student.groupId},
            {"groupIds", std::move(groupIds)}, {"managed", managed}, {"canInvite", canInvite},
            {"active", accounts.activated(student.id)}});
    }
    for (const auto& lesson : db.getLessons(0, owner)) lessons.push_back(roster(db, lesson));
    Json data;
    data["lessons"] = std::move(lessons);
    data["students"] = std::move(students);
    data["groups"] = std::move(groups);
    data["canAddProfessor"] = owner == 0;
    data["widgets"] = user.widgets;
    return data;
}

inline Json history(Database& db, int studentId) {
    std::vector<Json> lessons;
    Counts counts;
    for (const auto& lesson : db.getLessons(studentId)) {
        auto rows = db.getAttendanceForLesson(lesson.id, studentId);
        if (rows.empty()) continue;
        auto data = details(lesson);
        string status = label(rows.front(), lesson.closed);
        countMark(counts, status);
        data["status"] = status;
        data["updatedAt"] = rows.front().updatedAt;
        lessons.push_back(std::move(data));
    }
    Json data;
    data["lessons"] = std::move(lessons);
    addCounts(data["stats"], counts);
    return data;
}

inline void setStatus(Database& db, const Session& lesson, const Fields& body) {
    auto student = db.findStudentByNumber(field(body, "student"));
    if (!student) throw std::invalid_argument("Student not found.");
    string status = field(body, "status");
    if (status == "Not marked") {
        if (lesson.closed) throw std::invalid_argument("Closed sessions need a final status.");
        db.clearStatus(lesson.id, student->id);
        return;
    }
    if (status == "Present") db.setAttendanceStatus(lesson.id, student->id, Status::Present);
    else if (status == "Absent") db.setAttendanceStatus(lesson.id, student->id, Status::Absent);
    else if (status == "Excused") db.setAttendanceStatus(lesson.id, student->id, Status::Excused);
    else if (status == "Late") db.setAttendanceStatus(lesson.id, student->id, Status::Late);
    else throw std::invalid_argument("Select a valid attendance status.");
}

// The signed-in account supplies the identity. Code, roster and mark must all agree.
inline response checkIn(Database& db, qr_attendance::Module& qr, int id, int studentId, const string& code) {
    // 1. Проверяем, есть ли студент в списке именно этого занятия.
    if (id <= 0 || studentId <= 0) return error(403, "Invalid lesson or student.");
    auto lessons = db.getLessons(studentId, 0, id);
    if (lessons.empty()) return error(403, "You are not on this session’s roster.");
    const Session& lesson = lessons.front();
    if (lesson.closed) return error(410, "Check-in has ended.");

    // 2. Проверяем срок действия кода. Для ручного ввода ограничиваем число попыток.
    bool manual = code.size() == 8;
    if (manual && !qr.mayTry(studentId))
        return error(429, "Too many incorrect codes. Scan the QR or wait one minute.");
    if (!qr.accepts(std::to_string(id), code)) {
        if (manual) qr.recordMiss(studentId);
        return error(410, "Invalid or expired code. Use the current code or scan again.");
    }

    // 3. Записываем отметку один раз. Не перезаписываем решение преподавателя.
    auto result = db.markPresent(id, studentId);
    if (result == attendance::ScanResult::AlreadyPresent)
        return error(409, "You’re already marked present for this session.");
    if (result == attendance::ScanResult::ExistingOtherStatus)
        return error(409, "Your attendance is already recorded. Contact your professor for changes.");
    return response(details(lesson));
}

} // namespace web
