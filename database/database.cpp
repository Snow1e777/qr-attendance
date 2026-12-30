#include "database.h"
#include "statement.h"
#include "sql.h"

using namespace std;

namespace attendance {

// Return the id of the row we just added.
static int last_id(sqlite3* db) {
    return static_cast<int>(sqlite3_last_insert_rowid(db));
}

static bool has_column(sqlite3* db, const string& table, const string& column) {
    Statement query(db, "SELECT 1 FROM pragma_table_info(?1) WHERE name = ?2");
    query.bindText(1, table);
    query.bindText(2, column);

    return query.step() == SQLITE_ROW;
}

// A name or number cannot contain only spaces.
static void check_text(const string& text) {
    bool is_blank = text.find_first_not_of(" \t\r\n") == string::npos;
    bool has_zero = text.find('\0') != string::npos;

    if (is_blank || has_zero) {
        throw invalid_argument("Enter a non-empty value.");
    }
}

static void check_changes(sqlite3* db) {
    if (sqlite3_changes(db) == 0) {
        throw invalid_argument("The record no longer exists.");
    }
}

// Read the six columns in the same order as the SELECT query.
static Student read_student(sqlite3_stmt* row) {
    int id = sqlite3_column_int(row, 0);
    string number = columnText(row, 1);
    string name = columnText(row, 2);
    int group_id = sqlite3_column_int(row, 3);
    int creator_id = sqlite3_column_int(row, 4);
    bool visible = sqlite3_column_int(row, 5) != 0;

    return {id, number, name, group_id, creator_id, visible, {}};
}

// SQLite stores the four statuses as text.
string toString(Status status) {
    if (status == Status::Present) {
        return "present";
    }
    else if (status == Status::Absent) {
        return "absent";
    }
    else if (status == Status::Excused) {
        return "excused";
    }
    else if (status == Status::Late) {
        return "late";
    }
    else {
        throw invalid_argument("Unknown attendance status.");
    }
}

Status statusFromString(const string& value) {
    if (value == "present") {
        return Status::Present;
    }
    else if (value == "absent") {
        return Status::Absent;
    }
    else if (value == "excused") {
        return Status::Excused;
    }
    else if (value == "late") {
        return Status::Late;
    }
    else {
        throw invalid_argument("Unknown attendance status.");
    }
}

Database::Database(const string& database_path) {
    try {
        int result = sqlite3_open(database_path.c_str(), &db_);
        if (result != SQLITE_OK) {
            throw runtime_error(string("Cannot open database: ") + sqlite3_errmsg(db_));
        }

        sqlite3_busy_timeout(db_, 3000);

        // Old tables may need new columns. Keep references to their original names.
        execute(db_, "PRAGMA foreign_keys = OFF");
        execute(db_, "PRAGMA legacy_alter_table = ON");
        initialize();
        execute(db_, "PRAGMA legacy_alter_table = OFF");
        execute(db_, "PRAGMA foreign_keys = ON");
    }
    catch (...) {
        sqlite3_close(db_);
        throw;
    }
}

Database::~Database() {
    sqlite3_close(db_);
}

// Older projects stored one group per student and had no lesson timer.
static void prepare_old_lessons(sqlite3* db) {
    if (!has_column(db, "lessons", "closed")) {
        execute(db, "ALTER TABLE lessons ADD COLUMN closed INTEGER NOT NULL DEFAULT 0");
    }

    execute(db, R"SQL(
        ALTER TABLE lessons ADD COLUMN duration INTEGER NOT NULL DEFAULT 0 CHECK(duration >= 0);
        ALTER TABLE lessons ADD COLUMN ends_at INTEGER NOT NULL DEFAULT 0 CHECK(ends_at >= 0);
        DROP INDEX IF EXISTS idx_attendance_lesson;
        ALTER TABLE attendance RENAME TO old_attendance;
    )SQL");
}

// Keep old passwords. Use student numbers for accounts that had no username.
static void prepare_old_accounts(sqlite3* db) {
    if (!has_column(db, "accounts", "username")) {
        execute(db, R"SQL(
            ALTER TABLE accounts ADD COLUMN username TEXT;
            UPDATE accounts SET username = 'professor' WHERE id = 0;
            UPDATE accounts SET username = (
                SELECT student_number FROM students WHERE id = accounts.student_id
            ) WHERE id > 0;
        )SQL");
    }

    execute(db, R"SQL(
        DROP INDEX IF EXISTS student_logins;
        DROP INDEX IF EXISTS professor_logins;
        ALTER TABLE accounts RENAME TO old_accounts;
    )SQL");
}

static void copy_old_groups(sqlite3* db) {
    execute(db, R"SQL(
        INSERT INTO groups(id, name) SELECT id, name FROM old_groups;
        INSERT INTO students(id, student_number, name)
            SELECT id, student_number, name FROM old_students;
        INSERT INTO enrollments(student_id, group_id)
            SELECT id, group_id FROM old_students;
        DROP TABLE old_students;
        DROP TABLE old_groups;
    )SQL");
}

// Include old marks even if the student has already moved to another group.
static void copy_old_marks(sqlite3* db) {
    execute(db, R"SQL(
        INSERT INTO lesson_roster(student_id, lesson_id)
            SELECT e.student_id, l.id FROM enrollments e
            JOIN lessons l ON l.group_id = e.group_id
            UNION SELECT student_id, lesson_id FROM old_attendance;
        INSERT INTO attendance(student_id, lesson_id, status, method, updated_at)
            SELECT student_id, lesson_id, status, method, updated_at FROM old_attendance;
        DROP TABLE old_attendance;
    )SQL");
}

void Database::initialize() {
    Transaction change(db_);

    bool old_lessons = has_column(db_, "lessons", "id") && !has_column(db_, "lessons", "duration");
    bool old_groups = has_column(db_, "students", "group_id");
    bool old_accounts = has_column(db_, "accounts", "id") && !has_column(db_, "accounts", "widgets");

    if (old_lessons) {
        prepare_old_lessons(db_);
    }
    if (old_accounts) {
        prepare_old_accounts(db_);
    }
    if (old_groups) {
        execute(db_, R"SQL(
            DROP TRIGGER IF EXISTS snapshot_roster;
            ALTER TABLE groups RENAME TO old_groups;
            ALTER TABLE students RENAME TO old_students;
        )SQL");
    }

    // Create missing tables, indexes and triggers from schema.sql.
    execute(db_, schemaSql);

    if (old_groups) {
        copy_old_groups(db_);
    }
    if (old_accounts) {
        execute(db_, R"SQL(
            INSERT INTO accounts(id, student_id, lecturer_name, username, password_hash, salt)
            SELECT id, student_id, lecturer_name, username, password_hash, salt FROM old_accounts;
            DROP TABLE old_accounts;
        )SQL");
    }
    if (old_lessons) {
        copy_old_marks(db_);
    }

    Statement check(db_, "PRAGMA foreign_key_check");
    if (check.step() == SQLITE_ROW) {
        throw runtime_error("Invalid foreign key in database. No migration was applied.");
    }

    change.commit();
}

// A professor sees only their own groups.
vector<Group> Database::getGroups(int owner) const {
    Statement query(db_, "SELECT id, name FROM groups WHERE owner_id = ?1 ORDER BY name COLLATE NOCASE, id");
    query.bindInt(1, owner);

    vector<Group> groups;
    while (query.step() == SQLITE_ROW) {
        Group group;
        group.id = sqlite3_column_int(query.get(), 0);
        group.name = columnText(query.get(), 1);
        groups.push_back(group);
    }

    return groups;
}

int Database::groupId(const string& name, int owner) const {
    vector<Group> groups = getGroups(owner);
    return findGroup(groups, name);
}

int Database::addGroup(const string& name, int owner) {
    check_text(name);

    Statement query(db_, "INSERT INTO groups(name, owner_id) VALUES (?1, ?2)");
    query.bindText(1, name);
    query.bindInt(2, owner);
    query.step("A group with this name already exists.");

    return last_id(db_);
}

void Database::updateGroup(int id, const string& name, int owner) {
    check_text(name);

    Statement query(db_, "UPDATE groups SET name = ?1 WHERE id = ?2 AND owner_id = ?3");
    query.bindText(1, name);
    query.bindInt(2, id);
    query.bindInt(3, owner);
    query.step("A group with this name already exists.");
    check_changes(db_);
}

void Database::deleteGroup(int id, int owner) {
    Statement query(db_, "DELETE FROM groups WHERE id = ?1 AND owner_id = ?2");
    query.bindInt(1, id);
    query.bindInt(2, owner);
    query.step("Groups with students or sessions cannot be deleted.");
    check_changes(db_);
}

void Database::requireGroup(int id, int owner) const {
    Statement query(db_, "SELECT 1 FROM groups WHERE id = ?1 AND owner_id = ?2");
    query.bindInt(1, id);
    query.bindInt(2, owner);

    if (query.step() != SQLITE_ROW) {
        throw invalid_argument("Group not found.");
    }
}

void Database::requireCreator(int student_id, int owner) const {
    Statement query(db_, "SELECT 1 FROM students WHERE id = ?1 AND creator_id = ?2");
    query.bindInt(1, student_id);
    query.bindInt(2, owner);

    if (query.step() != SQLITE_ROW) {
        throw invalid_argument("Cannot manage this student account.");
    }
}

// Count only the groups of this professor.
static int count_groups(sqlite3* db, int student_id, int owner) {
    Statement query(db, R"SQL(
        SELECT COUNT(*) FROM enrollments e
        JOIN groups g ON g.id = e.group_id
        WHERE e.student_id = ?1 AND g.owner_id = ?2
    )SQL");
    query.bindInt(1, student_id);
    query.bindInt(2, owner);
    query.step();

    return sqlite3_column_int(query.get(), 0);
}

static void add_membership(sqlite3* db, int student_id, int group_id) {
    Statement query(db, "INSERT INTO enrollments(student_id, group_id) VALUES (?1, ?2)");
    query.bindInt(1, student_id);
    query.bindInt(2, group_id);
    query.step("This student is already in that group.");
}

// Save the new profile and its first group together.
int Database::addStudent(const string& student_number, const string& name, int group_id, int owner) {
    check_text(student_number);
    check_text(name);

    Transaction change(db_);
    requireGroup(group_id, owner);

    Statement query(db_, "INSERT INTO students(student_number, name, creator_id) VALUES (?1, ?2, ?3)");
    query.bindText(1, student_number);
    query.bindText(2, name);
    query.bindInt(3, owner);
    query.step("This number is registered. Choose a suggestion or ask the student to enable directory listing.");

    int student_id = last_id(db_);
    add_membership(db_, student_id, group_id);
    change.commit();

    return student_id;
}

void Database::enroll(int student_id, int group_id, int owner) {
    Transaction change(db_);
    requireGroup(group_id, owner);

    Statement profile(db_, "SELECT creator_id, discoverable FROM students WHERE id = ?1");
    profile.bindInt(1, student_id);
    if (profile.step() != SQLITE_ROW) {
        throw invalid_argument("The record no longer exists.");
    }

    // Private profiles are available only to teachers who already know the student.
    bool is_creator = sqlite3_column_int(profile.get(), 0) == owner;
    bool in_directory = sqlite3_column_int(profile.get(), 1) != 0;
    if (!is_creator && !in_directory && count_groups(db_, student_id, owner) == 0) {
        throw invalid_argument("The record no longer exists.");
    }

    add_membership(db_, student_id, group_id);
    change.commit();
}

void Database::unenroll(int student_id, int group_id, int owner) {
    Transaction change(db_);
    requireGroup(group_id, owner);

    // The creator must keep at least one group for this student.
    optional<Student> student = findStudentById(student_id);
    if (!student || (canEdit(*student, owner) && count_groups(db_, student_id, owner) <= 1)) {
        throw invalid_argument("Keep one home group or move the student instead.");
    }

    Statement query(db_, "DELETE FROM enrollments WHERE student_id = ?1 AND group_id = ?2");
    query.bindInt(1, student_id);
    query.bindInt(2, group_id);
    query.step();
    if (sqlite3_changes(db_) == 0) {
        throw invalid_argument("Keep one home group or move the student instead.");
    }
    change.commit();
}

void Database::updateStudent(int id, const string& number, const string& name, int group_id, int owner) {
    check_text(number);
    check_text(name);

    Transaction change(db_);
    requireCreator(id, owner);
    requireGroup(group_id, owner);

    Statement query(db_, "UPDATE students SET student_number = ?1, name = ?2 WHERE id = ?3");
    query.bindText(1, number);
    query.bindText(2, name);
    query.bindInt(3, id);
    query.step("The student number is already in use.");
    check_changes(db_);

    // With several groups, use enroll and unenroll to change them one at a time.
    if (count_groups(db_, id, owner) == 1) {
        Statement update(db_, R"SQL(
            UPDATE enrollments SET group_id = ?1
            WHERE student_id = ?2 AND group_id IN (SELECT id FROM groups WHERE owner_id = ?3)
        )SQL");
        update.bindInt(1, group_id);
        update.bindInt(2, id);
        update.bindInt(3, owner);
        update.step();
    }

    change.commit();
}

static bool has_other_groups(sqlite3* db, int student_id, int owner) {
    Statement groups(db, R"SQL(
        SELECT 1 FROM enrollments e
        JOIN groups g ON g.id = e.group_id
        WHERE e.student_id = ?1 AND g.owner_id <> ?2
    )SQL");
    groups.bindInt(1, student_id);
    groups.bindInt(2, owner);
    return groups.step() == SQLITE_ROW;
}

// A different professor may have this student in a current or past class.
bool Database::sharedAccess(int student_id, int owner) const {
    if (has_other_groups(db_, student_id, owner)) {
        return true;
    }

    Statement lessons(db_, R"SQL(
        SELECT 1 FROM lesson_roster r
        JOIN lessons l ON l.id = r.lesson_id
        JOIN groups g ON g.id = l.group_id
        WHERE r.student_id = ?1 AND g.owner_id <> ?2
    )SQL");
    lessons.bindInt(1, student_id);
    lessons.bindInt(2, owner);

    return lessons.step() == SQLITE_ROW;
}

void Database::deleteStudent(int id, int owner) {
    Transaction change(db_);
    requireCreator(id, owner);
    if (has_other_groups(db_, id, owner)) {
        throw invalid_argument("Cannot delete a shared student.");
    }

    Statement query(db_, "DELETE FROM students WHERE id = ?1");
    query.bindInt(1, id);
    query.step("Students with session history cannot be deleted.");
    check_changes(db_);
    change.commit();
}

void Database::setDiscoverable(int student_id, bool visible) {
    Statement query(db_, "UPDATE students SET discoverable = ?1 WHERE id = ?2");
    query.bindInt(1, visible);
    query.bindInt(2, student_id);
    query.step();
    check_changes(db_);
}

string Database::studentGroups(int student_id) const {
    Statement query(db_, R"SQL(
        SELECT g.name, a.lecturer_name FROM enrollments e
        JOIN groups g ON g.id = e.group_id
        JOIN accounts a ON a.id = g.owner_id
        WHERE e.student_id = ?1 ORDER BY g.owner_id DESC, g.name
    )SQL");
    query.bindInt(1, student_id);

    string result;
    while (query.step() == SQLITE_ROW) {
        string group_name = columnText(query.get(), 0);
        string teacher_name = columnText(query.get(), 1);
        if (!result.empty()) {
            result += " · ";
        }
        result += group_name + " (" + teacher_name + ")";
    }

    return result;
}

// A student who belongs to two groups still gets one profile.
vector<Student> Database::getStudents(int owner) const {
    Statement query(db_, R"SQL(
        SELECT s.id, s.student_number, s.name, g.id, s.creator_id, s.discoverable
        FROM students s
        JOIN enrollments e ON s.id = e.student_id
        JOIN groups g ON g.id = e.group_id
        WHERE g.owner_id = ?1 ORDER BY s.name COLLATE NOCASE, s.id, g.id
    )SQL");
    query.bindInt(1, owner);

    vector<Student> students;
    while (query.step() == SQLITE_ROW) {
        Student student = read_student(query.get());
        addToList(students, student);
    }

    return students;
}

// Show students who agreed to be found and are not in this teacher's groups yet.
vector<Student> Database::directory(int owner) const {
    Statement query(db_, R"SQL(
        SELECT s.id, s.student_number, s.name, 0, s.creator_id, s.discoverable
        FROM students s
        WHERE s.discoverable = 1 AND NOT EXISTS (
            SELECT 1 FROM enrollments e
            JOIN groups g ON g.id = e.group_id
            WHERE e.student_id = s.id AND g.owner_id = ?1
        )
        ORDER BY s.name COLLATE NOCASE, s.id
    )SQL");
    query.bindInt(1, owner);

    vector<Student> students;
    while (query.step() == SQLITE_ROW) {
        students.push_back(read_student(query.get()));
    }

    return students;
}

vector<Student> Database::getStudentsByGroup(int group_id) const {
    Statement query(db_, R"SQL(
        SELECT s.id, s.student_number, s.name, e.group_id, s.creator_id, s.discoverable
        FROM students s
        JOIN enrollments e ON e.student_id = s.id
        WHERE e.group_id = ?1 ORDER BY s.name COLLATE NOCASE, s.id
    )SQL");
    query.bindInt(1, group_id);

    vector<Student> students;
    while (query.step() == SQLITE_ROW) {
        students.push_back(read_student(query.get()));
    }

    return students;
}

optional<Student> Database::findStudentByNumber(const string& student_number) const {
    Statement query(db_, "SELECT id FROM students WHERE student_number = ?1");
    query.bindText(1, student_number);
    if (query.step() != SQLITE_ROW) {
        return nullopt;
    }

    int student_id = sqlite3_column_int(query.get(), 0);
    return findStudentById(student_id);
}

optional<Student> Database::findStudentById(int student_id) const {
    // When a single group is needed, prefer the creator's group.
    Statement query(db_, R"SQL(
        SELECT s.id, s.student_number, s.name, e.group_id, s.creator_id, s.discoverable
        FROM students s
        LEFT JOIN enrollments e ON e.student_id = s.id
        LEFT JOIN groups g ON g.id = e.group_id
        WHERE s.id = ?1
        ORDER BY (g.owner_id = s.creator_id) DESC, e.group_id LIMIT 1
    )SQL");
    query.bindInt(1, student_id);

    if (query.step() == SQLITE_ROW) {
        return read_student(query.get());
    }
    else {
        return nullopt;
    }
}

int Database::addTeacher(const string& name) {
    check_text(name);

    Statement query(db_, "INSERT INTO teachers(name) VALUES (?1)");
    query.bindText(1, name);
    query.step();

    return last_id(db_);
}

int Database::teacherId(const string& name) {
    Statement query(db_, "SELECT id FROM teachers WHERE name = ?1 ORDER BY id LIMIT 1");
    query.bindText(1, name);

    if (query.step() == SQLITE_ROW) {
        return sqlite3_column_int(query.get(), 0);
    }
    else {
        return addTeacher(name);
    }
}

int Database::addSubject(const string& name) {
    check_text(name);

    Statement query(db_, "INSERT INTO subjects(name) VALUES (?1)");
    query.bindText(1, name);
    query.step();

    return last_id(db_);
}

int Database::subjectId(const string& name) {
    Statement query(db_, "SELECT id FROM subjects WHERE name = ?1");
    query.bindText(1, name);

    if (query.step() == SQLITE_ROW) {
        return sqlite3_column_int(query.get(), 0);
    }
    else {
        return addSubject(name);
    }
}

// The snapshot_roster trigger saves the group list when the lesson starts.
int Database::createLesson(int group_id, int subject_id, int teacher_id,
                           const string& starts_at, const string& qr_token, int duration) {
    // An empty token gets a unique internal key. Zero minutes means no time limit.
    Statement query(db_, R"SQL(
        INSERT INTO lessons(group_id, subject_id, teacher_id, starts_at, qr_token, duration, ends_at)
        VALUES (?1, ?2, ?3, ?4,
                CASE WHEN ?5 = '' THEN 'web-' || hex(randomblob(16)) ELSE ?5 END,
                ?6, CASE WHEN ?6 = 0 THEN 0 ELSE unixepoch() + 60 * ?6 END)
    )SQL");
    query.bindInt(1, group_id);
    query.bindInt(2, subject_id);
    query.bindInt(3, teacher_id);
    query.bindText(4, starts_at);
    query.bindText(5, qr_token);
    query.bindInt(6, duration);
    query.step("The session could not be created. Check its group, subject and duration.");

    return last_id(db_);
}

// A professor gets their groups. A student gets their own lesson history.
vector<Session> Database::getLessons(int student_id, int owner, int lesson_id) const {
    Statement query(db_, R"SQL(
        SELECT l.id, s.name, g.name, l.starts_at, l.closed, l.duration, l.ends_at, g.id
        FROM lessons l
        JOIN subjects s ON s.id = l.subject_id
        JOIN groups g ON g.id = l.group_id
        WHERE (?3 = 0 OR l.id = ?3)
          AND (
            (?1 = 0 AND g.owner_id = ?2)
            OR (?1 > 0 AND l.id IN (SELECT lesson_id FROM lesson_roster WHERE student_id = ?1))
          )
        ORDER BY l.id DESC
    )SQL");
    query.bindInt(1, student_id);
    query.bindInt(2, owner);
    query.bindInt(3, lesson_id);

    vector<Session> lessons;
    while (query.step() == SQLITE_ROW) {
        sqlite3_stmt* row = query.get();
        Session lesson;
        lesson.id = sqlite3_column_int(row, 0);
        lesson.subject = columnText(row, 1);
        lesson.groupName = columnText(row, 2);
        lesson.date = columnText(row, 3);
        lesson.closed = sqlite3_column_int(row, 4) != 0;
        lesson.duration = sqlite3_column_int(row, 5);
        lesson.endsAt = sqlite3_column_int64(row, 6);
        lesson.groupId = sqlite3_column_int(row, 7);
        lessons.push_back(lesson);
    }

    return lessons;
}

void Database::closeLesson(int id) {
    Statement query(db_, "UPDATE lessons SET closed = 1 WHERE id = ?1");
    query.bindInt(1, id);
    query.step();
    check_changes(db_);
}

// Return the closed lesson ids so the server can stop their QR codes.
vector<int> Database::expireLessons() {
    Statement query(db_, R"SQL(
        UPDATE lessons SET closed = 1
        WHERE closed = 0 AND ends_at > 0 AND ends_at <= unixepoch()
        RETURNING id
    )SQL");

    vector<int> ids;
    while (query.step() == SQLITE_ROW) {
        int id = sqlite3_column_int(query.get(), 0);
        ids.push_back(id);
    }

    return ids;
}

optional<Lesson> Database::findLessonByToken(const string& qr_token) const {
    Statement query(db_, R"SQL(
        SELECT id, group_id, subject_id, teacher_id, starts_at, qr_token
        FROM lessons WHERE qr_token = ?1
    )SQL");
    query.bindText(1, qr_token);

    if (query.step() != SQLITE_ROW) {
        return nullopt;
    }

    sqlite3_stmt* row = query.get();
    Lesson lesson;
    lesson.id = sqlite3_column_int(row, 0);
    lesson.groupId = sqlite3_column_int(row, 1);
    lesson.subjectId = sqlite3_column_int(row, 2);
    lesson.teacherId = sqlite3_column_int(row, 3);
    lesson.startsAt = columnText(row, 4);
    lesson.qrToken = columnText(row, 5);

    return lesson;
}

void Database::ensureStudentBelongsToLesson(int lesson_id, int student_id, bool require_open) const {
    Statement query(db_, R"SQL(
        SELECT l.closed, l.ends_at > 0 AND l.ends_at <= unixepoch()
        FROM lesson_roster r
        JOIN lessons l ON l.id = r.lesson_id
        WHERE r.student_id = ?1 AND r.lesson_id = ?2
    )SQL");
    query.bindInt(1, student_id);
    query.bindInt(2, lesson_id);

    if (query.step() != SQLITE_ROW) {
        throw invalid_argument("This student is not on the session roster.");
    }

    bool closed = sqlite3_column_int(query.get(), 0) != 0;
    bool expired = sqlite3_column_int(query.get(), 1) != 0;

    if (require_open && (closed || expired)) {
        throw invalid_argument("This session has ended.");
    }
}

ScanResult Database::markPresent(int lesson_id, int student_id) {
    // Check the time and the roster in the same query that saves the mark.
    Statement query(db_, R"SQL(
        INSERT INTO attendance(student_id, lesson_id, status, method)
        SELECT ?1, ?2, 'present', 'qr'
        FROM lesson_roster r JOIN lessons l ON l.id = r.lesson_id
        WHERE r.student_id = ?1 AND l.id = ?2 AND l.closed = 0
          AND (l.ends_at = 0 OR l.ends_at > unixepoch())
        ON CONFLICT(student_id, lesson_id) DO NOTHING
    )SQL");
    query.bindInt(1, student_id);
    query.bindInt(2, lesson_id);
    query.step();

    if (sqlite3_changes(db_) == 1) {
        return ScanResult::Marked;
    }

    // Nothing was saved. Check if the lesson ended or a mark already exists.
    ensureStudentBelongsToLesson(lesson_id, student_id, true);

    Statement check(db_, "SELECT status FROM attendance WHERE student_id = ?1 AND lesson_id = ?2");
    check.bindInt(1, student_id);
    check.bindInt(2, lesson_id);
    if (check.step() != SQLITE_ROW) {
        throw runtime_error("Attendance record unexpectedly missing");
    }

    string status = columnText(check.get(), 0);
    if (status == "present") {
        return ScanResult::AlreadyPresent;
    }
    else {
        return ScanResult::ExistingOtherStatus;
    }
}

// This is for the original console program. The server checks rotating codes separately.
ScanResult Database::checkInByToken(const string& qr_token, const string& student_number) {
    optional<Lesson> lesson = findLessonByToken(qr_token);
    if (!lesson) {
        throw invalid_argument("Invalid QR token");
    }

    optional<Student> student = findStudentByNumber(student_number);
    if (!student) {
        throw invalid_argument("Unknown student number");
    }

    return markPresent(lesson->id, student->id);
}

// The teacher can correct an existing mark even after the lesson ends.
void Database::setAttendanceStatus(int lesson_id, int student_id, Status status) {
    ensureStudentBelongsToLesson(lesson_id, student_id, false);

    Statement query(db_, R"SQL(
        INSERT INTO attendance(student_id, lesson_id, status, method)
        VALUES (?1, ?2, ?3, 'manual')
        ON CONFLICT(student_id, lesson_id) DO UPDATE SET
            status = excluded.status,
            method = 'manual',
            updated_at = CURRENT_TIMESTAMP
    )SQL");
    query.bindInt(1, student_id);
    query.bindInt(2, lesson_id);
    query.bindText(3, toString(status));
    query.step();
}

// Only an open lesson can have students without a mark.
void Database::clearStatus(int lesson_id, int student_id) {
    ensureStudentBelongsToLesson(lesson_id, student_id, true);

    Statement query(db_, "DELETE FROM attendance WHERE lesson_id = ?1 AND student_id = ?2");
    query.bindInt(1, lesson_id);
    query.bindInt(2, student_id);
    query.step();
}

vector<AttendanceRow> Database::getAttendanceForLesson(int lesson_id, int student_id) const {
    Statement exists(db_, "SELECT 1 FROM lessons WHERE id = ?1");
    exists.bindInt(1, lesson_id);
    if (exists.step() != SQLITE_ROW) {
        throw invalid_argument("Session not found.");
    }

    // LEFT JOIN keeps students who have not checked in yet.
    Statement query(db_, R"SQL(
        SELECT s.id, s.student_number, s.name, COALESCE(a.status, 'absent'),
               COALESCE(a.method, 'none'), a.updated_at
        FROM lesson_roster r
        JOIN students s ON s.id = r.student_id
        LEFT JOIN attendance a ON a.lesson_id = r.lesson_id AND a.student_id = r.student_id
        WHERE r.lesson_id = ?1 AND (?2 = 0 OR s.id = ?2)
        ORDER BY s.name COLLATE NOCASE, s.id
    )SQL");
    query.bindInt(1, lesson_id);
    query.bindInt(2, student_id);

    vector<AttendanceRow> rows;
    while (query.step() == SQLITE_ROW) {
        sqlite3_stmt* row = query.get();
        AttendanceRow mark;
        mark.studentId = sqlite3_column_int(row, 0);
        mark.studentNumber = columnText(row, 1);
        mark.studentName = columnText(row, 2);
        mark.status = statusFromString(columnText(row, 3));
        mark.method = columnText(row, 4);
        mark.updatedAt = columnText(row, 5);
        rows.push_back(mark);
    }

    return rows;
}

} // namespace attendance
