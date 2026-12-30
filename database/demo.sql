-- This script runs once, only for a new demo workspace.
INSERT INTO groups(id,name) VALUES (1,'Group A'), (2,'Group B');
INSERT INTO groups(id,name,owner_id) VALUES (3,'Group C',-1), (4,'Group D',-1);
INSERT INTO students(id,student_number,name,creator_id) VALUES
    (1,'S001','Student One',0),
    (2,'S002','Student Two',0),
    (3,'S003','Student Three',0),
    (4,'S004','Student Four',0),
    (5,'S005','Student Five',0),
    (6,'S006','Student Six',0),
    (7,'S007','Student Seven',-1),
    (8,'S008','Student Eight',-1),
    (9,'S009','Student Nine',-1);
INSERT INTO enrollments(student_id,group_id) VALUES
    (1,1),(2,1),(3,1),(4,1),(5,2),(6,2),(7,3),(8,3),(9,4);
INSERT INTO teachers(id,name) VALUES (1,'Demo Professor');
INSERT INTO subjects(id,name) VALUES (1,'Programming'),(2,'Mathematics');
INSERT INTO lessons(id,group_id,subject_id,teacher_id,starts_at,qr_token) VALUES
    (1,1,1,1,date('now','-7 days'),'sample-1'),
    (2,1,2,1,date('now','-5 days'),'sample-2'),
    (3,1,1,1,date('now','-2 days'),'sample-3'),
    (4,2,2,1,date('now','-1 day'),'sample-4');
INSERT INTO attendance(student_id,lesson_id,status,method) VALUES
    (1,1,'present','qr'), (2,1,'late','manual'), (3,1,'excused','manual'),
    (2,2,'present','qr'), (3,2,'present','qr'), (4,2,'late','manual'),
    (1,3,'present','qr'), (2,3,'present','qr'), (3,3,'late','manual'), (4,3,'present','qr'),
    (5,4,'present','qr');
-- The close trigger records every remaining absence.
UPDATE lessons SET closed=1;
CREATE TABLE demo_workspace (id INTEGER PRIMARY KEY);
INSERT INTO demo_workspace VALUES(1);
