PRAGMA foreign_keys = ON;

CREATE TABLE IF NOT EXISTS groups (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    name TEXT NOT NULL,
    owner_id INTEGER NOT NULL DEFAULT 0 CHECK(owner_id <= 0),
    UNIQUE(owner_id, name)
);

CREATE TABLE IF NOT EXISTS students (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    student_number TEXT NOT NULL UNIQUE,
    name TEXT NOT NULL,
    creator_id INTEGER NOT NULL DEFAULT 0 CHECK(creator_id <= 0),
    discoverable INTEGER NOT NULL DEFAULT 0 CHECK(discoverable IN (0,1))
);

-- A student can attend several groups without creating extra login accounts.
CREATE TABLE IF NOT EXISTS enrollments (
    student_id INTEGER NOT NULL REFERENCES students(id) ON DELETE CASCADE,
    group_id INTEGER NOT NULL REFERENCES groups(id) ON DELETE RESTRICT,
    PRIMARY KEY (student_id, group_id)
);

CREATE TABLE IF NOT EXISTS teachers (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    name TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS subjects (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    name TEXT NOT NULL UNIQUE
);

CREATE TABLE IF NOT EXISTS lessons (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    group_id INTEGER NOT NULL REFERENCES groups(id) ON DELETE RESTRICT,
    subject_id INTEGER NOT NULL REFERENCES subjects(id) ON DELETE RESTRICT,
    teacher_id INTEGER NOT NULL REFERENCES teachers(id) ON DELETE RESTRICT,
    starts_at TEXT NOT NULL,
    closed INTEGER NOT NULL DEFAULT 0 CHECK (closed IN (0,1)),
    qr_token TEXT NOT NULL UNIQUE,
    duration INTEGER NOT NULL DEFAULT 0 CHECK (duration >= 0),
    ends_at INTEGER NOT NULL DEFAULT 0 CHECK (ends_at >= 0)
);

-- Remember who was enrolled when the lesson began, even if a student moves later.
CREATE TABLE IF NOT EXISTS lesson_roster (
    student_id INTEGER NOT NULL REFERENCES students(id) ON DELETE RESTRICT,
    lesson_id INTEGER NOT NULL REFERENCES lessons(id) ON DELETE RESTRICT,
    PRIMARY KEY (student_id, lesson_id)
);

CREATE TABLE IF NOT EXISTS attendance (
    student_id INTEGER NOT NULL,
    lesson_id INTEGER NOT NULL,
    status TEXT NOT NULL CHECK (status IN ('present', 'absent', 'excused', 'late')),
    method TEXT NOT NULL CHECK (method IN ('qr', 'manual')),
    updated_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
    PRIMARY KEY (student_id, lesson_id),
    FOREIGN KEY (student_id, lesson_id)
        REFERENCES lesson_roster(student_id, lesson_id) ON DELETE RESTRICT
);

CREATE INDEX IF NOT EXISTS idx_enrolled_group ON enrollments(group_id);
CREATE INDEX IF NOT EXISTS idx_lessons_group_time ON lessons(group_id, starts_at);
CREATE INDEX IF NOT EXISTS idx_attendance_lesson ON attendance(lesson_id);
CREATE INDEX IF NOT EXISTS idx_roster_lesson ON lesson_roster(lesson_id);

-- These operations share the transaction that creates or closes the lesson.
CREATE TRIGGER IF NOT EXISTS snapshot_roster AFTER INSERT ON lessons
BEGIN
    INSERT INTO lesson_roster(student_id, lesson_id)
    SELECT student_id, NEW.id FROM enrollments WHERE group_id = NEW.group_id;
END;

-- Only add missing marks. Keep every mark already given by the teacher.
CREATE TRIGGER IF NOT EXISTS mark_absences AFTER UPDATE OF closed ON lessons
WHEN OLD.closed = 0 AND NEW.closed = 1
BEGIN
    INSERT INTO attendance(student_id, lesson_id, status, method)
    SELECT student_id, NEW.id, 'absent', 'manual'
    FROM lesson_roster
    WHERE lesson_id = NEW.id
    ON CONFLICT(student_id, lesson_id) DO NOTHING;
END;

-- Account 0 manages new professors. Additional professors have negative IDs.
CREATE TABLE IF NOT EXISTS accounts (
    id INTEGER PRIMARY KEY,
    student_id INTEGER UNIQUE REFERENCES students(id) ON DELETE CASCADE,
    lecturer_name TEXT,
    username TEXT NOT NULL,
    password_hash TEXT NOT NULL,
    salt TEXT NOT NULL,
    widgets TEXT NOT NULL DEFAULT 'trend,status',
    CHECK ((id <= 0 AND student_id IS NULL AND lecturer_name IS NOT NULL)
        OR (id > 0 AND student_id = id AND student_id IS NOT NULL AND lecturer_name IS NULL))
);
CREATE UNIQUE INDEX IF NOT EXISTS professor_logins ON accounts(username) WHERE id<=0;
CREATE UNIQUE INDEX IF NOT EXISTS student_logins ON accounts(username) WHERE id>0;
CREATE TABLE IF NOT EXISTS invitations (
    student_id INTEGER PRIMARY KEY REFERENCES students(id) ON DELETE CASCADE,
    code_hash TEXT NOT NULL,
    expires_at INTEGER NOT NULL
);
CREATE TABLE IF NOT EXISTS sessions (
    token_hash TEXT PRIMARY KEY NOT NULL,
    account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE,
    expires_at INTEGER NOT NULL
);
