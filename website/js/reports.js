import { $, esc, day, icon, heading, options, empty } from './ui.js';
import { charts, totals, percent } from './charts.js';

export function exportButtons() {
  return `<button id="csv" class="btn">${icon('download',16)} CSV</button>
    <button id="pdf" class="btn">${icon('file-text',16)} Print / PDF</button>`;
}

function csvCell(value) {
  let text = String(value);
  // Keep spreadsheet readers from treating names or numbers as formulas.
  if (/^\s*[=+@-]/.test(text)) text = "'" + text;
  return '"' + text.replaceAll('"', '""') + '"';
}

function saveCSV(rows) {
  const content = rows.map(row => row.map(csvCell).join(',')).join('\r\n');
  const url = URL.createObjectURL(new Blob(['\ufeff', content], {type:'text/csv;charset=utf-8'}));
  const link = document.createElement('a');
  link.href = url;
  link.download = 'attendance.csv';
  link.click();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}

// A separate print view supports Unicode names, page breaks and repeated headings.
// The browser's print dialog can save the result as a PDF, entirely offline.
export function bindExports(sessions) {
  const header = ['Date','Subject','Group','Student number','Name','Status','Updated (UTC)'];
  const rows = sessions.flatMap(s => s.students.map(student => [
    s.date.slice(0,10), s.subject, s.group, student.number, student.name, student.status, student.updatedAt
  ]));
  $('#csv').disabled = $('#pdf').disabled = !rows.length;
  $('#csv').onclick = () => saveCSV([header, ...rows]);
  $('#pdf').onclick = () => {
    $('#print').innerHTML = `<h1>Attendance report</h1>
      <p>${sessions.length} session${sessions.length === 1 ? '' : 's'} · ${rows.length} record${rows.length === 1 ? '' : 's'} · Attendance rate ${percent(totals(sessions))}</p>
      <table><thead><tr>${header.map(label => `<th>${label}</th>`).join('')}</tr></thead>
      <tbody>${rows.map(row => `<tr>${row.map(value => `<td>${esc(value)}</td>`).join('')}</tr>`).join('')}</tbody></table>`;
    window.print();
  };
}

export function reports(data) {
  const subjects = [...new Set(data.lessons.map(s => s.subject))].sort();
  $('#main').innerHTML = heading('Reports', 'Filter sessions and export attendance records.', exportButtons()) +
    `<section class="filters card">
      <label>Group<select id="group"><option value="">All groups</option>${options(data.groups)}</select></label>
      <label>Subject<select id="subject"><option value="">All subjects</option>${options(subjects)}</select></label>
      <label>From<input type="date" id="from"></label><label>To<input type="date" id="to"></label>
      <button class="btn" id="clear">Reset</button>
    </section>
    <div id="results"></div>`;
  function update() {
    const sessions = data.lessons.filter(s =>
      (!$('#group').value || String(s.groupId) === $('#group').value) &&
      (!$('#subject').value || s.subject === $('#subject').value) &&
      (!$('#from').value || s.date.slice(0,10) >= $('#from').value) &&
      (!$('#to').value || s.date.slice(0,10) <= $('#to').value));
    const summary = totals(sessions);
    $('#results').innerHTML = !sessions.length ?
      empty('No matching sessions', 'Try another group or date range.') : `
      ${charts(sessions)}
      <section class="card list">
        <div class="card-head"><h2>Session summary</h2><strong>${percent(summary)} attendance</strong></div>
        <div class="scroll"><table>
          <thead><tr><th>Session</th><th>Group</th><th>Present</th><th>Late</th><th>Absent</th><th>Excused</th><th>Not marked</th><th>Rate</th></tr></thead>
          <tbody>${sessions.map(s => `<tr>
            <td><a class="link" href="/lesson/${s.id}">${esc(s.subject)}</a><small>${day(s.date)}</small></td>
            <td data-label="Group">${esc(s.group)}</td><td data-label="Present">${s.present}</td>
            <td data-label="Late">${s.late}</td><td data-label="Absent">${s.absent}</td>
            <td data-label="Excused">${s.excused}</td><td data-label="Not marked">${s.notMarked}</td><td data-label="Rate">${percent(s)}</td></tr>`).join('')}</tbody>
        </table></div>
      </section>
      <p class="note">Rate includes present and late students. Excused and unmarked entries are excluded.</p>`;
    bindExports(sessions);
  }
  $('.filters').onchange = update;
  $('#clear').onclick = () => {
    document.querySelectorAll('.filters input, .filters select').forEach(field => field.value = '');
    update();
  };
  update();
}
