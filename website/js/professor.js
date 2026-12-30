import { $, esc, day, today, icon, avatar, badge, empty, heading, options, search,
         modal, api, copy, toast } from './ui.js';
import { suggestions } from './suggestions.js';
import { dashboardWidgets } from './widgets.js';
import { metric, totals, percent, rate } from './charts.js';
import { session } from './session.js';
import { reports } from './reports.js';

const startButton = `<button class="btn primary" id="new">${icon('plus')} New session</button>`;
const count = (n, word) => n + ' ' + word + (n === 1 ? '' : 's');
const subjects = ['blue','purple','amber','green'];
let data;

function groupName(id) {
  for (const group of data.groups) {
    if (group.id === id) return group.name;
  }
  return '';
}

function members(groupId) {
  const students = [];
  for (const student of data.students) {
    if (student.groupIds.includes(groupId)) students.push(student);
  }
  return students;
}

const groupFilter = selected => `<select id="group" aria-label="Filter by group">
  <option value="">All groups</option>${options(data.groups, selected)}</select>`;

export async function professor() {
  const match = location.pathname.match(/^\/lesson\/(\d+)/);
  if (match) return session('/lesson/' + match[1]);
  data = await api('/api/overview');
  switch (location.pathname) {
    case '/lessons': sessions(); break;
    case '/students': students(); break;
    case '/groups': groups(); break;
    case '/reports': reports(data); break;
    default: dashboard();
  }
  if ($('#new')) $('#new').onclick = () => createSession();
}

function sessionRows(lessons) {
  if (!lessons.length) return empty('No sessions found', 'New sessions will appear here.', 'calendar-days');
  return `<div class="session-row row-head"><span>Subject</span><span>Group</span><span>Date</span><span>Attendance</span><span>Status</span><span></span></div>
    ${lessons.map(s => `<a href="/lesson/${s.id}" class="session-row item">
      <div class="person"><span class="tile ${subjects[s.id % 4]}">${icon('book-open')}</span>
        <div><strong>${esc(s.subject)}</strong><small class="mobile">${esc(s.group)} · ${day(s.date)}</small></div>
      </div>
      <span class="desktop">${esc(s.group)}</span><span class="desktop">${day(s.date)}</span>
      <div class="progress"><div><i style="width:${rate(s) ?? 0}%"></i></div>${percent(s)}</div>
      <div>${badge(s.closed ? 'Closed' : 'Live')}</div>${icon('chevron-right',17)}
    </a>`).join('')}`;
}

function dashboard() {
  const date = day(today(), {weekday:'long', month:'long', day:'numeric', year:'numeric'});
  const recent = [...data.lessons].sort((a,b) => Number(a.closed)-Number(b.closed));
  $('#main').innerHTML = heading('Dashboard', date,
    `<button id="widgets" class="btn">${icon('blocks')} Widgets</button>` + startButton) + `
    <div class="metrics">
      ${metric('Total students', data.students.length, 'users-round', 'blue', '/students')}
      ${metric('Groups', data.groups.length, 'layers', 'purple', '/groups')}
      ${metric('Sessions', data.lessons.length, 'calendar-days', 'amber', '/lessons')}
      ${metric('Attendance rate', percent(totals(data.lessons)), 'user-round-check', 'green', '/reports')}
    </div>
    <div id="dashboard-charts"></div>
    <section class="card list">
      <div class="card-head"><h2>Recent sessions</h2><a class="link" href="/lessons">View all ${icon('arrow-right',16)}</a></div>
      ${sessionRows(recent.slice(0,5))}
    </section>`;
  dashboardWidgets(data);
}

function sessions() {
  const id = new URLSearchParams(location.search).get('group');
  $('#main').innerHTML = heading('Sessions', 'Live attendance and past sessions.', startButton) + `
    <section class="card list">
      <div class="toolbar">${search('Search subjects')}${groupFilter(id)}
        <select id="state" aria-label="Filter by state"><option value="">All sessions</option>${options(['Live','Closed'])}</select>
      </div><div id="rows"></div>
    </section>`;
  function update() {
    const subject = $('#search').value.toLowerCase().trim();
    const group = $('#group').value;
    const state = $('#state').value;
    const rows = [];
    for (const lesson of data.lessons) {
      if (!lesson.subject.toLowerCase().includes(subject)) continue;
      if (group && String(lesson.groupId) !== group) continue;
      if (state === 'Closed' && !lesson.closed) continue;
      if (state === 'Live' && lesson.closed) continue;
      rows.push(lesson);
    }
    $('#rows').innerHTML = sessionRows(rows);
  }
  $('.toolbar').oninput = update;
  update();
}

function createSession(groupId) {
  const populated = data.groups.filter(g => members(g.id).length > 0);
  if (!populated.length) {
    const missing = data.groups.length ? 'student' : 'group';
    modal('Create your first session', `<p>Add a ${missing} before starting a session.</p>`,
          'Add ' + missing, () => location.assign('/' + missing + 's'));
    return;
  }
  const names = [...new Set(data.lessons.map(s => s.subject))];
  modal('New session', `
    <label>Subject<input aria-label="Subject" name="subject" required maxlength="100" list="subjects" placeholder="Enter a subject">
      <datalist id="subjects">${options(names)}</datalist></label>
    <label>Group<select aria-label="Group" name="group" required><option value="">Select a group</option>
      ${populated.map(g => `<option value="${esc(g.name)}" ${g.id === groupId ? 'selected' : ''}>${esc(g.name)} · ${count(members(g.id).length,'student')}</option>`).join('')}
    </select></label>
    <div class="pair"><label>Date<input type="date" name="date" required value="${today()}"></label>
      <label>Duration (minutes)<input type="number" name="duration" required value="60" min="1" max="480"></label>
    </div>
    <p class="hint">Check-in starts now. The date labels the session in your records.</p>`,
    'Start session', async fields => {
      const result = await api('/lesson', fields);
      location.assign('/lesson/' + result.id);
    });
}

function groups() {
  $('#main').innerHTML = heading('Groups', count(data.groups.length, 'group') + ' · ' + count(data.students.length,'student'),
    (data.canAddProfessor ? `<button class="btn" id="add-professor">${icon('user-round-plus')} Add professor</button>` : '') +
    `<button class="btn primary" id="add">${icon('plus')} Add group</button>`) + `
    <div class="group-grid">${data.groups.map(g => {
      const total = members(g.id).length;
      const sessions = data.lessons.filter(s => s.groupId === g.id).length;
      return `<section class="card group-card">
        <div class="group-head"><span class="tile ${subjects[g.id%4]}">${icon('layers',21)}</span>
          <div class="actions">
            <button data-edit="${g.id}" class="plain square" title="Edit group" aria-label="Edit ${esc(g.name)}">${icon('pencil',17)}</button>
            <button data-delete="${g.id}" class="plain square" title="Delete group" aria-label="Delete ${esc(g.name)}">${icon('trash-2',17)}</button>
          </div>
        </div><h2>${esc(g.name)}</h2>
        <p><a href="/students?group=${g.id}">${count(total,'student')}</a> ·
          <a href="/lessons?group=${g.id}">${count(sessions,'session')}</a></p>
        <div class="group-bottom">
          <a href="/students?group=${g.id}&add=1" class="link">${icon('user-round-plus',16)} Add student</a>
          ${total ? `<button class="btn" data-start="${g.id}">${icon('plus',15)} Session</button>` :
            `<a href="/students?group=${g.id}" class="link">View list ${icon('arrow-right',15)}</a>`}
        </div></section>`;
    }).join('')}</div>
    ${data.groups.length ? '' : empty('No groups yet', 'Add a group to get started.', 'layers')}`;
  $('#add').onclick = () => editGroup();
  if (data.canAddProfessor) $('#add-professor').onclick = () => {
    modal('Add professor', `
      <label>Full name<input name="name" required maxlength="60" autocomplete="off"></label>
      <label>Username<input name="username" required maxlength="64" autocomplete="off" autocapitalize="off"></label>
      <label>Password<input type="password" name="password" required minlength="8" maxlength="128" autocomplete="new-password"></label>
      <p class="hint">The new professor starts with an empty roster. Share the login privately.</p>`,
      'Create account', async fields => {
        await api('/api/professor', fields);
        toast('Professor account created');
      });
  };
  $('.group-grid').onclick = event => {
    const action = event.target.closest('button')?.dataset;
    if (!action) return;
    if (action.start) return createSession(Number(action.start));
    const group = data.groups.find(g => g.id === Number(action.edit || action.delete));
    if (action.edit) editGroup(group);
    else remove('group', group);
  };
}

function editGroup(group) {
  modal(group ? 'Edit group' : 'Add group', `
    <label>Group name<input required maxlength="60" name="name" value="${esc(group?.name)}" placeholder="Enter a name or code"></label>`,
    group ? 'Save changes' : 'Add group', async fields => {
      if (group) fields.id = String(group.id);
      await api('/api/group', fields);
      location.reload();
    });
}

function remove(type, record) {
  modal('Delete ' + type + '?', `<p>Delete <strong>${esc(record.name)}</strong>? This action cannot be undone.</p>
    <p class="hint">${type === 'student' ? 'Students with session history are protected.' : 'Only empty groups with no sessions can be deleted.'}</p>`,
    'Delete ' + type, async () => {
      await api('/api/' + type + '/delete', {id:String(record.id)});
      location.reload();
    }, true);
}

function students() {
  const params = new URLSearchParams(location.search);
  $('#main').innerHTML = heading('Students', count(data.students.length,'student') + ' · ' + count(data.groups.length,'group'),
    `<button class="btn primary" id="add">${icon('user-round-plus')} Add student</button>`) + `
    <section class="card list">
      <div class="toolbar">${search('Search by name or number')}${groupFilter(params.get('group'))}</div>
      <div id="rows"></div>
    </section>`;
  function update() {
    const text = $('#search').value.toLowerCase().trim();
    const group = Number($('#group').value);
    const rows = [];
    for (const student of data.students) {
      const description = (student.name + ' ' + student.number).toLowerCase();
      if (!description.includes(text)) continue;
      if (group && !student.groupIds.includes(group)) continue;
      rows.push(student);
    }
    if (!rows.length) {
      $('#rows').innerHTML = empty('No students found', 'Add a student or change the filters.', 'users-round');
      return;
    }
    $('#rows').innerHTML =
      `<div class="student-row row-head"><span>Student</span><span>Group</span><span>Account</span><span>Actions</span></div>
      ${rows.map(s => `<div class="student-row item">
        <div class="person">${avatar(s.name,s.id)}<div><strong>${esc(s.name)}</strong><small>${esc(s.number)}</small></div></div>
        <span class="memberships">${s.groupIds.map(id => `<span>${esc(groupName(id))}
          ${s.groupIds.length > 1 || !s.managed ? `<button class="plain" data-unenroll="${s.id}" data-group="${id}" title="Remove from group" aria-label="Remove ${esc(s.name)} from ${esc(groupName(id))}">${icon('x',15)}</button>` : ''}</span>`).join('')}</span>
        <span class="account-state">${s.active ? icon('circle-check',16)+' Active' : 'Not activated'}</span>
        <div class="actions">
          ${s.managed ? `${s.canInvite ? `<button data-invite="${s.id}" class="btn">${icon('key-round',15)}${s.active ? 'Reset access' : 'Get code'}</button>` : '<span class="hint">Shared login</span>'}
          <button data-edit="${s.id}" class="plain square" title="Edit student" aria-label="Edit ${esc(s.name)}">${icon('pencil',16)}</button>
          <button data-delete="${s.id}" class="plain square" title="Delete student" aria-label="Delete ${esc(s.name)}">${icon('trash-2',16)}</button>` :
            `<span class="hint">Shared account</span>`}
        </div></div>`).join('')}`;
  }
  $('.toolbar').oninput = update;
  $('#add').onclick = () => editStudent();
  $('#rows').onclick = event => {
    const action = event.target.closest('button')?.dataset;
    if (!action) return;
    const record = data.students.find(s => s.id === Number(action.edit || action.invite || action.delete || action.unenroll));
    if (action.unenroll) {
      const name = groupName(Number(action.group));
      return modal('Remove from group?', `<p>Remove ${esc(record.name)} from ${esc(name)}? Existing session rosters and attendance will stay unchanged.</p>`,
        'Remove', async () => {
          await api('/api/enrollment', {action:'remove', groupId:action.group, id:action.unenroll});
          location.reload();
        }, true);
    }
    if (action.edit) editStudent(record);
    else if (action.delete) remove('student', record);
    else invite(record);
  };
  update();
  if (params.get('add')) {
    history.replaceState(null, '', '/students?group=' + encodeURIComponent($('#group').value));
    editStudent();
  }
}

function editStudent(student) {
  if (!data.groups.length)
    return modal('Add a group first', '<p>Students need a group to join.</p>', 'Go to groups', () => location.assign('/groups'));
  let selection;
  const multiple = student?.groupIds.length > 1;
  modal(student ? 'Edit student' : 'Add student', `
    <div class="name-field">
      <label>Full name<input required name="name" maxlength="100" value="${esc(student?.name)}"
        autocomplete="off" placeholder="Type a name or number" ${student ? '' :
        'role="combobox" aria-controls="matches" aria-autocomplete="list" aria-expanded="false"'}></label>
      ${student ? '' : '<div role="listbox" id="matches" aria-label="Matching students" hidden></div><p class="hint" id="match-hint" aria-live="polite"></p>'}
    </div>
    <label>Student number<input required name="number" maxlength="64" value="${esc(student?.number)}" placeholder="Unique student number"></label>
    ${multiple ? `<input type="hidden" name="groupId" value="${student.groupId}"><p class="hint">Edit memberships in the student list.</p>` :
      `<label>Group<select required name="groupId"><option value="">Select a group</option>
      ${options(data.groups, student?.groupId || $('#group').value)}</select></label>`}
    ${student && !multiple ? '<p class="hint">Changing groups affects future sessions only.</p>' : ''}`,
    student ? 'Save changes' : 'Add student', async fields => {
      const existing = selection?.();
      if (existing) {
        await api('/api/enrollment', {action:'add', id:String(existing.id), groupId:fields.groupId});
      } else {
        if (student) fields.id = String(student.id);
        await api('/api/student', fields);
      }
      location.assign('/students?group=' + fields.groupId);
    });
  if (!student) selection = suggestions($('#modal form'), data.students);
}

function invite(student) {
  const notice = student.active ? 'This signs the student out. They must choose a new username and password using the activation code.' :
    'This replaces any unused code. Share the new code privately with this student.';
  modal(student.active ? 'Reset access?' : 'Create activation code',
    `<p><strong>${esc(student.name)}</strong> · ${esc(student.number)}</p><p>${notice}</p>`,
    'Generate code', async () => {
      const result = await api('/api/invite', {id:String(student.id)});
      modal('Activation code', `
        <p>For ${esc(student.name)} · ${esc(student.number)}. Valid once for 24 hours.</p>
        <div class="copy"><input aria-label="Activation code" readonly value="${esc(result.code)}">
        <button type="button" class="btn" id="copy">${icon('copy',16)} Copy</button></div>
        <p class="hint">Share privately. This code cannot be shown again.</p>`, 'Done', () => {});
      $('#cancel').hidden = true;
      $('#copy').onclick = () => copy(result.code, $('#copy'));
      student.active = false;
      $('.toolbar').dispatchEvent(new Event('input'));
    }, student.active);
}

