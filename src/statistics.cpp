// Участник 4. Считаем отметки одного занятия или историю одного студента.
#include "statistics.h"
#include <cmath>

// Знак & позволяет изменить исходные счётчики.
void countMark(Counts& counts, const std::string& status) {
    if (status == "Present") counts.present++;
    else if (status == "Late") counts.late++;
    else if (status == "Absent") counts.absent++;
    else if (status == "Excused") counts.excused++;
    else if (status == "Not marked") counts.notMarked++;
}

// В общем списке есть все студенты, даже ещё не отмеченные.
int totalMarks(const Counts& counts) {
    return counts.present + counts.late + counts.absent
         + counts.excused + counts.notMarked;
}

// Опоздавшие тоже присутствовали. Освобождённых и ожидающих пропускаем.
int attendancePercent(const Counts& counts) {
    int attended = counts.present + counts.late;
    int decided = attended + counts.absent;
    if (decided == 0) return -1;  // На сайте показываем прочерк.

    double percent = 100.0 * attended / decided;
    return int(std::round(percent));
}
