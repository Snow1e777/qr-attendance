CREATE TRIGGER IF NOT EXISTS mark_absences AFTER UPDATE OF closed ON lessons
WHEN NEW.closed = 1 AND OLD.closed = 0
BEGIN
    INSERT INTO attendance(student_id, lesson_id, status, method)
    SELECT student_id, NEW.id, 'absent', 'manual'
    FROM lesson_roster WHERE lesson_id = NEW.id
    ON CONFLICT(student_id, lesson_id) DO NOTHING;
END;

