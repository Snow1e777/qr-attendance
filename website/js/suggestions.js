import { api, esc, avatar } from './ui.js';

const normalize = str => str.normalize('NFD').replace(/\p{M}/gu,'').toLowerCase().trim();

// Сначала показываем совпадения с началом имени, затем остальные. Максимум 8 строк.
function findMatches(students, query) {
  const starts = [];
  const others = [];
  const words = query.split(/\s+/);
  for (const student of students) {
    const name = normalize(student.name);
    const text = name + ' ' + normalize(student.number);
    let matches = true;
    for (const word of words) {
      if (!text.includes(word)) {
        matches = false;
        break;
      }
    }
    if (!matches) continue;
    if (name.startsWith(query)) starts.push(student);
    else others.push(student);
  }
  return starts.concat(others).slice(0, 8);
}

function studentLabel(student, groupId) {
  if (!student.groupIds) return 'Student directory';
  if (student.groupIds.includes(groupId)) return 'Already in group';
  return 'My students';
}

export function suggestions(form, students) {
  const name = form.elements.namedItem('name');
  const number = form.elements.number;
  const list = form.querySelector('#matches');
  const hint = form.querySelector('#match-hint');
  const group = form.elements.groupId;
  let candidates = students, results = [], active = -1, selected;
  const instructions = 'Select a suggestion to reuse an account, or enter a new name and number.';
  hint.textContent = instructions;
  function close() {
    list.hidden = true;
    name.setAttribute('aria-expanded', 'false');
    name.removeAttribute('aria-activedescendant');
    active = -1;
  }
  function explain() {
    if (!selected) return;
    const duplicate = selected.groupIds?.includes(Number(group.value));
    hint.textContent = duplicate ? 'Already in this group. Choose another group.' :
      'Existing student selected. Their other groups will stay unchanged.';
    group.setCustomValidity(duplicate ? 'Already in this group.' : '');
  }
  function choose(i) {
    selected = results[i];
    name.value = selected.name;
    number.value = selected.number;
    number.readOnly = true;
    explain();
    close();
    if (!group.value) group.focus();
  }
  function show() {
    const query = normalize(name.value);
    if (!query || selected || document.activeElement !== name) return close();
    results = findMatches(candidates, query);
    close();
    if (!results.length) return;
    list.innerHTML = results.map((s,i) => `<div role="option" aria-selected="false" id="match-${i}" data-index="${i}">
      ${avatar(s.name,s.id)}<div><strong>${esc(s.name)}</strong>
      <small>${esc(s.number)} · ${studentLabel(s, Number(group.value))}</small></div></div>`).join('');
    list.hidden = false;
    name.setAttribute('aria-expanded', 'true');
  }
  name.oninput = () => {
    if (selected) {
      selected = null;
      number.readOnly = false;
      number.value = '';
      group.setCustomValidity('');
      hint.textContent = instructions;
    }
    show();
  };
  group.onchange = explain;
  name.onfocus = show;
  name.onblur = () => { if (!list.matches(':hover')) close(); };
  form.addEventListener('focusin', e => { if (e.target !== name) close(); });
  list.onmousedown = e => e.preventDefault();
  list.onclick = e => {
    const option = e.target.closest('[role=option]');
    if (option) choose(Number(option.dataset.index));
  };
  name.onkeydown = e => {
    if (e.isComposing) return;
    if (list.hidden && e.key === 'ArrowDown') show();
    if (list.hidden) return;
    if (e.key === 'Escape') { e.preventDefault(); close(); return; }
    if (e.key === 'Enter' && active >= 0) { e.preventDefault(); choose(active); return; }
    if (e.key !== 'ArrowUp' && e.key !== 'ArrowDown') return;
    e.preventDefault();
    const n = results.length;
    if (e.key === 'ArrowDown') active = (active + 1) % n;
    else if (active <= 0) active = n - 1;
    else active--;
    Array.from(list.children).forEach((el,i) => el.setAttribute('aria-selected', i === active));
    name.setAttribute('aria-activedescendant', list.children[active].id);
    list.children[active].scrollIntoView({block:'nearest'});
  };
  api('/api/directory').then(data => {
    candidates = [...students, ...data.students];
    if (active < 0 && form.isConnected) show();
  }).catch(() => { if (!selected) hint.textContent = 'Directory unavailable. Searching your own students only.'; });
  return () => selected;
}
