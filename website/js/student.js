import { $, esc, day, icon, avatar, badge, empty, heading, options, api, submit, statuses, search, toast } from './ui.js';
import { metric, percent } from './charts.js';

function entries(sessions) {
  if (!sessions.length) return empty('No attendance records', 'Your sessions will appear here.', 'calendar-days');
  return sessions.map(s => `<div class="entry-row item"><div class="person">
    <span class="tile blue">${icon('book-open')}</span>
    <div><strong>${esc(s.subject)}</strong><small>${day(s.date)} · ${esc(s.group)}</small></div>
    </div>${badge(s.status)}</div>`).join('');
}

function historyPage(lessons, counts) {
  $('#main').innerHTML = heading('My history', 'Your attendance across all groups.') + `
    <div class="metrics">
      ${metric('Attendance rate',percent(counts),'chart-no-axes-combined','blue')}
      ${metric('Present',counts.present,'user-round-check','green')}
      ${metric('Late',counts.late,'clock','amber')}
      ${metric('Absent',counts.absent,'user-round-x','red')}
    </div>
    <section class="card list"><div class="toolbar">${search('Search subjects')}
      <select id="filter" aria-label="Filter by status"><option value="">All statuses</option>${options(statuses)}</select></div>
      <div id="records">${entries(lessons)}</div>
    </section>
    <p class="note">Present and late count toward your rate. Excused and unmarked entries are excluded.</p>`;
  $('.toolbar').oninput = () => {
    const matches = lessons.filter(s =>
      (!$('#filter').value || $('#filter').value === s.status) &&
      s.subject.toLowerCase().includes($('#search').value.toLowerCase().trim()));
    $('#records').innerHTML = matches.length ? entries(matches) : empty('No matching sessions');
  };
}

export async function student(user, code) {
  const {lessons, stats} = await api('/api/history');
  if (location.pathname === '/history') return historyPage(lessons, stats);
  let title = 'Check in to a session';
  let hint = 'Enter the code from your professor, or scan the QR with your phone’s camera and open the link.';
  if (code) {
    title = 'QR code received';
    hint = 'Confirm your attendance below.';
    const lessonId = Number(code.split('.')[0]);
    for (const lesson of lessons) {
      if (lesson.id === lessonId) {
        title = esc(lesson.subject);
        hint = day(lesson.date) + ' · ' + esc(lesson.group);
        break;
      }
    }
  }
  $('#main').innerHTML = heading('Check in', 'Your attendance · <strong id="my-rate">' + percent(stats) + '</strong>') + `
    <section class="card checkin">
      <div class="person">${avatar(user.name)}<div><strong>${esc(user.name)}</strong>
        <small>${esc(user.number)} · ${esc(user.group)}</small></div></div>
      <div id="check-content">
        <div class="scan-info">
          <span class="tile blue">${icon('scan-qr-code',34)}</span>
          <h2>${title}</h2>
          <p>${hint}</p>
        </div>
        <form class="stack">
          <label ${code ? 'class="scanned"' : ''}>Session code<input name="code" value="${esc(code)}" placeholder="e.g. 5-12345678 or a QR link" required
            spellcheck="false" autocapitalize="off" autocomplete="off" maxlength="1100"></label>
          <div role="alert"></div>
          <button type="submit" class="btn primary large">${icon('check')} Check in</button>
        </form>
      </div>
    </section>
    <section class="card list"><div class="card-head"><h2>Recent sessions</h2>
      <a class="link" href="/history">My history ${icon('arrow-right',16)}</a></div>
      <div id="records">${entries(lessons.slice(0,3))}</div>
    </section>
    <section class="card listing">
      <label class="tick"><input type="checkbox" id="directory" ${user.discoverable ? 'checked' : ''}>List me in student search</label>
      <p class="hint">Other professors on this server can then find your name and student number and add you to a group. Turning this off keeps existing enrollments.</p>
    </section>`;
  const listing = $('#directory');
  listing.onchange = async () => {
    listing.disabled = true;
    try {
      await api('/api/directory', {visible:listing.checked ? 'yes' : 'no'});
      toast(listing.checked ? 'Listed in student search' : 'Removed from student search');
    } catch (error) {
      listing.checked = !listing.checked;
      toast(error.message, true);
    } finally { listing.disabled = false; }
  };
  submit($('form'), async fields => {
    const result = await checkIn(fields.code);
    $('#check-content').innerHTML = confirmation(result);
    // Отметка уже принята. Сервер вернёт обновлённый процент и историю.
    try {
      const updated = await api('/api/history');
      $('#records').innerHTML = entries(updated.lessons.slice(0,3));
      $('#my-rate').textContent = percent(updated.stats);
    } catch (error) {
      toast('Check-in saved. Reload to update the history.', true);
    }
  });
}

// Во всех случаях отправляем два значения на наш сервер. По вставленной ссылке не переходим.
async function checkIn(value) {
  const input = value.trim().toLowerCase();
  const manual = input.match(/^([1-9]\d{0,9})-(\d{8})$/);
  const scanned = input.match(/^([1-9]\d{0,9})\.([a-f0-9]{32})$/);
  const link = input.match(/^https?:\/\/[^/?#\s]+\/checkin\/([1-9]\d{0,9})\?qr=([a-f0-9]{32})$/);
  const match = manual || scanned || link;
  if (!match) throw new Error('Enter the complete session code, including the dash, or scan the QR again.');
  const lessonId = match[1];
  const code = match[2];
  return api('/checkin/' + lessonId, {qr:code});
}

function confirmation(result) {
  return `<div class="scan-info success" role="status">
    <span class="tile green">${icon('circle-check',34)}</span>
    <h2>You’re checked in</h2><p>${esc(result.subject)} · ${esc(result.group)} · ${day(result.date)}</p>
    ${badge('Present')}<a class="btn" href="/history">My history ${icon('arrow-right')}</a>
    <a class="link" href="/student">Check in to another session</a>
  </div>`;
}
