import { $, esc, day, icon, avatar, badge, empty, heading, options, search, toast,
         modal, api, statuses, tones, timeOfDay } from './ui.js';
import { qrPanel, displayQR } from './qr.js';
import { exportButtons, bindExports } from './reports.js';

// Refresh the roster without replacing the search box or an open status menu.
export async function session(path) {
  let current = await api(path + '/data');
  let pending = false;
  const root = $('#main');
  root.innerHTML = `<a class="back" href="/lessons">${icon('arrow-left',16)} Sessions</a>` +
    heading(current.subject, `${esc(current.group)} <b>·</b> ${day(current.date)} <b>·</b> <span id="session-time"></span>`,
      exportButtons() + (current.closed ? '' : '<button id="close" class="btn danger">End session</button>')) +
    `<div class="status-counts"></div>
    <div class="live-layout">
      ${current.closed ? '' : qrPanel(current)}
      <section class="card list">
        <div class="card-head"><h2>Attendance</h2><span id="live"></span></div>
        <div class="toolbar">${search()}<select id="filter" aria-label="Filter by status">
          <option value="">All statuses</option>${options(statuses)}</select></div>
        <div id="rows"></div>
      </section>
    </div>`;

  function drawRows() {
    const term = $('#search').value.toLowerCase().trim();
    const status = $('#filter').value;
    const rows = current.students.filter(s =>
      (s.name+' '+s.number).toLowerCase().includes(term) && (!status || s.status === status));
    const choices = current.closed ? statuses.slice(0,4) : statuses;
    $('#rows').innerHTML = !rows.length ? empty('No matching students') : `
      <div class="roster-row row-head"><span>Student</span><span>Updated</span><span>Status</span></div>
      ${rows.map(s => `<div class="roster-row item">
        <div class="person">${avatar(s.name,s.id)}<div><strong>${esc(s.name)}</strong><small>${esc(s.number)}</small></div></div>
        <span class="time">${timeOfDay(s.updatedAt)}</span>
        <select class="status ${tones[statuses.indexOf(s.status)]}" data-id="${s.id}" aria-label="Status for ${esc(s.name)}">
          ${options(choices, s.status)}
        </select></div>`).join('')}`;
  }
  function draw() {
    const values = [current.present,current.late,current.absent,current.excused,current.notMarked];
    $('.status-counts').innerHTML = statuses.map((s,i) =>
      `<div><i style="background:var(--${tones[i]})"></i>${s}<strong>${values[i]}</strong></div>`).join('');
    $('#live').innerHTML = badge(current.closed ? 'Closed' : 'Live');
    bindExports([current]);
    drawRows();
  }
  $('.toolbar').oninput = drawRows;
  $('#rows').onchange = async event => {
    const select = event.target;
    const student = current.students.find(s => s.id === Number(select.dataset.id));
    if (!student) return;
    pending = select.disabled = true;
    try {
      await api(path + '/status', {student:student.number, status:select.value});
      current = await api(path + '/data');
      draw();
      toast('Attendance updated');
    } catch (error) {
      select.value = student.status;
      toast(error.message, true);
    } finally {
      pending = select.disabled = false;
    }
  };
  draw();
  if (current.closed) {
    $('#session-time').textContent = 'Closed';
    return;
  }

  $('#close').onclick = () => modal('End this session?',
    '<p>Check-in will stop. Unmarked students will be marked absent. You can still correct attendance later.</p>',
    'End session', async () => {
      await api(path + '/close', {});
      location.reload();
    }, true);

  const finish = displayQR(path, current.endsAt);
  async function refreshRows() {
    try {
      const response = await fetch(path + '/data');
      if ([401,403].includes(response.status)) return finish();
      if (!response.ok) throw new Error();
      const latest = await response.json();
      if (latest.closed) return finish();
      $('#live').innerHTML = badge('Live');
      if (!pending && !document.activeElement.matches('select.status') &&
          JSON.stringify(latest) !== JSON.stringify(current)) {
        current = latest;
        draw();
      }
    } catch {
      $('#live').textContent = 'Reconnecting…';
    }
    setTimeout(refreshRows, 3000);
  }
  setTimeout(refreshRows, 3000);
}
