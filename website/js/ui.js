export const $ = selector => document.querySelector(selector);
export const statuses = ['Present', 'Late', 'Absent', 'Excused', 'Not marked'];
export const tones = ['green', 'amber', 'red', 'purple', 'gray'];

// Escape all text coming from SQLite or the user before inserting it in HTML.
export function esc(text) {
  return String(text ?? '').replace(/[&<>"']/g, char => ({
    '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;'
  })[char]);
}

export function icon(name, size = 18) {
  return `<svg width="${size}" height="${size}" class="icon" aria-hidden="true"><use href="/icons.svg#${name}"></use></svg>`;
}

export async function api(url, data) {
  const options = data === undefined ? {} : {
    method: 'POST',
    headers: {'Content-Type': 'application/json', 'X-Requested-With': 'fetch'},
    body: JSON.stringify(data)
  };
  const response = await fetch(url, options);
  if (response.status === 401 && url !== '/api/login') location.reload();
  const result = await response.json().catch(() => null);
  if (!response.ok || !result) throw new Error(result?.error || 'Could not reach the server. Please retry.');
  return result;
}

export function day(date, format = {month:'short', day:'numeric', year:'numeric'}) {
  return new Date(date.slice(0, 10) + 'T12:00:00').toLocaleDateString('en-US', format);
}

export function today() {
  const time = new Date();
  time.setMinutes(time.getMinutes() - time.getTimezoneOffset());
  return time.toISOString().slice(0,10);
}

export function timeOfDay(utc) {
  return utc ? new Date(utc.replace(' ', 'T') + 'Z').toLocaleTimeString('en-US', {
    hour:'numeric', minute:'2-digit'
  }) : '—';
}

export function avatar(name, id = 0) {
  const initials = name.trim().split(/\s+/).slice(0, 2).map(word => [...word][0]).join('');
  return `<span aria-hidden="true" class="avatar ${['blue','purple','green','amber'][id%4]}">${esc(initials.toUpperCase())}</span>`;
}

export function badge(status) {
  const color = tones[statuses.indexOf(status)] || (status === 'Live' ? 'green' : 'gray');
  return `<span class="badge ${color}"><i></i>${esc(status)}</span>`;
}

export function empty(title, detail = '', symbol = 'folder-open') {
  return `<div class="empty">${icon(symbol, 28)}<strong>${esc(title)}</strong>${esc(detail)}</div>`;
}

export function options(items, selected = '') {
  return items.map(item => {
    const value = item.id ?? item;
    return `<option value="${esc(value)}" ${String(value) === String(selected) ? 'selected' : ''}>${esc(item.name ?? item)}</option>`;
  }).join('');
}

export function search(placeholder = 'Search students') {
  return `<label class="search">${icon('search',17)}<input id="search" type="search" placeholder="${placeholder}" aria-label="${placeholder}"></label>`;
}

export function heading(title, description, actions = '') {
  document.title = title + ' · QR Attendance';
  return `<header class="heading"><div><h1>${esc(title)}</h1>${description ? `<p>${description}</p>` : ''}</div>
    <div class="actions">${actions}</div></header>`;
}

let toastTimeout;
export function toast(text, warning = false) {
  const box = $('#toast');
  clearTimeout(toastTimeout);
  box.innerHTML = icon(warning ? 'circle-alert' : 'circle-check') + esc(text);
  box.className = 'visible';
  toastTimeout = setTimeout(() => box.className = '', 3500);
}

export async function copy(value, button) {
  try {
    await navigator.clipboard.writeText(value);
    const original = button.innerHTML;
    button.innerHTML = icon('check') + ' Copied';
    setTimeout(() => button.innerHTML = original, 1800);
  } catch {
    // HTTP on a LAN may not have the Clipboard API.
    const input = button.parentElement.querySelector('input');
    input.select();
    input.setSelectionRange(0, value.length);
    input.focus();
    button.textContent = 'Copy selected text';
  }
}

// Reuse the same form behavior for account, roster and session changes.
export function submit(form, save) {
  form.onsubmit = async event => {
    event.preventDefault();
    const button = form.querySelector('[type=submit]');
    const error = form.querySelector('[role=alert]');
    if (button.disabled) return;
    button.disabled = true;
    error.textContent = '';
    try {
      await save(Object.fromEntries(new FormData(form)));
    } catch (problem) {
      error.textContent = problem.message;
    } finally {
      button.disabled = false;
    }
  };
}

export function modal(title, content, action, save, danger = false) {
  const dialog = $('#modal');
  dialog.innerHTML = `<div class="dialog-head"><h2 id="modal-title">${esc(title)}</h2>
      <button class="plain square" id="dismiss" aria-label="Close dialog">${icon('x')}</button></div>
    <form class="stack">${content}<div role="alert"></div>
      <div class="dialog-foot"><button type="button" class="btn" id="cancel">Cancel</button>
      <button type="submit" class="btn ${danger ? 'danger' : 'primary'}">${esc(action)}</button></div>
    </form>`;
  $('#dismiss').onclick = $('#cancel').onclick = () => dialog.close();
  const form = dialog.querySelector('form');
  submit(form, async fields => {
    await save(fields);
    if (dialog.querySelector('form') === form) dialog.close();
  });
  if (!dialog.open) dialog.showModal();
  (form.querySelector('input:not([readonly])') || $('#cancel')).focus();
}
